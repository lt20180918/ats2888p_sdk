/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio Driver Shell implementation
 */
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/fs/fs.h>
#include "../phy_audio_common.h"
#include <drivers/audio/audio_out.h>
#include <drivers/audio/audio_in.h>
#include <zephyr/sys/ring_buffer.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(ashell, LOG_LEVEL_WRN);

#ifdef CONFIG_AUDIO_DRIVER_STREAM_SHELL

#define SHELL_ADC_USE_DIFFERENT_BUFFER
//#define DAC_PCMBUF_DEBUG
#define SHELL_ADC_USE_STATIC_BUFFER

#define SHELL_I2STX_TRIGGER_CONTROL_DEFAULT 0x7
#define SHELL_I2SRX_TRIGGER_CONTROL_DEFAULT 0x7
#define SHELL_SPDIFTX_TRIGGER_CONTROL_DEFAULT 0x7
#define SHELL_SPDIFRX_TRIGGER_CONTROL_DEFAULT 0x7
#if defined(CONFIG_SOC_SERIES_EAGLE)
#define SHELL_DAC_TRIGGER_CONTROL_DEFAULT 0x3f
#else
#define SHELL_DAC_TRIGGER_CONTROL_DEFAULT (BIT(3) | BIT(1) | BIT(0))
#endif

#define SHELL_CMD_CHL_INDEX_KEY "chl_id="
#define SHELL_CMD_FIFO_SRC_KEY "fifosrc_type="
#define SHELL_CMD_CHL_TYPE_KEY "chl_type="
#define SHELL_CMD_CHL_WIDTH_KEY "chl_width="
#define SHELL_CMD_SAMPLE_RATE_KEY "sr="
#define SHELL_CMD_FIFO_TYPE_KEY "fifo_type="
#define SHELL_CMD_LEFT_VOL_KEY "left_vol="
#define SHELL_CMD_RIGHT_VOL_KEY "right_vol="
#define SHELL_CMD_RELOAD_KEY "reload_en"
#define SHELL_CMD_CH0_GAIN_KEY "ch0_gain="
#define SHELL_CMD_CH1_GAIN_KEY "ch1_gain="
#define SHELL_CMD_CH2_GAIN_KEY "ch2_gain="
#define SHELL_CMD_CH3_GAIN_KEY "ch3_gain="
#define SHELL_CMD_INPUT_DEV_KEY "input_dev="
#define SHELL_CMD_FILTER_KEY "filter="
#define SHELL_CMD_DUMP_LEN_KEY "dump_len="
#define SHELL_CMD_IOCTL_PARAM_KEY "param="
#define SHELL_CMD_IOCTL_CMD_KEY "cmd="
#define SHELL_CMD_IOCTL_CMD_SPDIF_CSL_KEY "csl="
#define SHELL_CMD_IOCTL_CMD_SPDIF_CSH_KEY "csh="
#define SHELL_CMD_IOCTL_CMD_BIND_ID_KEY "bind_id="
#define SHELL_CMD_RECORD_FILE "rec_file"
#define SHELL_CMD_ADDA_KEY "adda_en"
#define SHELL_CMD_ZERO_KEY "zero_mute"
#define SHELL_CMD_PLAY_MONO_KEY "mono_en"
#define SHELL_CMD_PLAY_PERF_DETAIL_KEY "perf_detail"
#define SHELL_CMD_HW_TRIGGER_SRC_KEY "trigger_src="
#define SHELL_CMD_DMA_INTERLEAVED_EN "interleaved_en"

#if CONFIG_FILE_SYSTEM
#define REC_FIEE_PATH "/NOR:/rec.pcm"
struct fs_file_t record_file;
struct cap_device_info {
    struct k_work work;
    char name[16];
    uint8_t *buf;
    int buf_size;
} cap_device;
#endif
#define SIN_WAVE 1
// #define DAC_AUTOMUT_TEST 1
#if SIN_WAVE
static const uint16_t L1khz_R2khz_Dat_Sine[] = {
	0x0000, 0x0000,
	0x10B5, 0x2120,
	0x2120, 0x3FFF,
	0x30FB, 0x5A82,
	0x3FFF, 0x6ED9,
	0x4DEB, 0x7BA3,
	0x5A82, 0x7FFF,
	0x658C, 0x7BA3,
	0x6ED9, 0x6ED9,
	0x7641, 0x5A82,
	0x7BA3, 0x3FFF,
	0x7EE7, 0x2120,
	0x7FFF, 0x0000,
	0x7EE7, 0xDEDF,
	0x7BA3, 0xC000,
	0x7641, 0xA57D,
	0x6ED9, 0x9126,
	0x658C, 0x845C,
	0x5A82, 0x8000,
	0x4DEB, 0x845C,
	0x3FFF, 0x9126,
	0x30FB, 0xA57D,
	0x2120, 0xC000,
	0x10B5, 0xDEDF,
	0x0000, 0x0000,
	0xEF4A, 0x2120,
	0xDEDF, 0x3FFF,
	0xCF04, 0x5A82,
	0xC000, 0x6ED9,
	0xB214, 0x7BA3,
	0xA57D, 0x7FFF,
	0x9A73, 0x7BA3,
	0x9126, 0x6ED9,
	0x89BE, 0x5A82,
	0x845C, 0x3FFF,
	0x8118, 0x2120,
	0x8000, 0x0000,
	0x8118, 0xDEDF,
	0x845C, 0xC000,
	0x89BE, 0xA57D,
	0x9126, 0x9126,
	0x9A73, 0x845C,
	0xA57D, 0x8000,
	0xB214, 0x845C,
	0xC000, 0x9126,
	0xCF04, 0xA57D,
	0xDEDF, 0xC000,
	0xEF4A, 0xDEDF
};

static const uint32_t L1khz_R2khz_Dat_Sine_24bits[]= {
	0x00000011,0x00000022,
	0x10B51411,0x2120FB22,
	0x2120FB11,0x3FFFFF22,
	0x30FBC411,0x5A827822,
	0x3FFFFF11,0x6ED9EA22,
	0x4DEBE411,0x7BA37422,
	0x5A827811,0x7FFFFF22,
	0x658C9911,0x7BA37422,
	0x6ED9EA11,0x6ED9EA22,
	0x7641AE11,0x5A827922,
	0x7BA37411,0x3FFFFF22,
	0x7EE7A911,0x2120FB22,
	0x7FFFFF11,0x00000022,
	0x7EE7A911,0xDEDF0622,
	0x7BA37411,0xC0000122,
	0x7641AE11,0xA57D8822,
	0x6ED9EA11,0x91261622,
	0x658C9911,0x845C8D22,
	0x5A827911,0x80000222,
	0x4DEBE411,0x845C8C22,
	0x3FFFFF11,0x91261522,
	0x30FBC511,0xA57D8722,
	0x2120FB11,0xC0000022,
	0x10B51511,0xDEDF0422,
	0x00000011,0x00000022,
	0xEF4AEC11,0x2120FB22,
	0xDEDF0611,0x3FFFFF22,
	0xCF043C11,0x5A827822,
	0xC0000111,0x6ED9EA22,
	0xB2141D11,0x7BA37422,
	0xA57D8811,0x7FFFFF22,
	0x9A736711,0x7BA37422,
	0x91261611,0x6ED9EA22,
	0x89BE5211,0x5A827922,
	0x845C8D11,0x3FFFFF22,
	0x81185711,0x2120FB22,
	0x80000211,0x00000022,
	0x81185711,0xDEDF0622,
	0x845C8C11,0xC0000122,
	0x89BE5211,0xA57D8822,
	0x91261511,0x91261622,
	0x9A736711,0x845C8D22,
	0xA57D8711,0x80000222,
	0xB2141B11,0x845C8C22,
	0xC0000011,0x91261522,
	0xCF043B11,0xA57D8722,
	0xDEDF0411,0xC0000022,
	0xEF4AEB11,0xDEDF0422
};
#elif DAC_AUTOMUT_TEST
static const uint16_t L1khz_R2khz_Dat_Sine[] = {
	0x0000, 0x0001,
	0x0018, 0x0019,
	0x0009, 0x0003,
	0x0030, 0x0030,
};

static const uint32_t L1khz_R2khz_Dat_Sine_24bits[]= {
	0x12345500,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
};

#else
static const uint16_t L1khz_R2khz_Dat_Sine[] = {
	0x5dff, 0x0011,
	0x2233, 0x4455,
	0x5566, 0x7788,
	0x7799, 0x77aa,
};

static const uint32_t L1khz_R2khz_Dat_Sine_24bits[]= {
	0x12345500,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
	0x12345600,0x11112200,
};
#endif
/**
 * struct audio_play_attr
 * @brief Audio play attribute.
 */
struct audio_play_attr {
	uint16_t chl_type; /* channel type */
  uint8_t  src_type;
	uint8_t chl_width; /* channel width */
	uint16_t sr; /* sample rate */
	uint8_t fifo_type; /* fifo type */
	int32_t left_vol; /* left volume */
	int32_t right_vol; /* right volume */
	uint8_t id; /* channel index */
	uint8_t hw_trigger_src; /* hw irq sources to trigger DAC start */
	uint8_t reload_en : 1; /* reload enable flag */
	uint8_t adda_en : 1; /* ADC => DAC enable */
	uint8_t mono_en : 1; /* mono mode enable  */
	uint8_t zero_mute : 1; /*zero mute */
	uint8_t perf_detail_en : 1; /* performance detail information enable */
	uint8_t dma_separated_en : 1; /* DMA interleaved enable */
	uint8_t reserved : 3;
  uint8_t filter;
};

/**
 * struct audio_play_objects
 * @brief The resource that belongs to audio player.
 */
struct audio_play_object {
#define AUDIO_PLAY_START_FLAG			(1 << 0)
#define AUDIO_PLAY_SAMPLES_CNT_EN_FLAG	(1 << 1)
#define AUDIO_PLAY_SDM_CNT_EN_FLAG		(1 << 2)
	struct device *aout_dev;
	uint8_t *audio_buffer;
	uint32_t audio_buffer_size;
	void *aout_handle;
	uint32_t play_total_size;
	uint32_t flags;
#ifdef DAC_PCMBUF_DEBUG
	uint32_t pcmbuf_avail_origin;
	uint32_t pcmbuf_avail;
#endif
	struct audio_play_attr attribute;
};

/* @brief audio play handler */
typedef struct audio_play_object *audio_play_handle;

/* audio player instance */
#define AUDIO_PLAY_MAX_HANLDER (2)
static audio_play_handle audio_player[AUDIO_PLAY_MAX_HANLDER];

/* statistics audio play total size */
static uint64_t audio_play_total_size;

/**
 * struct audio_record_attr
 * @brief Audio record attribute.
 */
struct audio_record_attr {
	uint32_t chl_type; /* channel type */
	uint8_t chl_width; /* channel width */
  uint16_t sr; /* sample rate */
	uint8_t dump_len; /* the length of data that per-second dump */
	uint8_t id; /* channel id */
    int16_t ch_gain[ADC_CH_NUM_MAX]; /* ADC left gain */
	uint16_t input_dev; /* input audio device */
	uint8_t hw_trigger_src; /* hw irq sources to trigger ADC start */
	uint8_t adda_en : 1; /* ADC => DAC enable */
	uint8_t rec_file : 1; /* record to file */
	uint8_t dma_separated_en : 1; /* DMA interleaved enable */
};

/**
 * struct audio_record_object
 * @brief The resource that belongs to audio recorder.
 */
struct audio_record_object {
    struct device *ain_dev;
    uint8_t *audio_buffer;
    uint32_t audio_buffer_size;
    void *ain_handle;
    struct audio_record_attr attribute;
};

/* @brief audio record handler */
typedef struct audio_record_object *audio_record_handle;

/* audio recorder instance */
#define AUDIO_RECORD_MAX_HANLDER (2)
static audio_record_handle audio_recorder[AUDIO_RECORD_MAX_HANLDER];
#define AUDIO_RECORD_SAVE_BUFF_CNT (0x1)
#define SHELL_AUDIO_BUFFER_SIZE (1024)
#define SHELL_AUDIO_ADDA_BUFFER_SIZE (SHELL_AUDIO_BUFFER_SIZE*AUDIO_RECORD_SAVE_BUFF_CNT)
#define SHELL_AUDIO_REC_BUFFER_CNT (128)

#define SHELL_AUDIO_RECORD_SAVE_BUFFER_SIZE (SHELL_AUDIO_BUFFER_SIZE*AUDIO_RECORD_SAVE_BUFF_CNT)

#ifdef SHELL_ADC_USE_STATIC_BUFFER
static int16_t shell_audio_buffer[SHELL_AUDIO_BUFFER_SIZE/2];
#else
extern char __share_ram_start[];
#define SHARE_RAM_START_OFFSET (0x2000)
static uint16_t *shell_audio_buffer = __share_ram_start + SHARE_RAM_START_OFFSET;
#endif

#ifdef SHELL_ADC_USE_DIFFERENT_BUFFER
#ifdef SHELL_ADC_USE_STATIC_BUFFER
static int16_t shell_audio_buffer1[SHELL_AUDIO_BUFFER_SIZE/2];
static int16_t shell_audio_buffer2[SHELL_AUDIO_BUFFER_SIZE/2];
static int16_t shell_audio_adda_buffer[SHELL_AUDIO_ADDA_BUFFER_SIZE/2];
static int16_t shell_audio_record_buffer[SHELL_AUDIO_RECORD_SAVE_BUFFER_SIZE/2];
#else
static uint16_t *shell_audio_buffer1 = __share_ram_start + SHELL_AUDIO_BUFFER_SIZE \
					+ SHARE_RAM_START_OFFSET;
static uint16_t *shell_audio_adda_buffer = __share_ram_start + SHELL_AUDIO_BUFFER_SIZE \
					+ SHELL_AUDIO_BUFFER_SIZE + SHARE_RAM_START_OFFSET;
#endif
#endif

static struct ring_buf shell_audio_ringbuf;
#if CONFIG_FILE_SYSTEM
int rec_buff_cnt;
static void rec_to_file(struct k_work *item)
{
	uint32_t  delta;
	static uint32_t save_cap_timestamp = 0;
	struct cap_device_info *the_device =
	CONTAINER_OF(item, struct cap_device_info, work);
	delta = (uint32_t)k_cyc_to_ns_floor64(k_cycle_get_32() - save_cap_timestamp);
	rec_buff_cnt++;
	if (delta > 1000000000UL)
	{
		printk("%s,buf:%p->size:%d",
		the_device->name, the_device->buf, the_device->buf_size);
		AUDIO_DUMP_MEM(the_device->buf,16);
		save_cap_timestamp = k_cycle_get_32();
	}
	if (rec_buff_cnt < SHELL_AUDIO_REC_BUFFER_CNT)
		fs_write(&record_file, the_device->buf, the_device->buf_size);
	else
		fs_close(&record_file);
	return;
}

static int rec_fs_init(void)
{
	int err;
	off_t offset = -1;
	fs_file_t_init(&record_file);
	err = fs_open(&record_file, REC_FIEE_PATH, FS_O_CREATE | FS_O_RDWR);
	if (err) {
		LOG_ERR("Failed to open %s (%d)", REC_FIEE_PATH, err);
	}

	if (offset < 0) {
		err = fs_seek(&record_file, 0, FS_SEEK_END);
	} else {
		err = fs_seek(&record_file, offset, FS_SEEK_SET);
	}
	if (err) {
		LOG_ERR("Failed to seek %s (%d)", REC_FIEE_PATH, err);
		fs_close(&record_file);
	}
	return 0 ;
}
#endif
/* @brief find the value according to the key */
static int cmd_search_value_by_key(size_t argc, char **argv,
				const char *key, uint32_t *value)
{
	int i;
	char *p;

	for (i = 1; i < argc; i++) {
		if (strstr(argv[i], key)) {
			LOG_DBG("found string:%s", argv[i]);
			/* found key */
			p = strchr(argv[i], '=');
			if (!p) {
				*value = 1;
			} else {
				LOG_DBG("found key value:%s", p);
				*value = strtoul(++p, NULL, 0);
			}
			break;
		}
	}

	if (i == argc)
		return -ENXIO;

	return 0;
}

/* @brief prepare audio PCM data */
static void audio_prepare_data(audio_play_handle hdl, uint8_t *buf, uint32_t len, uint8_t width)
{
	uint32_t fill_len;
	uint16_t count;
	uint16_t i, j;

	if (hdl)
		hdl->audio_buffer = buf;

	if (width == CHANNEL_WIDTH_16BITS) {
		fill_len = len / sizeof(L1khz_R2khz_Dat_Sine) * sizeof(L1khz_R2khz_Dat_Sine);
		if (hdl)
			hdl->audio_buffer_size = fill_len;
		count = fill_len / sizeof(L1khz_R2khz_Dat_Sine);
		const uint16_t *src = L1khz_R2khz_Dat_Sine;
		uint16_t *dst = (uint16_t *)buf;
		for (i = 0; i < count; i++) {
			for (j = 0; j < sizeof(L1khz_R2khz_Dat_Sine)/2; j++)
				*dst++ = src[j];
		}
	} else {
		/* 32bits width */
		fill_len = len / sizeof(L1khz_R2khz_Dat_Sine_24bits) * sizeof(L1khz_R2khz_Dat_Sine_24bits);
		if (hdl)
			hdl->audio_buffer_size = fill_len;
		count = fill_len / sizeof(L1khz_R2khz_Dat_Sine_24bits);
		const uint32_t *src = L1khz_R2khz_Dat_Sine_24bits;
		uint32_t *dst = (uint32_t *)buf;
		for (i = 0; i < count; i++) {
			for (j = 0; j < sizeof(L1khz_R2khz_Dat_Sine_24bits)/4; j++) {
				*dst++ = src[j];
			}
		}
	}
}

/* @brief audio i2stx SRD callback */
static int audio_i2stx_srd_cb(void *cb_data, uint32_t cmd, void *param)
{
	switch (cmd) {
		case I2STX_SRD_FS_CHANGE:
			LOG_INF("New sample rate %d", *(audio_sr_sel_e *)param);
			break;
		case I2STX_SRD_WL_CHANGE:
			LOG_INF("New width length %d", *(audio_i2s_srd_wl_e *)param);
			break;
		case I2STX_SRD_TIMEOUT:
			LOG_INF("SRD timeout");
			break;
		default:
			LOG_ERR("Error command %d", cmd);
			return -EFAULT;
	}

	return 0;
}

/* @brief dump the detail informatioin of audio play  */
static void audio_play_perf_detail(void)
{
	uint8_t i;
	int ret;
	uint32_t count = 0, sdm_count = 0, sdm_stable_count = 0;

	for (i = 0; i < AUDIO_PLAY_MAX_HANLDER; i++) {
		if (audio_player[i]->flags & AUDIO_PLAY_START_FLAG) {
			LOG_INF("** play[%d] performance %dB/s **",
					i, audio_player[i]->play_total_size);

			audio_play_total_size += audio_player[i]->play_total_size;

			audio_player[i]->play_total_size = 0;

			if (audio_player[i]->flags & AUDIO_PLAY_SAMPLES_CNT_EN_FLAG) {
				ret = audio_out_control(audio_player[i]->aout_dev,
					audio_player[i]->aout_handle, AOUT_CMD_GET_SAMPLE_CNT, &count);
			}

			if (audio_player[i]->flags & AUDIO_PLAY_SDM_CNT_EN_FLAG) {
				ret = audio_out_control(audio_player[i]->aout_dev,
					audio_player[i]->aout_handle, AOUT_CMD_GET_DAC_SDM_SAMPLE_CNT, &sdm_count);
				ret = audio_out_control(audio_player[i]->aout_dev,
					audio_player[i]->aout_handle, AOUT_CMD_GET_DAC_SDM_STABLE_SAMPLE_CNT, &sdm_stable_count);
			}

			if ((audio_player[i]->flags & AUDIO_PLAY_SAMPLES_CNT_EN_FLAG)
				|| audio_player[i]->flags & AUDIO_PLAY_SDM_CNT_EN_FLAG)
				LOG_INF("play[%d] fifo_id:%d",i, audio_player[i]->attribute.fifo_type);
				LOG_INF("   play[%d] counter samples:%d sdm:%d sdm lock:%d ", i, count, sdm_count, sdm_stable_count);

#ifdef DAC_PCMBUF_DEBUG
			LOG_INF("   play[%d] pcmbuf avail origin 0x%x   ", i, audio_player[i]->pcmbuf_avail_origin);
			LOG_INF("   play[%d] pcmbuf avail 0x%x   ", i, audio_player[i]->pcmbuf_avail);
#endif
		}
	}

	LOG_INF("   play total size %lld   ", audio_play_total_size);
}

/* @brief The callback from the low level audio play device for the request to write more data */
static int audio_play_write_data_cb(void *handle, uint32_t reason)
{
	audio_play_handle hdl = (audio_play_handle)handle;
	uint32_t len, delta;
	uint8_t *buf = NULL;
  #ifndef DAC_AUTOMUT_TEST
	int ret;
  #endif
	static uint32_t play_timestamp = 0;

	LOG_DBG("handle %p, cb reason %d", handle, reason);

	if (hdl->attribute.reload_en) {
		len = hdl->audio_buffer_size / 2;
		if (AOUT_DMA_IRQ_HF == reason) {
			buf = hdl->audio_buffer;
			LOG_DBG("DMA IRQ HF");
		} else if (AOUT_DMA_IRQ_TC == reason) {
			buf = hdl->audio_buffer + len;
			LOG_DBG("DMA IRQ TC");
		} else {
			LOG_ERR("invalid reason %d", reason);
			return -1;
		}
	} else {
		buf = hdl->audio_buffer;
		len = hdl->audio_buffer_size;
	}

#ifdef CONFIG_AUDIO_OUT_DAC_PCMBUF_SUPPORT
#if defined(CONFIG_SOC_SERIES_EAGLE)
	if ((AOUT_FIFO_DAC0 == hdl->attribute.fifo_type)
		|| (AOUT_FIFO1_DAC0 == hdl->attribute.fifo_type))
#else
  if ((AOUT_FIFO_DAC0 == hdl->attribute.fifo_type)
    || (AOUT_FIFO_DAC1 == hdl->attribute.fifo_type))
#endif
	if (AOUT_DMA_IRQ_TC == reason) {
		LOG_ERR("AOUT_DMA_IRQ_TC==*");
	}
#endif

	delta = (uint32_t)k_cyc_to_ns_floor64(k_cycle_get_32() - play_timestamp);
	if (hdl->flags & AUDIO_PLAY_START_FLAG)
		hdl->play_total_size += len;

	if (!hdl->attribute.reload_en) {
#ifdef DAC_PCMBUF_DEBUG
		audio_out_control(hdl->aout_dev,
						hdl->aout_handle, AOUT_CMD_GET_FIFO_AVAILABLE_LEN,
						&hdl->pcmbuf_avail_origin);
#endif

		if (hdl->attribute.adda_en && shell_audio_ringbuf.buffer) {
			len = ring_buf_get(&shell_audio_ringbuf, buf, len);
			if (!len) {
				memset(buf, 0, hdl->audio_buffer_size / 2);
				len = hdl->audio_buffer_size / 2;
			}
		}
  #ifndef DAC_AUTOMUT_TEST
		ret = audio_out_write(hdl->aout_dev, hdl->aout_handle, buf, len);
		if (ret) {
			LOG_ERR("write data error:%d", ret);
			return ret;
		}
#endif
#ifdef DAC_PCMBUF_DEBUG
		audio_out_control(hdl->aout_dev,
						hdl->aout_handle, AOUT_CMD_GET_FIFO_AVAILABLE_LEN,
						&hdl->pcmbuf_avail);
#endif
	}

	if (delta > 1000000000UL) {
		play_timestamp = k_cycle_get_32();
		audio_play_perf_detail();
	}

	return 0;
}

/* @brief Configure the extral infomation to the low level audio play device */
static void audio_play_ext_config(audio_play_handle handle)
{
	int ret = 0;
	uint32_t count;

	if (!handle) {
		LOG_ERR("null handle");
		return;
	}

	LOG_DBG("perf_detail_en %d", handle->attribute.perf_detail_en);
if (handle->attribute.chl_type & AUDIO_CHANNEL_DAC) {
	if (handle->attribute.hw_trigger_src) {
		--handle->attribute.hw_trigger_src;
		ret = audio_out_control(handle->aout_dev,
					handle->aout_handle, AOUT_CMD_SET_DAC_TRIGGER_SRC,
					&handle->attribute.hw_trigger_src);
		if (!ret) {
			LOG_INF("set DAC external IRQ trigger source %d ok",
				handle->attribute.hw_trigger_src);
		}

		dac_ext_trigger_ctl_t trigger_ctl = {0};
		trigger_ctl.trigger_ctl = (uint8_t)SHELL_DAC_TRIGGER_CONTROL_DEFAULT;
		ret = audio_out_control(handle->aout_dev, handle->aout_handle,
					AOUT_CMD_DAC_TRIGGER_CONTROL, &trigger_ctl);

		if (!ret) {
			LOG_INF("set DAC external IRQ trigger control %d ok",
				(uint32_t)SHELL_DAC_TRIGGER_CONTROL_DEFAULT);
		}
	}

	if (handle->attribute.perf_detail_en) {
		ret = audio_out_control(handle->aout_dev,
					handle->aout_handle, AOUT_CMD_RESET_SAMPLE_CNT, NULL);
		if (!ret) {
			handle->flags |= AUDIO_PLAY_SAMPLES_CNT_EN_FLAG;
			LOG_INF("enable samples counter function");
		}

		ret = audio_out_control(handle->aout_dev,
				handle->aout_handle, AOUT_CMD_GET_SAMPLE_CNT, &count);
		if (!ret) {
			LOG_INF("orign samples counter:%d", count);
		}

		if (handle->attribute.chl_type == AUDIO_CHANNEL_DAC) {
			ret = audio_out_control(handle->aout_dev,
						handle->aout_handle, AOUT_CMD_RESET_DAC_SDM_SAMPLE_CNT, NULL);

			if (!ret) {
				handle->flags |= AUDIO_PLAY_SDM_CNT_EN_FLAG;
				LOG_INF("enable sdm counter function");
			}

			ret = audio_out_control(handle->aout_dev,
					handle->aout_handle, AOUT_CMD_GET_DAC_SDM_SAMPLE_CNT, &count);
			if (!ret) {
				LOG_INF("origin sdm samples counter:%d", count);
			}
		}
  }
}
  /* I2STX interface setting */
  if ((handle->attribute.chl_type & AUDIO_CHANNEL_I2STX) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX1) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX2) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX3) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX4)){
    if (handle->attribute.hw_trigger_src) {
      --handle->attribute.hw_trigger_src;
      ret = audio_out_control(handle->aout_dev,
        handle->aout_handle, AOUT_CMD_SET_I2STX_TRIGGER_SRC,
        &handle->attribute.hw_trigger_src);
      if (!ret) {
        LOG_INF("set i2stx external IRQ trigger source %d ok",
          handle->attribute.hw_trigger_src);
      }

      i2s_ext_trigger_ctl_t trigger_ctl = {0};
      trigger_ctl.trigger_ctl = (uint8_t)SHELL_I2STX_TRIGGER_CONTROL_DEFAULT;
      ret = audio_out_control(handle->aout_dev, handle->aout_handle,
        AOUT_CMD_I2STX_TRIGGER_CONTROL, &trigger_ctl);

      if (!ret) {
        LOG_INF("set i2stx external IRQ trigger control %d ok",
        (uint32_t)SHELL_I2STX_TRIGGER_CONTROL_DEFAULT);
      }
    }
  }

  /* SPDIFTX interface setting */
  if (handle->attribute.chl_type & AUDIO_CHANNEL_SPDIFTX){
    if (handle->attribute.hw_trigger_src) {
      --handle->attribute.hw_trigger_src;
      ret = audio_out_control(handle->aout_dev,
        handle->aout_handle, AOUT_CMD_SET_SPDIFTX_TRIGGER_SRC,
        &handle->attribute.hw_trigger_src);
      if (!ret) {
        LOG_INF("set spdiftx external IRQ trigger source %d ok",
          handle->attribute.hw_trigger_src);
      }

      spdif_ext_trigger_ctl_t trigger_ctl = {0};
      trigger_ctl.trigger_ctl = (uint8_t)SHELL_SPDIFTX_TRIGGER_CONTROL_DEFAULT;
      ret = audio_out_control(handle->aout_dev, handle->aout_handle,
        AOUT_CMD_SPDIFTX_TRIGGER_CONTROL, &trigger_ctl);

      if (!ret) {
        LOG_INF("set spdiftx external IRQ trigger control %d ok",
        (uint32_t)SHELL_SPDIFTX_TRIGGER_CONTROL_DEFAULT);
      }
    }
  }

	if (handle->attribute.dma_separated_en) {
		ret = audio_out_control(handle->aout_dev,
						handle->aout_handle, AOUT_CMD_SET_SEPARATED_MODE, NULL);
		if (ret) {
			LOG_INF("set DMA interleaved mode error:%d", ret);
		}
	}
}

/* @brief Configure the low level audio play device by specified handler with necessary attribute */
static int audio_play_config(audio_play_handle handle)
{
	aout_param_t aout_param = {0};
	dac_setting_t dac_setting = {0};
	i2stx_setting_t i2stx_setting = {0};
	spdiftx_setting_t spdiftx_setting = {0};
	audio_reload_t reload_setting = {0};

	/* open audio power gating leopard*/
	// sys_write32(sys_read32(PWRGATE_DIG) | (0x1 << 26), PWRGATE_DIG);
	if (!handle) {
		LOG_ERR("null handle");
		return -EINVAL;
	}

	aout_param.sample_rate = handle->attribute.sr;
	aout_param.channel_type = handle->attribute.chl_type;
	aout_param.outfifo_type = handle->attribute.fifo_type;
	aout_param.channel_width = handle->attribute.chl_width;
  aout_param.us_filter_mode = handle->attribute.filter;
  aout_param.input_to = handle->attribute.src_type;
	LOG_INF("sr:%d channel type:0x%x fifo type:%d width:%d",
			aout_param.sample_rate, aout_param.channel_type,
			aout_param.outfifo_type, aout_param.channel_width);

	aout_param.callback = audio_play_write_data_cb;
	aout_param.cb_data = handle;

	/* DMA reload mode */
	if (handle->attribute.reload_en) {
		reload_setting.reload_addr = handle->audio_buffer;
		reload_setting.reload_len = handle->audio_buffer_size;
		aout_param.reload_setting = &reload_setting;
	}

	/* DAC interface setting */
	if (handle->attribute.chl_type & AUDIO_CHANNEL_DAC) {
		dac_setting.volume.left_volume = handle->attribute.left_vol;
		dac_setting.volume.right_volume = handle->attribute.right_vol;
		dac_setting.channel_mode = handle->attribute.mono_en ? MONO_MODE : STEREO_MODE;
		aout_param.dac_setting = &dac_setting;
	}

	/* I2S interface setting */
	if ((handle->attribute.chl_type & AUDIO_CHANNEL_I2STX) ||
			 (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX1) ||
			 (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX2) ||
			 (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX3) ||
			 (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX4)){
		/* SRD function is only used in slave mode */
		i2stx_setting.srd_callback = audio_i2stx_srd_cb;
		i2stx_setting.cb_data = handle;
		aout_param.input_to = FIFO_SEL_DMA;
		aout_param.i2stx_setting = &i2stx_setting;
	}

	/* I2S interface setting */
	if (handle->attribute.chl_type & AUDIO_CHANNEL_I2STX5) {
		/* SRD function is only used in slave mode */
		i2stx_setting.srd_callback = audio_i2stx_srd_cb;
		i2stx_setting.cb_data = handle;
		aout_param.i2stx_setting = &i2stx_setting;
		if (AOUT_FIFO_DAC0 == aout_param.outfifo_type) {
			aout_param.dac_setting = &dac_setting;
			dac_setting.volume.left_volume = handle->attribute.left_vol;
			dac_setting.volume.right_volume = handle->attribute.right_vol;
			dac_setting.channel_mode = handle->attribute.mono_en ? MONO_MODE : STEREO_MODE;
		}
	}

	/* SPDIF interface setting */
	if (handle->attribute.chl_type & AUDIO_CHANNEL_SPDIFTX) {
		if (AOUT_FIFO_DAC0 == aout_param.outfifo_type) {
			aout_param.dac_setting = &dac_setting;
			dac_setting.volume.left_volume = handle->attribute.left_vol;
			dac_setting.volume.right_volume = handle->attribute.right_vol;
		}
		aout_param.spdiftx_setting = &spdiftx_setting;
	}

	handle->aout_handle = audio_out_open(handle->aout_dev, (void *)&aout_param);
	if (!handle->aout_handle)
		return -EFAULT;

	audio_play_ext_config(handle);

	return 0;
}

/* @brief create an audio play instance and return the play handler */
static audio_play_handle audio_play_create(struct audio_play_attr *attr)
{
	struct device *dev;
	audio_play_handle hdl = NULL;
	static struct audio_play_object play_object[AUDIO_PLAY_MAX_HANLDER];

	if (!attr) {
		LOG_ERR("Invalid attr");
		return NULL;
	}
  #if DT_NODE_HAS_STATUS(AUDIOOUTNODE, okay)
	dev = (struct device *)DEVICE_DT_GET(AUDIOOUTNODE);
	if (!dev) {
		LOG_ERR("find to bind dev %s", DEVICE_DT_NAME(AUDIOOUTNODE));
		return NULL;
	}
  #endif

	hdl = &play_object[attr->id];
	memset(hdl, 0, sizeof(struct audio_play_object));

#ifdef SHELL_ADC_USE_DIFFERENT_BUFFER
	if (!attr->id)
		hdl->audio_buffer = (uint8_t *)shell_audio_buffer2;
	else
		hdl->audio_buffer = (uint8_t *)shell_audio_buffer1;
#else
	hdl->audio_buffer = (uint8_t *)shell_audio_buffer;
#endif

	hdl->audio_buffer_size = SHELL_AUDIO_BUFFER_SIZE;

	if (!attr->zero_mute && !attr->adda_en) {
		audio_prepare_data(hdl, hdl->audio_buffer,
				SHELL_AUDIO_BUFFER_SIZE, attr->chl_width);
	} else {
		memset(hdl->audio_buffer, 0, SHELL_AUDIO_BUFFER_SIZE);
	}

	hdl->aout_dev = (struct device *)dev;
	memcpy(&hdl->attribute, attr, sizeof(struct audio_play_attr));

	return hdl;
}


/* @brief start to play stream */
static int audio_play_start(audio_play_handle handle)
{
	int ret;
	if (handle->attribute.reload_en) {
		ret = audio_out_start(handle->aout_dev, handle->aout_handle);
	} else {
		ret = audio_out_write(handle->aout_dev, handle->aout_handle,
						handle->audio_buffer, handle->audio_buffer_size);
		audio_play_total_size += handle->audio_buffer_size;
	}

	if (ret) {
		LOG_ERR("player[%d] start error:%d", handle->attribute.id, ret);
	} else {
		handle->flags |= AUDIO_PLAY_START_FLAG;
		LOG_INF("player[%d] start successfully", handle->attribute.id);
	}

	return ret;
}

/* @brief stop playing stream */
static void audio_play_stop(audio_play_handle handle)
{
	uint8_t i;
	bool all_stop_flag = true;

	if (handle && handle->aout_handle) {
		audio_out_stop(handle->aout_dev, handle->aout_handle);
		audio_out_close(handle->aout_dev, handle->aout_handle);
		audio_player[handle->attribute.id & (AUDIO_PLAY_MAX_HANLDER - 1)] = NULL;
		handle->flags = 0;
	}

	for (i = 0; i < AUDIO_PLAY_MAX_HANLDER; i++) {
		if (audio_player[i]) {
			all_stop_flag = false;
			break;
		}
	}

	if (all_stop_flag)
		audio_play_total_size = 0;
}
#endif
// #define TIME_SRC_TRIGGER
#ifdef TIME_SRC_TRIGGER
#define HOST_CLK (24*1000*1000)
/*RMU MRCR1*/
#define ASSHLL_RMU_MRCR1 			0x40000004

#define ASHLL_RMU_MRCR1_TIME0_RET 		BIT(10)
#define ASHLL_RMU_MRCR1_TIME1_RET 		BIT(11)
#define ASHLL_RMU_MRCR1_TIME2_RET 		BIT(12)
#define ASHLL_RMU_MRCR1_TIME3_RET 		BIT(13)
#define ASHLL_RMU_MRCR1_TIME4_RET 		BIT(14)
#define ASHLL_RMU_MRCR1_TIME5_RET 		BIT(15)

/*CMUD DEV1*/
#define ASSHLL_CMUD_DEV1 			0x40001008

#ifdef CONFIG_SOC_FALCON
#define ASHLL_CUMD_TIME0_EN 		BIT(8)
#define ASHLL_CUMD_TIME1_EN 		BIT(9)
#define ASHLL_CUMD_TIME2_EN 		BIT(10)
#define ASHLL_CUMD_TIME3_EN 		BIT(11)
#define ASHLL_CUMD_TIME4_EN 		BIT(12)
#define ASHLL_CUMD_TIME5_EN 		BIT(13)
#else
#define ASHLL_CUMD_TIME0_EN 		BIT(10)
#define ASHLL_CUMD_TIME1_EN 		BIT(11)
#define ASHLL_CUMD_TIME2_EN 		BIT(12)
#define ASHLL_CUMD_TIME3_EN 		BIT(13)
#define ASHLL_CUMD_TIME4_EN 		BIT(14)
#endif

/*TIME BASE REG*/
#define ASSHLL_TIME0_BASE_REG 	0x4000C100
#define ASSHLL_TIME1_BASE_REG 	0x4000C120
#define ASSHLL_TIME2_BASE_REG 	0x4000C140
#define ASSHLL_TIME3_BASE_REG 	0x4000C160
#define ASSHLL_TIME4_BASE_REG 	0x4000C180
#define ASSHLL_TIME5_BASE_REG 	0x4000C1A0

/*CMUD TIME SRC SEL*/
#define	ASSHLL_TIME_SEL_SRC_SHIFT	(0)
#define	ASSHLL_TIME_SEL_SRC_MASK	((0x3)<<ASSHLL_TIME_SEL_SRC_SHIFT)
#define ASSHLL_TIME_SEL_SRC(x)		((x)<<ASSHLL_TIME_SEL_SRC_SHIFT)

#define BIT(n)  (1UL << (n))
 /*T0_CTL*/
#define TX_CTL_BT_TWS_EN 			BIT(17)
#define TX_CTL_BT_TWS_SEL 			BIT(16)
#define TX_CTL_DIR 					BIT(11)
#define TX_CTL_MODE_SEL_SHIFT 		(9)
#define TX_CTL_MODE_SEL_MASK 		((0x7)<<TX_CTL_MODE_SEL_SHIFT)
#define TX_CTL_MODE_SEL(x) 			((x)<<TX_CTL_MODE_SEL_SHIFT)
#define TX_CTL_EN 					BIT(5)
#define TX_CTL_PAUSH 				BIT(3)
#define TX_CTL_RELO 				BIT(2)
#define TX_CTL_ZIEN 				BIT(1)
#define TX_CTL_ZIPD 				BIT(0)

/*T0_VAL*/
#define TX_VAL_VAL_SHIFT 			(0)
#define TX_VAL_VAL_MASK 			((0xFFFFFFFF)<<TX_VAL_VAL_SHIFT)
#define TX_VAL_VAL(x) 				((x)<<TX_VAL_VAL_SHIFT)

/*T0_CNT*/
#define TX_CNT_CNT_SHIFT 			(0)
#define TX_CNT_CNT_MASK 			(0xFFFFFFFF<<TX_CNT_CNT_SHIFT)
#define TX_CNT_CNT(x) 				(x<<TX_CNT_CNT_SHIFT)

/*T0_CNT_TMP*/
#define TX_CNT_TMP_CNT_SHIFT 		(0)
#define TX_CNT_TMP_CNT_MASK 		(0xFFFFFFFF<<TX_CNT_TMP_CNT_SHIFT)
#define TX_CNT_TMP_CNT(x) 			(x<<TX_CNT_TMP_CNT_SHIFT)

struct acts_time{
	volatile uint32_t tx_ctl;
	volatile uint32_t tx_val;
	volatile uint32_t tx_cnt;
	volatile uint32_t tx_ctl_tmp;
};


// static void ashell_timer_isr0(const void *arg)
// {
// 	struct acts_time *acts_time_reg = (struct acts_time *)ASSHLL_TIME0_BASE_REG;
// 	if(acts_time_reg->tx_ctl & TX_CTL_ZIPD)
// 	{
// 		acts_time_reg->tx_ctl &= TX_CTL_ZIPD;
// 		printk("%s:%d\n",__func__,__LINE__);
// 	}
// 	return;
// }

// static void ashell_timer_isr1(const void *arg)
// {
// 	struct acts_time *acts_time_reg = (struct acts_time *)ASSHLL_TIME1_BASE_REG;
// 	if(acts_time_reg->tx_ctl & TX_CTL_ZIPD)
// 	{
// 		acts_time_reg->tx_ctl &= TX_CTL_ZIPD;
// 		printk("%s:%d\n",__func__,__LINE__);
// 	}
// 	return;
// }

static void ashell_timer_isr2(const void *arg)
{
	struct acts_time *acts_time_reg = (struct acts_time *)ASSHLL_TIME2_BASE_REG;
	if(acts_time_reg->tx_ctl & TX_CTL_ZIPD)
	{
		acts_time_reg->tx_ctl |= TX_CTL_ZIPD;
		printk("%s:%d\n",__func__,__LINE__);
	}
	return;
}

static void ashell_timer_isr3(const void *arg)
{
	struct acts_time *acts_time_reg = (struct acts_time *)ASSHLL_TIME3_BASE_REG;
	if(acts_time_reg->tx_ctl & TX_CTL_ZIPD)
	{
		acts_time_reg->tx_ctl |= TX_CTL_ZIPD;
		printk("%s:%d\n",__func__,__LINE__);
	}
	return;
}

static void ashell_timer_isr4(const void *arg)
{
	struct acts_time *acts_time_reg = (struct acts_time *)ASSHLL_TIME4_BASE_REG;
	if(acts_time_reg->tx_ctl & TX_CTL_ZIPD)
	{
		acts_time_reg->tx_ctl |= TX_CTL_ZIPD;
		printk("%s:%d\n",__func__,__LINE__);
	}
	return;
}

static void ashell_timer_isr5(const void *arg)
{
	struct acts_time *acts_time_reg = (struct acts_time *)ASSHLL_TIME5_BASE_REG;
	if(acts_time_reg->tx_ctl & TX_CTL_ZIPD)
	{
		acts_time_reg->tx_ctl |= TX_CTL_ZIPD;
		printk("%s:%d\n",__func__,__LINE__);
	}
	return;
}

/* @brief command to time src test */
static int cmd_time_src(const struct shell *shell,
			      size_t argc, char **argv)
{
	int time_t;
	int time_handle;
	time_handle = atoi(argv[1]);
	time_t = atoi(argv[2]);
	printk("argc:%d,time_handle:%d,time_s:%d\n",argc,time_handle,time_t);

	struct acts_time *acts_time_reg = NULL;
	acts_reset_peripheral(RESET_ID_TIMER2);
	acts_reset_peripheral(RESET_ID_TIMER3);
	acts_reset_peripheral(RESET_ID_TIMER4);
	acts_reset_peripheral(RESET_ID_TIMER5);
	switch (time_handle)
	{
	// case 0:
	// 	acts_time_reg = (struct acts_time *)ASSHLL_TIME0_BASE_REG;
	// 	sys_write32(sys_read32(ASSHLL_CMUD_DEV1) | ASHLL_CUMD_TIME0_EN,ASSHLL_CMUD_DEV1);
	// 	IRQ_CONNECT(IRQ_ID_TIMER0, 1, ashell_timer_isr0,0, 0);
	// 	sys_write32(sys_read32(ASSHLL_TIME0_BASE_REG) | TX_CTL_EN | TX_CTL_ZIEN,
	// 				ASSHLL_TIME0_BASE_REG);
	// 	sys_write32(sys_read32(ASSHLL_TIME0_BASE_REG+0x04) | TX_VAL_VAL(time_t*HOST_CLK),
	// 				ASSHLL_TIME0_BASE_REG+0x04);
	// 	irq_enable(IRQ_ID_TIMER0);
	// 	break;
	// case 1:
	// 	acts_time_reg = (struct acts_time *)ASSHLL_TIME1_BASE_REG;
	// 	sys_write32(sys_read32(ASSHLL_CMUD_DEV1) | ASHLL_CUMD_TIME1_EN,ASSHLL_CMUD_DEV1);
	// 	IRQ_CONNECT(IRQ_ID_TIMER1, 1, ashell_timer_isr1,0, 0);
	// 	sys_write32(sys_read32(ASSHLL_TIME1_BASE_REG) | TX_CTL_EN | TX_CTL_ZIEN,
	// 				ASSHLL_TIME1_BASE_REG);
	// 	sys_write32(sys_read32(ASSHLL_TIME1_BASE_REG+0x04) | TX_VAL_VAL(time_t*HOST_CLK),
	// 				ASSHLL_TIME1_BASE_REG+0x04);
	// 	irq_enable(IRQ_ID_TIMER1);
	// 	break;
	case 2:
		acts_time_reg = (struct acts_time *)ASSHLL_TIME2_BASE_REG;
		sys_write32(sys_read32(ASSHLL_CMUD_DEV1) | ASHLL_CUMD_TIME2_EN,ASSHLL_CMUD_DEV1);
		IRQ_CONNECT(IRQ_ID_TIMER2, 1, ashell_timer_isr2,0, 0);
		sys_write32(sys_read32(ASSHLL_TIME2_BASE_REG) | TX_CTL_EN | TX_CTL_ZIEN,
					ASSHLL_TIME2_BASE_REG);
		sys_write32(sys_read32(ASSHLL_TIME2_BASE_REG+0x04) | TX_VAL_VAL(time_t*HOST_CLK),
					ASSHLL_TIME2_BASE_REG+0x04);
		irq_enable(IRQ_ID_TIMER2);
		break;
	case 3:
		acts_time_reg = (struct acts_time *)ASSHLL_TIME3_BASE_REG;
		sys_write32(sys_read32(ASSHLL_CMUD_DEV1) | ASHLL_CUMD_TIME3_EN,ASSHLL_CMUD_DEV1);
		sys_write32(sys_read32(ASSHLL_TIME3_BASE_REG) | TX_CTL_EN | TX_CTL_ZIEN,
					ASSHLL_TIME3_BASE_REG);
		sys_write32(sys_read32(ASSHLL_TIME3_BASE_REG+0x04) | TX_VAL_VAL(time_t*HOST_CLK),
					ASSHLL_TIME3_BASE_REG+0x04);
		IRQ_CONNECT(IRQ_ID_TIMER3, 1, ashell_timer_isr3,0, 0);
		irq_enable(IRQ_ID_TIMER3);
		break;
	case 4:
		acts_time_reg = (struct acts_time *)ASSHLL_TIME4_BASE_REG;
		sys_write32(sys_read32(ASSHLL_CMUD_DEV1) | ASHLL_CUMD_TIME4_EN,ASSHLL_CMUD_DEV1);
		sys_write32(sys_read32(ASSHLL_TIME4_BASE_REG) | TX_CTL_EN | TX_CTL_ZIEN,
					ASSHLL_TIME4_BASE_REG);
		sys_write32(sys_read32(ASSHLL_TIME4_BASE_REG+0x04) | TX_VAL_VAL(time_t*HOST_CLK),
					ASSHLL_TIME4_BASE_REG+0x04);
		IRQ_CONNECT(IRQ_ID_TIMER4, 1, ashell_timer_isr4,0, 0);
		irq_enable(IRQ_ID_TIMER4);
		break;
  #ifdef CONFIG_SOC_FALCON
	case 5:
		acts_time_reg = (struct acts_time *)ASSHLL_TIME5_BASE_REG;
		sys_write32(sys_read32(ASSHLL_CMUD_DEV1) | ASHLL_CUMD_TIME5_EN,ASSHLL_CMUD_DEV1);
		sys_write32(sys_read32(ASSHLL_TIME5_BASE_REG) | TX_CTL_EN | TX_CTL_ZIEN,
					ASSHLL_TIME5_BASE_REG);
		sys_write32(sys_read32(ASSHLL_TIME5_BASE_REG+0x04) | TX_VAL_VAL(time_t*HOST_CLK),
					ASSHLL_TIME5_BASE_REG+0x04);
		IRQ_CONNECT(IRQ_ID_TIMER5, 1, ashell_timer_isr5,0, 0);
		irq_enable(IRQ_ID_TIMER5);
		break;
  #endif
	default:
		break;
	}

	// /*enable timer and irq*/
	// acts_time_reg->tx_ctl |= TX_CTL_EN | TX_CTL_ZIEN;
	// /*set time second*/
	// acts_time_reg->tx_val |= TX_VAL_VAL(time_t*1000);

	printk("%08x,t%d_ctl:%08x\n",(uint32_t)acts_time_reg,time_handle,acts_time_reg->tx_ctl);
	printk("t%d_val:%08x\n",time_handle,acts_time_reg->tx_val);
	printk("t%d_cnt:%08x\n",time_handle,acts_time_reg->tx_cnt);
	printk("t%d_ctl_tmp:%08x\n",time_handle,acts_time_reg->tx_ctl_tmp);
	// k_sleep(K_MSEC(10000));
	return 0;
}
#endif

/* @brief command to dump the audio controller registers */
static int cmd_dump_register(const struct shell *shell,
			      size_t argc, char **argv)
{
	struct device *dev = NULL;

	if (argc != 2) {
		shell_error(shell, "Invalid parameter");
		shell_fprintf(shell, SHELL_NORMAL,
				"Usage: dump_reg [dac|i2stx|spdiftx|adc|i2srx|spdifrx|anc]\n");
		return -1;
	}

	if (!strcmp(argv[1], "dac")) {
#ifdef CONFIG_AUDIO_OUT_DAC_SUPPORT
		dev = (struct device *)DEVICE_DT_GET(DACNODE);
#endif
	} else if (!strcmp(argv[1], "i2stx0")) {
#ifdef CONFIG_AUDIO_OUT_I2STX_SUPPORT
  #if DT_NODE_HAS_STATUS(I2STX0NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2STX0NODE);
  #endif
	} else if (!strcmp(argv[1], "i2stx1")) {
  #if DT_NODE_HAS_STATUS(I2STX1NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2STX1NODE);
  #endif
#if defined(CONFIG_SOC_SERIES_FALCON)
	} else if (!strcmp(argv[1], "i2stx2")) {
  #if DT_NODE_HAS_STATUS(I2STX2NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2STX2NODE);
  #endif
	} else if (!strcmp(argv[1], "i2stx3")) {
  #if DT_NODE_HAS_STATUS(I2STX3NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2STX3NODE);
	#endif
	} else if (!strcmp(argv[1], "i2stx4")) {
  #if DT_NODE_HAS_STATUS(I2STX4NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2STX4NODE);
  #endif
	} else if (!strcmp(argv[1], "i2stx5")) {
  #if DT_NODE_HAS_STATUS(I2STX5NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2STX5NODE);
  #endif
#endif
#endif
	} else if (!strcmp(argv[1], "spdiftx")) {
  #ifdef CONFIG_AUDIO_OUT_SPDIFTX_SUPPORT
    #if DT_NODE_HAS_STATUS(SPDIFTXNODE, okay)
		dev = (struct device *)DEVICE_DT_GET(SPDIFTXNODE);
    #endif
  #endif
	} else if (!strcmp(argv[1], "adc")) {
  #ifdef CONFIG_AUDIO_IN_ADC_SUPPORT
		dev = (struct device *)DEVICE_DT_GET(ADCNODE);
  #endif
	} else if (!strcmp(argv[1], "i2srx")) {
#ifdef CONFIG_AUDIO_IN_I2SRX_SUPPORT
  #if DT_NODE_HAS_STATUS(I2SRX0NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2SRX0NODE);
  #endif
	} else if (!strcmp(argv[1], "i2srx1")) {
  #if DT_NODE_HAS_STATUS(I2SRX1NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2SRX1NODE);
  #endif
#if defined(CONFIG_SOC_SERIES_FALCON)
	} else if (!strcmp(argv[1], "i2srx2")) {
  #if DT_NODE_HAS_STATUS(I2SRX2NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2SRX2NODE);
  #endif
	} else if (!strcmp(argv[1], "i2srx3")) {
  #if DT_NODE_HAS_STATUS(I2SRX3NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2SRX3NODE);
  #endif
	} else if (!strcmp(argv[1], "i2srx4")) {
  #if DT_NODE_HAS_STATUS(I2SRX4NODE, okay)
		dev = (struct device *)DEVICE_DT_GET(I2SRX4NODE);
  #endif
#endif
#endif
	} else if (!strcmp(argv[1], "spdifrx")) {
  #ifdef CONFIG_AUDIO_IN_SPDIFRX_SUPPORT
    #if DT_NODE_HAS_STATUS(SPDIFRXNODE, okay)
		dev = (struct device *)DEVICE_DT_GET(SPDIFRXNODE);
    #endif
  #endif
	} else if (!strcmp(argv[1], "anc")) {
// #ifdef CONFIG_AUDIO_IN_ANC_SUPPORT
// 		dev = (struct device *)DEVICE_DT_GET(PHY_ANC_DEV_NAME);
// #endif
// 	} else if (!strcmp(argv[1], "pdmtx")) {
// #ifdef CONFIG_AUDIO_OUT_PDMTX_SUPPORT
// 		dev = (struct device *)DEVICE_DT_GET(CONFIG_AUDIO_PDMTX_0_NAME);
// #endif
	} else
		shell_error(shell, "invalid %s", argv[1]);

	if (dev)
		phy_audio_control(dev, PHY_CMD_DUMP_REGS, NULL);

	return 0;
}

#ifdef CONFIG_AUDIO_DRIVER_STREAM_SHELL

/* @brief command to start playing */
static int cmd_play_start(const struct shell *shell,
			      size_t argc, char **argv)
{
	struct audio_play_attr play_attr = {0};
	uint32_t val;
	audio_play_handle handle;
	int ret;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_TYPE_KEY, &val))
		play_attr.chl_type = val;
	else
		play_attr.chl_type = AUDIO_CHANNEL_DAC;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_FIFO_SRC_KEY, &val))
		play_attr.src_type = val;
	else
		play_attr.src_type = FIFO_SEL_DMA;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_WIDTH_KEY, &val))
		play_attr.chl_width = val;
	else
		play_attr.chl_width = CHANNEL_WIDTH_16BITS;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_SAMPLE_RATE_KEY, &val))
		play_attr.sr = val;
	else
		play_attr.sr = SAMPLE_RATE_48KHZ;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_FIFO_TYPE_KEY, &val))
		play_attr.fifo_type = val;
	else
		play_attr.fifo_type = AOUT_FIFO_DAC0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_LEFT_VOL_KEY, &val))
		play_attr.left_vol = (int32_t)val;
	else
		play_attr.left_vol = 0; /* 0dB */

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_RIGHT_VOL_KEY, &val))
		play_attr.right_vol = (int32_t)val;
	else
		play_attr.right_vol = 0; /* 0dB */

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_RELOAD_KEY, &val))
		play_attr.reload_en = val;
	else
		play_attr.reload_en = 0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		play_attr.id = val;
	else
		play_attr.id = 0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_ADDA_KEY, &val))
		play_attr.adda_en = val;
	else
		play_attr.adda_en = 0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_ZERO_KEY, &val))
		play_attr.zero_mute = val;
	else
		play_attr.zero_mute = 0;

	printk("play_attr.zero_mute %d \n",play_attr.zero_mute);

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_PLAY_MONO_KEY, &val))
		play_attr.mono_en = val;
	else
		play_attr.mono_en = 0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_PLAY_PERF_DETAIL_KEY, &val))
		play_attr.perf_detail_en = val;
	else
		play_attr.perf_detail_en = 0;

	if (play_attr.id >= AUDIO_PLAY_MAX_HANLDER) {
		LOG_ERR("invalid channel id %d", play_attr.id);
		return -EINVAL;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_HW_TRIGGER_SRC_KEY, &val))
		play_attr.hw_trigger_src = val + 1;
	else
		play_attr.hw_trigger_src = 0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_DMA_INTERLEAVED_EN, &val))
		play_attr.dma_separated_en = val;
	else
		play_attr.dma_separated_en = 0;

  if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_FILTER_KEY, &val))
    play_attr.filter = val;
  else
    play_attr.filter = 0;

	if (audio_player[play_attr.id])
		audio_play_stop(audio_player[play_attr.id]);

	handle = audio_play_create(&play_attr);
	if (!handle)
		return -EFAULT;

	audio_player[play_attr.id] = handle;

	ret = audio_play_config(handle);
	if (ret)
		return ret;

	ret = audio_play_start(handle);
	if (ret)
		return ret;

	return ret;
}

/* @brief command to stop playing */
static int cmd_play_stop(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint32_t val;
	uint8_t id;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		id = val;
	else
		id = 0;

	if (id >= AUDIO_PLAY_MAX_HANLDER) {
		LOG_ERR("invalid channel id %d", id);
		return -EINVAL;
	}

	if (audio_player[id])
		audio_play_stop(audio_player[id]);

	return 0;
}

/* @brief command to control playing dynamically */
static int cmd_play_ioctl(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint32_t val, param = 0;
	uint16_t cmd, id = 0;
	int ret = 0;
	bool is_in = false;
	uint8_t fifo_type;
	uint8_t fifo_from_dsp;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_CMD_KEY, &val)) {
		cmd = val;
	} else {
		LOG_ERR("invalid cmd");
		return -EINVAL;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_PARAM_KEY, &val)) {
		param = val;
		is_in = true;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		id = (val < AUDIO_PLAY_MAX_HANLDER) ? val : 0;
	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_FIFO_TYPE_KEY, &val))
		fifo_type = val;
	else
		fifo_type = AOUT_FIFO_DAC0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_FIFO_SRC_KEY, &val))
		fifo_from_dsp = val;
	else
		fifo_from_dsp = FIFO_SEL_DMA;

	if (!audio_player[id]) {
		LOG_WRN("audio player[%d] does not start yet", id);
		struct audio_play_attr attr = {0};
		audio_player[id] = audio_play_create(&attr);
	}

	LOG_INF("play command:%d param:%d", cmd, param);

	if (cmd == AOUT_CMD_GET_VOLUME) {
		volume_setting_t volume = {0};

		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&volume);
		if (!ret) {
			LOG_INF("Left volume: %d", volume.left_volume);
			LOG_INF("Right_volume: %d", volume.right_volume);
		} else {
			LOG_ERR("Get volume error:%d", ret);
		}
	} else if (cmd == AOUT_CMD_SET_VOLUME) {
		volume_setting_t volume = {0};

		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_LEFT_VOL_KEY, &val))
			volume.left_volume = val;
		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_RIGHT_VOL_KEY, &val))
			volume.right_volume = val;

		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&volume);
		if (ret) {
			LOG_ERR("Set volume error:%d", ret);
		}
	} else if (cmd == AOUT_CMD_SPDIF_SET_CHANNEL_STATUS) {
		audio_spdif_ch_status_t ch_status = {0};

		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_CMD_SPDIF_CSL_KEY, &val))
			ch_status.csl = val;
		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_CMD_SPDIF_CSH_KEY, &val))
			ch_status.csh = val;

		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&ch_status);
		if (ret) {
			LOG_ERR("Set SPDIF status error:%d", ret);
		}
	} else if (cmd == AOUT_CMD_SPDIF_GET_CHANNEL_STATUS) {
		audio_spdif_ch_status_t ch_status = {0};

		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&ch_status);
		if (ret) {
			LOG_ERR("Get SPDIF status error:%d", ret);
		} else {
			LOG_INF("SPDIF CSL: 0x%x", ch_status.csl);
			LOG_INF("SPDIF CSH: 0x%x", ch_status.csh);
		}
	} else if (cmd == AOUT_CMD_SET_FIFO_SRC) {
		dac_fifosrc_setting_t dac_fifosrc_setting = {0};
		if(AOUT_FIFO_DAC0 == fifo_type)
			dac_fifosrc_setting.fifo_idx = AOUT_FIFO_DAC0;
		else
			dac_fifosrc_setting.fifo_idx = AOUT_FIFO_DAC1;
		dac_fifosrc_setting.fifo_from_dsp = fifo_from_dsp;
		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&dac_fifosrc_setting);
		if (!ret) {
			LOG_ERR("setting fifi_from mcu fail\n");
		}
  } else if (cmd == AOUT_CMD_SET_APS) {
    aps_seting_param aps_seting = {0};
    aps_seting.aps_mode = APS_FRACTIONAL;
		aps_seting.aps_level = param;
		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&aps_seting);
		if (ret !=0 ) {
			LOG_ERR("setting aps fail\n");
		}
	} else {
		ret = audio_out_control(audio_player[id]->aout_dev,
				audio_player[id]->aout_handle, cmd, (void *)&param);
		if (ret) {
			LOG_ERR("execute cmd:%d error:%d", cmd, ret);
		} else {
			if (!is_in) {
				LOG_INF("cmd:%d result:%d", cmd, param);
			}
		}
	}

	return ret;
}

/* @brief audio i2srx SRD(sample rate detection) callback */
static int audio_i2srx_srd_cb(void *cb_data, uint32_t cmd, void *param)
{
	switch (cmd) {
		case I2SRX_SRD_FS_CHANGE:
			LOG_INF("New sample rate %d", *(audio_sr_sel_e *)param);
			break;
		case I2SRX_SRD_WL_CHANGE:
			LOG_INF("New width length %d", *(audio_i2s_srd_wl_e *)param);
			break;
		case I2SRX_SRD_TIMEOUT:
			LOG_INF("SRD timeout");
			break;
		default:
			LOG_ERR("Error command %d", cmd);
			return -EFAULT;
	}

	return 0;
}

/* @brief audio spdifrx SRD(sample rate detection) callback */
static int audio_spdifrx_srd_cb(void *cb_data, uint32_t cmd, void *param)
{
	switch (cmd) {
		case SPDIFRX_SRD_FS_CHANGE:
      if (param)
        LOG_WRN("New sample rate %d", *(uint8_t *)param);
			break;
		case SPDIFRX_SRD_TIMEOUT:
      LOG_WRN("SRD timeout");
			break;
    case SPDIFRX_REV_ERR:
      LOG_WRN("spdif rev error");
			break;
    case SPDIFRX_REV_DATA:
      LOG_WRN("spdif rev data");
			break;
		default:
      LOG_WRN("Error command %d", cmd);
			return -EFAULT;
	}

	return 0;
}

/* @brief read data callback from the low level audio record device */
static int audio_rec_read_data_cb(void *callback_data, uint32_t reason)
{
	static uint32_t rec_timestamp = 0;
	static uint32_t rec_total_size = 0; /* per-second total size  */
	audio_record_handle handle = (audio_record_handle)callback_data;
	uint32_t delta, len = handle->audio_buffer_size / 2;
	uint8_t *buf = NULL;

	if (AIN_DMA_IRQ_HF == reason) {
		buf = handle->audio_buffer;
	} else if (AIN_DMA_IRQ_TC == reason) {
		buf = handle->audio_buffer + len;
	} else {
		LOG_ERR("invalid reason:%d", reason);
		return 0;
	}

	delta = (uint32_t)k_cyc_to_ns_floor64(k_cycle_get_32() - rec_timestamp);
	rec_total_size += len;

	if (handle->attribute.adda_en)
		ring_buf_put(&shell_audio_ringbuf, buf, len);
	#if CONFIG_FILE_SYSTEM
	if (handle->attribute.rec_file)
	{
		cap_device.buf = buf;
		k_work_submit(&cap_device.work);
	}
  #endif
	if (delta > 1000000000UL) {
		if (handle->attribute.dump_len)
			AUDIO_DUMP_MEM(buf, handle->attribute.dump_len);

		rec_timestamp = k_cycle_get_32();
		LOG_INF("** record[%d] performance %dB/s ** \n",
                               handle->attribute.id, rec_total_size);
		rec_total_size = 0;
	}

	return 0;
}

/* @brief Configure the extral infomation to the low level audio record device */
static void audio_record_ext_config(audio_record_handle handle)
{
	int ret = 0;

	if (!handle) {
		LOG_ERR("null handle");
		return;
	}
if (handle->attribute.chl_type & AUDIO_CHANNEL_ADC) {
	if (handle->attribute.hw_trigger_src) {
		--handle->attribute.hw_trigger_src;
		ret = audio_in_control(handle->ain_dev,
					handle->ain_handle, AIN_CMD_SET_ADC_TRIGGER_SRC,
					&handle->attribute.hw_trigger_src);
		if (!ret) {
			LOG_INF("set ADC external IRQ trigger source %d ok",
				handle->attribute.hw_trigger_src);
		}
	}
  }
  if ((handle->attribute.chl_type & AUDIO_CHANNEL_I2SRX) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2SRX1) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2SRX2) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2SRX3) ||
      (handle->attribute.chl_type & AUDIO_CHANNEL_I2SRX4)){
	  if (handle->attribute.hw_trigger_src) {
      --handle->attribute.hw_trigger_src;
      ret = audio_in_control(handle->ain_dev,
            handle->ain_handle, AIN_CMD_SET_I2SRX_TRIGGER_SRC,
            &handle->attribute.hw_trigger_src);
      if (!ret) {
        LOG_INF("set I2SRX external IRQ trigger source %d ok",
          handle->attribute.hw_trigger_src);
      }
      i2s_ext_trigger_ctl_t trigger_ctl = {0};
      trigger_ctl.trigger_ctl = (uint8_t)SHELL_I2SRX_TRIGGER_CONTROL_DEFAULT;
      ret = audio_in_control(handle->ain_dev, handle->ain_handle,
        AIN_CMD_I2SRX_TRIGGER_CONTROL, &trigger_ctl);

      if (!ret) {
        LOG_INF("set I2SRX external IRQ trigger control %d ok",
        (uint32_t)SHELL_I2SRX_TRIGGER_CONTROL_DEFAULT);
      }
    }
  }
  if (handle->attribute.chl_type & AUDIO_CHANNEL_SPDIFRX) {
    if (handle->attribute.hw_trigger_src) {
      --handle->attribute.hw_trigger_src;
      ret = audio_in_control(handle->ain_dev,
            handle->ain_handle, AIN_CMD_SET_SPDIFRX_TRIGGER_SRC,
            &handle->attribute.hw_trigger_src);
      if (!ret) {
        LOG_INF("set SPDIFRX external IRQ trigger source %d ok",
          handle->attribute.hw_trigger_src);
      }
      spdif_ext_trigger_ctl_t trigger_ctl = {0};
      trigger_ctl.trigger_ctl = (uint8_t)SHELL_SPDIFRX_TRIGGER_CONTROL_DEFAULT;
      ret = audio_in_control(handle->ain_dev, handle->ain_handle,
        AIN_CMD_SPDIFRX_TRIGGER_CONTROL, &trigger_ctl);

      if (!ret) {
        LOG_INF("set SPDIFRX external IRQ trigger control %d ok",
        (uint32_t)SHELL_SPDIFRX_TRIGGER_CONTROL_DEFAULT);
      }
    }
  }
	if (handle->attribute.dma_separated_en) {
		uint8_t mode = LEFT_MUTE_RIGHT_MONO_MODE;
		ret = audio_in_control(handle->ain_dev,
						handle->ain_handle, AIN_CMD_SET_SEPARATED_MODE, &mode);
		if (ret) {
			LOG_INF("set DMA interleaved mode error:%d", ret);
		}
	}
return;
}

/* @brief Configure the low level audio device to record */
static int audio_record_config(audio_record_handle handle)
{
  if(handle == NULL)
    return -EINVAL;
	ain_param_t ain_param = {0};
	adc_setting_t adc_setting = {0};
	i2srx_setting_t i2srx_setting = {0};
	spdifrx_setting_t spdifrx_setting = {0};
	/* initialize name info for a device */
#if CONFIG_FILE_SYSTEM
	strcpy(cap_device.name, "CAP_dev");
	cap_device.buf = handle->audio_buffer;
	cap_device.buf_size = handle->audio_buffer_size /2;
	k_work_init(&cap_device.work,rec_to_file);
	rec_fs_init();
#endif
	/* initialize work item for printing device's error messages */
	/* open audio power gating leopard*/
	// sys_write32(sys_read32(PWRGATE_DIG) | (0x1 << 26), PWRGATE_DIG);
	if (!handle)
		return -EINVAL;

	memset(&ain_param, 0, sizeof(ain_param_t));

	ain_param.sample_rate = handle->attribute.sr;
	ain_param.callback = audio_rec_read_data_cb;
	ain_param.cb_data = (void *)handle;
	ain_param.reload_setting.reload_addr = handle->audio_buffer;
	ain_param.reload_setting.reload_len = handle->audio_buffer_size;
	ain_param.channel_type = handle->attribute.chl_type;
	ain_param.channel_width = handle->attribute.chl_width;
	ain_param.output_to = FIFO_SEL_DMA;
	switch (handle->attribute.chl_type) {
		case AUDIO_CHANNEL_ADC:
			adc_setting.device = handle->attribute.input_dev;
			uint8_t i;
			for (i = 0; i < ADC_CH_NUM_MAX; i++) {
				adc_setting.gain.ch_gain[i] = handle->attribute.ch_gain[i];
			}
			ain_param.adc_setting = &adc_setting;
			break;
		case AUDIO_CHANNEL_I2SRX:
		case AUDIO_CHANNEL_I2SRX1:
		case AUDIO_CHANNEL_I2SRX2:
		case AUDIO_CHANNEL_I2SRX3:
		case AUDIO_CHANNEL_I2SRX4:
			/* SRD is only used in i2s slave mode */
			i2srx_setting.srd_callback = audio_i2srx_srd_cb;
			i2srx_setting.cb_data = handle;
			ain_param.i2srx_setting = &i2srx_setting;
			break;
		case AUDIO_CHANNEL_SPDIFRX:
			spdifrx_setting.srd_callback = audio_spdifrx_srd_cb;
			spdifrx_setting.cb_data = handle;
			ain_param.spdifrx_setting = &spdifrx_setting;
			break;
		default:
			LOG_ERR("Unsupport channel type: %d", handle->attribute.chl_type);
			return -ENOTSUP;
	}

	handle->ain_handle = audio_in_open(handle->ain_dev, &ain_param);
	if (!handle->ain_handle)
		return -EFAULT;

	audio_record_ext_config(handle);

    return 0;
}

/* @brief create an audio record instance */
static audio_record_handle audio_record_create(struct audio_record_attr *attr)
{
	struct device *dev;
	audio_record_handle hdl = NULL;
	static struct audio_record_object record_object[AUDIO_RECORD_MAX_HANLDER];

  #if DT_NODE_HAS_STATUS(AUDIOINNODE, okay)
	dev = (struct device *)DEVICE_DT_GET(AUDIOINNODE);
	if (!dev) {
		LOG_ERR("Failed to get the audio in device %s", DEVICE_DT_NAME(AUDIOINNODE));
		return NULL;
	}
  #endif

	hdl = &record_object[attr->id];
	memset(hdl, 0, sizeof(struct audio_record_object));

    hdl->audio_buffer_size = SHELL_AUDIO_BUFFER_SIZE;

#ifdef SHELL_ADC_USE_DIFFERENT_BUFFER
	if (attr->id)
		hdl->audio_buffer =  (uint8_t *)shell_audio_buffer1;
	else
		hdl->audio_buffer =  (uint8_t *)shell_audio_buffer;
#else
    hdl->audio_buffer =  (uint8_t *)shell_audio_buffer;
#endif

	if (attr->adda_en) {
		LOG_INF("enable ADDA ring buffer");
		ring_buf_init(&shell_audio_ringbuf,
			SHELL_AUDIO_ADDA_BUFFER_SIZE, (uint8_t *)shell_audio_adda_buffer);
	}

	memcpy(&hdl->attribute, attr, sizeof(struct audio_record_attr));
    hdl->ain_dev = dev;

    return hdl;
}

/* @brief start record */
static int audio_record_start(audio_record_handle handle)
{
	return audio_in_start(handle->ain_dev, handle->ain_handle);
}

/* @brief stop record */
static void audio_record_stop(audio_record_handle handle)
{
	if (handle && handle->ain_handle) {
		audio_in_stop(handle->ain_dev, handle->ain_handle);
		audio_in_close(handle->ain_dev, handle->ain_handle);
		audio_recorder[handle->attribute.id & (AUDIO_RECORD_MAX_HANLDER - 1)] = NULL;
	}
  #if CONFIG_FILE_SYSTEM
	fs_close(&record_file);
  #endif
}

/* @brief command to creat a recorder channel instance */
static int cmd_record_create(const struct shell *shell,
			      size_t argc, char **argv)
{
	struct audio_record_attr record_attr = {0};
	uint32_t val;
	audio_record_handle handle;
	int ret;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_TYPE_KEY, &val))
		record_attr.chl_type = val;
	else
		record_attr.chl_type = AUDIO_CHANNEL_ADC;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_WIDTH_KEY, &val))
		record_attr.chl_width = val;
	else
		record_attr.chl_width = CHANNEL_WIDTH_16BITS;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_SAMPLE_RATE_KEY, &val))
		record_attr.sr = val;
	else
		record_attr.sr = SAMPLE_RATE_48KHZ;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_INPUT_DEV_KEY, &val))
		record_attr.input_dev = val;
	else
#ifdef CONFIG_SOC_SERIES_PEARLRIVER
		record_attr.input_dev = ADC0_INPUT | ADC1_INPUT;
#else
		record_attr.input_dev = ADC0_INPUT | ADC1_INPUT;
#endif

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH0_GAIN_KEY, &val))
		record_attr.ch_gain[0] = (int16_t)val;
	else
		record_attr.ch_gain[0] = 220; /* 0dB */

#if (ADC_CH_NUM_MAX >= 2)
	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH1_GAIN_KEY, &val))
		record_attr.ch_gain[1] = (int16_t)val;
	else
		record_attr.ch_gain[1] = 220; /* 0dB */
#endif

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH2_GAIN_KEY, &val))
		record_attr.ch_gain[2] = (int16_t)val;
	else
		record_attr.ch_gain[2] = 220; /* 0dB */

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH3_GAIN_KEY, &val))
		record_attr.ch_gain[3] = (int16_t)val;
	else
		record_attr.ch_gain[3] = 220; /* 0dB */

  #if (ADC_CH_NUM_MAX == 8)
  record_attr.ch_gain[4] = 220; /* 0dB */
  record_attr.ch_gain[5] = 220; /* 0dB */
  record_attr.ch_gain[6] = 220; /* 0dB */
  record_attr.ch_gain[7] = 220; /* 0dB */
#endif

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_DUMP_LEN_KEY, &val)) {
		record_attr.dump_len = val;
		LOG_INF("Dump length: %d", record_attr.dump_len);
	} else {
		record_attr.dump_len = 16;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		record_attr.id = val;
	else
		record_attr.id = 0;

	if (record_attr.id >= AUDIO_RECORD_MAX_HANLDER) {
		LOG_ERR("invalid channel id %d", record_attr.id);
		return -EINVAL;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_HW_TRIGGER_SRC_KEY, &val))
		record_attr.hw_trigger_src = val + 1;
	else
		record_attr.hw_trigger_src = 0;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_ADDA_KEY, &val))
		record_attr.adda_en = val;
	else
		record_attr.adda_en = 0;
#if CONFIG_FILE_SYSTEM
	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_RECORD_FILE, &val))
		record_attr.rec_file = val;
	else
		record_attr.rec_file = 0;
#endif
	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_DMA_INTERLEAVED_EN, &val))
		record_attr.dma_separated_en = val;
	else
		record_attr.dma_separated_en = 0;

	if (audio_recorder[record_attr.id])
		audio_record_stop(audio_recorder[record_attr.id]);

	handle = audio_record_create(&record_attr);
	if (!handle)
		return -EFAULT;

	ret = audio_record_config(handle);
	if (ret)
		return ret;

	audio_recorder[record_attr.id] = handle;

	return ret;

}

/* @brief command to start recording */
static int cmd_record_start(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint32_t val;
	uint8_t id;
	int ret;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		id = val;
	else
		id = 0;

	if (!audio_recorder[id]) {
		LOG_ERR("audio recorder[%d] does not create yet", id);
		return -ENXIO;
	}

	ret = audio_record_start(audio_recorder[id]);
	if (ret) {
		LOG_ERR("recorder[id:%d] start error:%d", id, ret);
	} else {
		LOG_INF("recorder[id:%d] start successfully", id);
	}

	return ret;
}

/* @brief command to stop recording */
static int cmd_record_stop(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint32_t val;
	uint8_t id;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		id = val;
	else
		id = 0;

	if (id >= AUDIO_RECORD_MAX_HANLDER) {
		LOG_ERR("invalid channel id %d", id);
		return -EINVAL;
	}

	if (audio_recorder[id])
		audio_record_stop(audio_recorder[id]);

	return 0;
}


/* @brief command to cat pcm energy average value */
static int cmd_record_cat_pcm_energy(const struct shell *shell,
			      size_t argc, char **argv)
{
	int len;
	int recor_data_sum=0;
	int16_t temp_value = 0;
	memset(shell_audio_record_buffer, 0, SHELL_AUDIO_RECORD_SAVE_BUFFER_SIZE);
	len=ring_buf_get(&shell_audio_ringbuf, (uint8_t *)shell_audio_record_buffer,
				ring_buf_size_get(&shell_audio_ringbuf));
	for (size_t i = 0; i <= len/2; i++)
	{
		if(shell_audio_record_buffer[i] < 0)
			temp_value= 0 -shell_audio_record_buffer[i];
		else
			temp_value = shell_audio_record_buffer[i];
		recor_data_sum+=(int)temp_value;
	}
	printk("=len:%d record_data_ave:%d\n",len,recor_data_sum/(len/2));
	if(ring_buf_size_get(&shell_audio_ringbuf) > 0)
		printk("==ring_buf :%d",ring_buf_size_get(&shell_audio_ringbuf));
	return 0;
}

static int daudio_24bit_data_compare()
{
  int len;
  int i;
  int compare_start_num=0;
  bool compare_result=false;
  memset(shell_audio_record_buffer, 0, SHELL_AUDIO_RECORD_SAVE_BUFFER_SIZE);
  ring_buf_get(&shell_audio_ringbuf, (uint8_t *)shell_audio_record_buffer,
    ring_buf_size_get(&shell_audio_ringbuf));
  //Waiting for data to fill up ringbuff
  k_msleep(10);
  len=ring_buf_get(&shell_audio_ringbuf, (uint8_t *)shell_audio_record_buffer,
    ring_buf_size_get(&shell_audio_ringbuf));
  for (i = 0; i <= len/2; i += 2)
  {
    if(i < 16)
    {
      LOG_INF("shell_audio_record_buffer:%04x,%04x",
         shell_audio_record_buffer[i],shell_audio_record_buffer[i+1]);
    }
    if(((shell_audio_record_buffer[i+1] ==
            (L1khz_R2khz_Dat_Sine_24bits[0] & 0xffff0000) >>16)) &&
            ((shell_audio_record_buffer[i] & 0xff00) ==
            (L1khz_R2khz_Dat_Sine_24bits[0] & 0xff00)))
    {
      compare_start_num = i;
      LOG_WRN("compare_start_num=%d\n",i);
      break;
    }
    if(i > len/4-1)
    {
      LOG_WRN("test fail can't find data head:i=%d\n",i);
      compare_result =false;
      goto bit24_test_out;
    }
  }
  for ( i = compare_start_num; i < len/2; i++)
  {
    if(shell_audio_record_buffer[i] != shell_audio_buffer1[i])
    {
      compare_result = false;
      goto bit24_test_out;
    }
    else
      compare_result = true;
  }
  bit24_test_out:
  if(compare_result)
    LOG_WRN("compare size len:%d 24bit data test pass===\n",len-compare_start_num);
  else
    LOG_WRN("24bit data test fail:i=%d\n",i);
	return 0;
}

static int daudio_16bit_data_compare()
{
  int len;
  int i;
  int compare_start_num=0;
  bool compare_result=false;
  memset(shell_audio_record_buffer, 0, SHELL_AUDIO_RECORD_SAVE_BUFFER_SIZE);
  ring_buf_get(&shell_audio_ringbuf, (uint8_t *)shell_audio_record_buffer,
    ring_buf_size_get(&shell_audio_ringbuf));
  //Waiting for data to fill up ringbuff
  k_msleep(10);
  len=ring_buf_get(&shell_audio_ringbuf, (uint8_t *)shell_audio_record_buffer,
    ring_buf_size_get(&shell_audio_ringbuf));
  for ( i = 0; i <= len/2; i++)
  {
    if(i < 16)
    {
      LOG_DBG("shell_audio_record_buffer:%04x\n",shell_audio_record_buffer[i]);
    }
    if(shell_audio_record_buffer[i] == L1khz_R2khz_Dat_Sine[0])
    {
      compare_start_num = i;
      LOG_WRN("compare_start_num=%d\n",i);
      break;
    }
    if(i > len/2-1)
    {
      LOG_WRN("test fail can't find 16bit data head:i=%d\n",i);
      compare_result =false;
      goto test_out;
    }
  }
  for ( i = compare_start_num; i < len/2; i++)
  {
    if(shell_audio_record_buffer[i] != shell_audio_buffer1[i])
    {
      compare_result = false;
      goto test_out;
    }
    else
      compare_result = true;
  }
test_out:
  if(compare_result)
    LOG_WRN("compare size len:%d 16bit data test pass===\n",i-compare_start_num);
  else
    LOG_WRN("16bit data test fail:i=%d\n",i);
  return 0;
}

/* @brief command to compare i2s,spdif send and receive data */
static int cmd_daudio_data_compare(const struct shell *shell,
			      size_t argc, char **argv)
{
  uint32_t val;
  uint8_t id;
  uint8_t chl_width;
  #if SIN_WAVE
      printk("The test data does not meet the requirements\n");
      return -EINVAL;
  #endif
	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		id = val;
	else
		id = 0;

	if (id >= AUDIO_RECORD_MAX_HANLDER) {
		LOG_ERR("invalid channel id %d", id);
		return -EINVAL;
	}
  chl_width = audio_recorder[id]->attribute.chl_width;
  LOG_WRN("data chl_width=%d\n",chl_width);
  if(chl_width == 3)
    daudio_24bit_data_compare();
  else
    daudio_16bit_data_compare();
  return 0;
}

/* @brief command to control recording dynamically */
static int cmd_record_ioctl(const struct shell *shell,
			      size_t argc, char **argv)
{
	uint32_t val, param = 0;
	uint16_t cmd;
	uint8_t id = 0;
	int ret = 0;
	bool is_in = false;

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_CMD_KEY, &val)) {
		cmd = val;
	} else {
		LOG_ERR("invalid cmd");
		return -EINVAL;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_PARAM_KEY, &val)) {
		param = val;
		is_in = true;
	}

	if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CHL_INDEX_KEY, &val))
		id = (val < AUDIO_RECORD_MAX_HANLDER) ? val : 0;

	if (!audio_recorder[id]) {
		LOG_ERR("audio recorder[%d] does not create yet", id);
		return -ENXIO;
	}

	if (cmd == AIN_CMD_SET_ADC_GAIN) {
		adc_gain gain = {0};

		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH0_GAIN_KEY, &val))
			gain.ch_gain[0] = val;

#if (ADC_CH_NUM_MAX == 2)
		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH1_GAIN_KEY, &val))
			gain.ch_gain[1] = val;
#endif

#if (ADC_CH_NUM_MAX == 4)
		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH2_GAIN_KEY, &val))
			gain.ch_gain[2] = val;
		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_CH2_GAIN_KEY, &val))
			gain.ch_gain[3] = val;
#endif
		ret = audio_in_control(audio_recorder[id]->ain_dev,
				audio_recorder[id]->ain_handle, cmd, (void *)&gain);
		if (ret) {
			LOG_ERR("Set gain error:%d", ret);
		}
	} else if ((cmd == AIN_CMD_GET_ADC_LEFT_GAIN_RANGE)
			|| (cmd == AIN_CMD_GET_ADC_RIGHT_GAIN_RANGE)) {
		adc_gain_range range = {0};

		ret = audio_in_control(audio_recorder[id]->ain_dev,
				audio_recorder[id]->ain_handle, cmd, (void *)&range);
		if (ret) {
			LOG_ERR("Get gain range error:%d", ret);
		} else {
			LOG_INF("gain range [%d..%d]", range.min, range.max);
		}
	} else if (cmd == AIN_CMD_SPDIF_GET_CHANNEL_STATUS) {
		audio_spdif_ch_status_t ch_status = {0};

		ret = audio_in_control(audio_recorder[id]->ain_dev,
				audio_recorder[id]->ain_handle, cmd, (void *)&ch_status);
		if (ret) {
			LOG_ERR("Get SPDIF status error:%d", ret);
		} else {
			LOG_INF("SPDIF CSL: 0x%x", ch_status.csl);
			LOG_INF("SPDIF CSH: 0x%x", ch_status.csh);
		}
	} else if (cmd == AIN_CMD_BIND_CHANNEL) {
		uint8_t bind_id;
		if (!cmd_search_value_by_key(argc, argv, SHELL_CMD_IOCTL_CMD_BIND_ID_KEY, &val)) {
			bind_id = val;
			if (bind_id > AUDIO_RECORD_MAX_HANLDER) {
				LOG_ERR("invalid bind id %d", bind_id);
				return -EINVAL;
			}
		} else {
			LOG_ERR("no bind id");
			return -ENOTSUP;
		}
		LOG_INF("bind session id %d", bind_id);

		param = (uint32_t)audio_recorder[bind_id]->ain_handle;

		ret = audio_in_control(audio_recorder[id]->ain_dev,
				audio_recorder[id]->ain_handle, cmd, (void *)param);
	} else {
		ret = audio_in_control(audio_recorder[id]->ain_dev,
				audio_recorder[id]->ain_handle, cmd, (void *)&param);
		if (ret) {
			LOG_ERR("execute cmd:%d error:%d", cmd, ret);
		} else {
			if (is_in) {
				LOG_INF("cmd:%d result:%d", cmd, param);
			}
		}
	}

	return ret;
}
#endif

#ifdef CONFIG_AUDIO_DEBUG_TRACE
/* @brief command to show the audio debug trace information */
static int cmd_audio_debug_trace(const struct shell *shell,
			      size_t argc, char **argv)
{
	if ((argc > 1) && !strcmp(argv[1], "clear"))
		audio_debug_trace_clear();
	else
		audio_debug_trace_info();

	return 0;
}
#endif

char *cmd_i2s_record[4]= {
  "record",
  "chl_type=16",
  "adda_en",
  "chl_width=3",
  };

char *cmd_adc_se_record[6]= {
  "record",
  "ch0_gain=0",
  "ch1_gain=0",
  "input_dev=3",
  "adda_en",
  "chl_width=3",
  };

char *cmd_adc_diff_record[6]= {
  "record",
  "ch2_gain=0",
  "ch3_gain=0",
  "input_dev=12",
  "adda_en",
  "chl_width=3",
  };

char *cmd_dac_i2stx5_play[4]= {
  "play",
  "chl_type=2049",
  "adda_en",
  "chl_width=3",
  };

char *cmd_dac_play_fir[4]= {
  "play",
  "adda_en",
  "chl_width=3",
  "filter=1",
  };

char *cmd_dac_play_iir[4]= {
  "play",
  "adda_en",
  "chl_width=3",
  "filter=3",
  };

char *cmd_dac_i2stx5_play_fir[5]= {
  "play",
  "chl_type=2049",
  "adda_en",
  "chl_width=3",
  "filter=1",
  };

char *cmd_dac_i2stx5_play_iir[5]= {
  "play",
  "chl_type=2049",
  "adda_en",
  "chl_width=3",
  "filter=3",
  };

char *cmd_dac_fir_ioctl[3]= {
  "ioctl",
  "cmd=164",
  "param=1",
  };

char *cmd_dac_iir_ioctl[3]= {
  "ioctl",
  "cmd=164",
  "param=3",
  };

char *cmd_adc_iir_ioctl[3]= {
  "ioctl",
  "cmd=23",
  "param=8",
  };

static int audio_mode1(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 4, cmd_i2s_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 5, cmd_dac_i2stx5_play_fir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_play_ioctl(NULL, 3, cmd_dac_fir_ioctl);
  return 0;
}

static int audio_mode2(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 6, cmd_adc_se_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 5, cmd_dac_i2stx5_play_fir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_play_ioctl(NULL, 3, cmd_dac_fir_ioctl);
  return 0;
}

static int audio_mode3(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 6, cmd_adc_se_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 5, cmd_dac_i2stx5_play_iir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_record_ioctl(NULL, 3, cmd_adc_iir_ioctl);
  // cmd_play_ioctl(NULL, 3, cmd_dac_iir_ioctl);
  return 0;
}

static int audio_mode20(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 6, cmd_adc_se_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 4, cmd_dac_play_fir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_play_ioctl(NULL, 3, cmd_dac_fir_ioctl);
  return 0;
}

static int audio_mode30(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 6, cmd_adc_se_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 4, cmd_dac_play_iir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_record_ioctl(NULL, 3, cmd_adc_iir_ioctl);
  // cmd_play_ioctl(NULL, 3, cmd_dac_iir_ioctl);
  return 0;
}


static int audio_mode4(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 6, cmd_adc_diff_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  cmd_play_start(NULL, 5, cmd_dac_i2stx5_play_iir);
  // cmd_record_ioctl(NULL, 3, cmd_adc_iir_ioctl);
  // cmd_play_ioctl(NULL, 3, cmd_dac_iir_ioctl);
  return 0;
}

static int audio_mode5(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 4, cmd_i2s_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 5, cmd_dac_i2stx5_play_fir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_play_ioctl(NULL, 3, cmd_dac_fir_ioctl);
  return 0;
}

static int audio_mode6(const struct shell *shell,
			      size_t argc, char **argv)
{
  cmd_record_stop(NULL, 0, NULL);
  cmd_play_stop(NULL, 0, NULL);
  cmd_record_create(NULL, 4, cmd_i2s_record);
  cmd_record_start(NULL, 0, NULL);
  cmd_play_start(NULL, 5, cmd_dac_i2stx5_play_iir);
  // cmd_play_start(NULL, 4, cmd_dac_i2stx5_play);
  // cmd_play_ioctl(NULL, 3, cmd_dac_iir_ioctl);
  return 0;
}
#ifdef CONFIG_AUDIO_DRIVER_STREAM_SHELL
SHELL_STATIC_SUBCMD_SET_CREATE(sub_audio_play,
	SHELL_CMD(start, NULL, "Play start.", cmd_play_start),
	SHELL_CMD(stop, NULL, "Play stop.", cmd_play_stop),
	SHELL_CMD(ioctl, NULL, "Play io control and comands.", cmd_play_ioctl),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_audio_record,
	SHELL_CMD(create, NULL, "Record create an instance.", cmd_record_create),
	SHELL_CMD(start, NULL, "Record start.", cmd_record_start),
	SHELL_CMD(stop, NULL, "Record stop.", cmd_record_stop),
	SHELL_CMD(cat_pcm_energy, NULL, "cat record data.", cmd_record_cat_pcm_energy),
	SHELL_CMD(daudio_data_compare, NULL, "cat record data.", cmd_daudio_data_compare),
	SHELL_CMD(ioctl, NULL, "Play io control and comands.", cmd_record_ioctl),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_audio_cmd_com,
  SHELL_CMD(cmd_audio_mode1, NULL, "audio_mode1.", audio_mode1),
  SHELL_CMD(cmd_audio_mode2, NULL, "audio_mode2.", audio_mode2),
  SHELL_CMD(cmd_audio_mode3, NULL, "audio_mode3.", audio_mode3),
  SHELL_CMD(cmd_audio_mode20, NULL, "audio_mode20.", audio_mode20),
  SHELL_CMD(cmd_audio_mode30, NULL, "audio_mode30.", audio_mode30),
  SHELL_CMD(cmd_audio_mode4, NULL, "audio_mode4.", audio_mode4),
  SHELL_CMD(cmd_audio_mode5, NULL, "audio_mode5.", audio_mode5),
  SHELL_CMD(cmd_audio_mode6, NULL, "audio_mode6.", audio_mode6),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);
#endif

SHELL_STATIC_SUBCMD_SET_CREATE(sub_acts_audio,
	#ifdef TIME_SRC_TRIGGER
	SHELL_CMD(time_src, NULL, "time_src test.", cmd_time_src),
	#endif
	SHELL_CMD(dump_reg, NULL, "Dump register.", cmd_dump_register),
#ifdef CONFIG_AUDIO_DRIVER_STREAM_SHELL
	SHELL_CMD(play, &sub_audio_play, "Audio play.", NULL),
	SHELL_CMD(record, &sub_audio_record, "Audio record.", NULL),
  SHELL_CMD(cmd_com, &sub_audio_cmd_com, "Audio cmd com.", NULL),
#endif
#ifdef CONFIG_AUDIO_DEBUG_TRACE
	SHELL_CMD(debug, NULL, "Audio debug trace.", cmd_audio_debug_trace),
#endif
	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(audio, &sub_acts_audio, "Actions audio commands", NULL);
