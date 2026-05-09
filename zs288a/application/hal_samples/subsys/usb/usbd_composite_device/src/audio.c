/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>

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
#include <drivers/audio/audio_out.h>
#include <drivers/audio/audio_in.h>
#include <zephyr/sys/ring_buffer.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(audio_samples, LOG_LEVEL_INF);

#define AUDIO_DUMP_MEM(data, len)                                                                  \
    {                                                                                              \
        uint32_t i;                                                                                \
        for (i = 0; i < len; i += 4) {                                                             \
            LOG_INF("0x%08x ", *(uint32_t *)&data[i]);                                             \
        }                                                                                          \
    }

#define SHELL_DAC_TRIGGER_CONTROL_DEFAULT (BIT(3) | BIT(1) | BIT(0))

/**
 * struct audio_play_attr
 * @brief Audio play attribute.
 */
struct audio_play_attr {
    uint16_t chl_type;           /* channel type */
    uint8_t chl_width;           /* channel width */
    uint8_t sr;                  /* sample rate */
    uint8_t fifo_type;           /* fifo type */
    int32_t left_vol;            /* left volume */
    int32_t right_vol;           /* right volume */
    uint8_t id;                  /* channel index */
    uint8_t hw_trigger_src;      /* hw irq sources to trigger DAC start */
    uint8_t reload_en: 1;        /* reload enable flag */
    uint8_t adda_en: 1;          /* ADC => DAC enable */
    uint8_t mono_en: 1;          /* mono mode enable  */
    uint8_t zero_mute: 1;        /*zero mute */
    uint8_t perf_detail_en: 1;   /* performance detail information enable */
    uint8_t dma_separated_en: 1; /* DMA interleaved enable */
    uint8_t reserved: 3;
};

/**
 * struct audio_play_objects
 * @brief The resource that belongs to audio player.
 */
struct audio_play_object {
#define AUDIO_PLAY_START_FLAG          (1 << 0)
#define AUDIO_PLAY_SAMPLES_CNT_EN_FLAG (1 << 1)
#define AUDIO_PLAY_SDM_CNT_EN_FLAG     (1 << 2)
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
#define AUDIO_PLAY_MAX_HANLDER (8)
static audio_play_handle audio_player[AUDIO_PLAY_MAX_HANLDER];

/* statistics audio play total size */
static uint64_t audio_play_total_size;

/**
 * struct audio_record_attr
 * @brief Audio record attribute.
 */
struct audio_record_attr {
    uint32_t chl_type;               /* channel type */
    uint8_t chl_width;               /* channel width */
    uint8_t sr;                      /* sample rate */
    uint8_t dump_len;                /* the length of data that per-second dump */
    uint8_t id;                      /* channel id */
    int16_t ch_gain[ADC_CH_NUM_MAX]; /* ADC left gain */
    uint16_t input_dev;              /* input audio device */
    uint8_t hw_trigger_src;          /* hw irq sources to trigger ADC start */
    uint8_t adda_en: 1;              /* ADC => DAC enable */
    uint8_t rec_file: 1;             /* record to file */
    uint8_t dma_separated_en: 1;     /* DMA interleaved enable */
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
#define AUDIO_RECORD_MAX_HANLDER (8)
static audio_record_handle audio_recorder[AUDIO_RECORD_MAX_HANLDER];
#define AUDIO_RECORD_SAVE_BUFF_CNT (0x1)
#define AUDIO_BUFFER_SIZE          (1024)
#define AUDIO_ADDA_BUFFER_SIZE     (AUDIO_BUFFER_SIZE * AUDIO_RECORD_SAVE_BUFF_CNT)
#define SHELL_AUDIO_REC_BUFFER_CNT (128)

#define SHELL_AUDIO_RECORD_SAVE_BUFFER_SIZE (AUDIO_BUFFER_SIZE * AUDIO_RECORD_SAVE_BUFF_CNT)

static int16_t dac_buffer0[AUDIO_BUFFER_SIZE / 2];
static int16_t adc_buffer[AUDIO_BUFFER_SIZE / 2];
static int16_t audio_adda_out_buffer[AUDIO_ADDA_BUFFER_SIZE / 2];
static int16_t audio_adda_in_buffer[AUDIO_ADDA_BUFFER_SIZE / 2];

static struct ring_buf shell_audio_out_ringbuf;
static struct ring_buf shell_audio_in_ringbuf;

static uint32_t get_audio_out_fifo_type(int dev_id)
{
    uint32_t fifo_type = 0;
    switch (dev_id) {
    case 0:
        fifo_type = AOUT_FIFO_DAC0;
        break;
    default:
        fifo_type = AOUT_FIFO_DAC0;
    }
    return fifo_type;
}

static uint32_t get_audio_out_chl_type(int dev_id)
{
    uint32_t chl_type = 0;
    switch (dev_id) {
    case 0:
        chl_type = AUDIO_CHANNEL_DAC;
        break;
    default:
        chl_type = AUDIO_CHANNEL_DAC;
    }
    return chl_type;
}

static uint32_t get_audio_in_chl_type(int dev_id)
{
    uint32_t chl_type = 0;
    switch (dev_id) {
    case 0:
        chl_type = AUDIO_CHANNEL_ADC;
        break;
    default:
        chl_type = AUDIO_CHANNEL_ADC;
    }
    return chl_type;
}

/* @brief The callback from the low level audio play device for the request to write more data */
static int audio_play_write_data_cb(void *handle, uint32_t reason)
{
    audio_play_handle hdl = (audio_play_handle)handle;
    uint32_t len, delta;
    uint8_t *buf = NULL;
    int ret;
    static uint32_t play_timestamp = 0;
    // printk("p-cb\n");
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
    if ((AOUT_FIFO_DAC0 == hdl->attribute.fifo_type) ||
        (AOUT_FIFO_DAC1 == hdl->attribute.fifo_type)) {
        if (AOUT_DMA_IRQ_TC == reason) {
            LOG_ERR("*");
        }
    }
#endif

    delta = (uint32_t)k_cyc_to_ns_floor64(k_cycle_get_32() - play_timestamp);
    if (hdl->flags & AUDIO_PLAY_START_FLAG) {
        hdl->play_total_size += len;
    }

    if (!hdl->attribute.reload_en) {
#ifdef DAC_PCMBUF_DEBUG
        audio_out_control(hdl->aout_dev, hdl->aout_handle, AOUT_CMD_GET_FIFO_AVAILABLE_LEN,
                          &hdl->pcmbuf_avail_origin);
#endif

        if (hdl->attribute.adda_en && shell_audio_out_ringbuf.buffer) {
            len = ring_buf_get(&shell_audio_out_ringbuf, buf, len);
            if (!len) {
                printk("e\n");
                memset(buf, 0, hdl->audio_buffer_size / 2);
                len = hdl->audio_buffer_size / 2;
            }
        }

        ret = audio_out_write(hdl->aout_dev, hdl->aout_handle, buf, len);
        if (ret) {
            LOG_ERR("write data error:%d", ret);
            return ret;
        }

#ifdef DAC_PCMBUF_DEBUG
        audio_out_control(hdl->aout_dev, hdl->aout_handle, AOUT_CMD_GET_FIFO_AVAILABLE_LEN,
                          &hdl->pcmbuf_avail);
#endif
    }

    // if (delta > 1000000000UL) {
    //   play_timestamp = k_cycle_get_32();
    //   audio_play_perf_detail();
    // }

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

    if (handle->attribute.hw_trigger_src) {
        --handle->attribute.hw_trigger_src;
        ret = audio_out_control(handle->aout_dev, handle->aout_handle, AOUT_CMD_SET_DAC_TRIGGER_SRC,
                                &handle->attribute.hw_trigger_src);
        if (!ret) {
            LOG_INF("set DAC external IRQ trigger source %d ok", handle->attribute.hw_trigger_src);
        }

        dac_ext_trigger_ctl_t trigger_ctl = {0};
        trigger_ctl.trigger_ctl = (uint8_t)SHELL_DAC_TRIGGER_CONTROL_DEFAULT;
        ret = audio_out_control(handle->aout_dev, handle->aout_handle, AOUT_CMD_DAC_TRIGGER_CONTROL,
                                &trigger_ctl);

        if (!ret) {
            LOG_INF("set DAC external IRQ trigger control %d ok",
                    (uint32_t)SHELL_DAC_TRIGGER_CONTROL_DEFAULT);
        }
    }

    if (handle->attribute.perf_detail_en) {
        ret = audio_out_control(handle->aout_dev, handle->aout_handle, AOUT_CMD_RESET_SAMPLE_CNT,
                                NULL);
        if (!ret) {
            handle->flags |= AUDIO_PLAY_SAMPLES_CNT_EN_FLAG;
            LOG_INF("enable samples counter function");
        }

        ret = audio_out_control(handle->aout_dev, handle->aout_handle, AOUT_CMD_GET_SAMPLE_CNT,
                                &count);
        if (!ret) {
            LOG_INF("orign samples counter:%d", count);
        }

        if (handle->attribute.chl_type == AUDIO_CHANNEL_DAC) {
            ret = audio_out_control(handle->aout_dev, handle->aout_handle,
                                    AOUT_CMD_RESET_DAC_SDM_SAMPLE_CNT, NULL);

            if (!ret) {
                handle->flags |= AUDIO_PLAY_SDM_CNT_EN_FLAG;
                LOG_INF("enable sdm counter function");
            }

            ret = audio_out_control(handle->aout_dev, handle->aout_handle,
                                    AOUT_CMD_GET_DAC_SDM_SAMPLE_CNT, &count);
            if (!ret) {
                LOG_INF("origin sdm samples counter:%d", count);
            }
        }
    }

    if (handle->attribute.dma_separated_en) {
        ret = audio_out_control(handle->aout_dev, handle->aout_handle, AOUT_CMD_SET_SEPARATED_MODE,
                                NULL);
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
    aout_param.input_to = 1; // FIFO_SEL_DMA
    LOG_INF("sr:%d channel type:0x%x fifo type:%d width:%d", aout_param.sample_rate,
            aout_param.channel_type, aout_param.outfifo_type, aout_param.channel_width);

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

    handle->aout_handle = audio_out_open(handle->aout_dev, (void *)&aout_param);
    if (!handle->aout_handle) {
        return -EFAULT;
    }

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
#else
    return NULL;
#endif

    hdl = &play_object[attr->id];
    memset(hdl, 0, sizeof(struct audio_play_object));
    switch (attr->id) {
    case 0:
        hdl->audio_buffer = (uint8_t *)dac_buffer0;
        break;
    default:
        hdl->audio_buffer = (uint8_t *)dac_buffer0;
        break;
    }
    hdl->audio_buffer_size = AUDIO_BUFFER_SIZE;

    if (!attr->adda_en) {
    } else {
        memset(hdl->audio_buffer, 0, AUDIO_BUFFER_SIZE);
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
        ret = audio_out_write(handle->aout_dev, handle->aout_handle, handle->audio_buffer,
                              handle->audio_buffer_size);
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

    if (all_stop_flag) {
        audio_play_total_size = 0;
    }
}

/* @brief command to start playing */
static int cmd_play_start(int dev_id, bool adda)
{
    struct audio_play_attr play_attr = {0};
    audio_play_handle handle;
    int ret;

    play_attr.chl_type = get_audio_out_chl_type(dev_id);
    play_attr.chl_width = CHANNEL_WIDTH_24BITS;
    play_attr.sr = SAMPLE_RATE_48KHZ;
    play_attr.fifo_type = get_audio_out_fifo_type(dev_id);
    play_attr.left_vol = 0;  /* 0dB */
    play_attr.right_vol = 0; /* 0dB */
    play_attr.reload_en = 0;
    play_attr.id = dev_id;
    play_attr.adda_en = adda;
    play_attr.zero_mute = 0;
    play_attr.mono_en = 0;
    play_attr.perf_detail_en = 0;
    play_attr.hw_trigger_src = 0;
    play_attr.dma_separated_en = 0;

    if (audio_player[play_attr.id]) {
        audio_play_stop(audio_player[play_attr.id]);
    }

    handle = audio_play_create(&play_attr);
    if (!handle) {
        return -EFAULT;
    }

    audio_player[play_attr.id] = handle;

    ret = audio_play_config(handle);
    if (ret) {
        return ret;
    }

    ret = audio_play_start(handle);
    if (ret) {
        return ret;
    }

    return ret;
}

/* @brief command to stop playing */
static int cmd_play_stop(int dev_id)
{
    uint8_t id;
    id = 0;

    if (id >= AUDIO_PLAY_MAX_HANLDER) {
        LOG_ERR("invalid channel id %d", id);
        return -EINVAL;
    }

    if (audio_player[id]) {
        audio_play_stop(audio_player[id]);
    }

    return 0;
}

/* @brief command to control playing dynamically */
static int cmd_play_ioctl(int dev_id)
{
    uint16_t id = 0;
    int ret = 0;
    volume_setting_t volume = {0};
    volume.left_volume = 10000;
    volume.right_volume = 10000;

    ret = audio_out_control(audio_player[id]->aout_dev, audio_player[id]->aout_handle,
                            AOUT_CMD_SET_VOLUME, (void *)&volume);
    if (ret) {
        LOG_ERR("Set volume error:%d", ret);
    }

    return ret;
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

    if (handle->attribute.adda_en) {
        ring_buf_put(&shell_audio_in_ringbuf, buf, len);
    }

    if (delta > 1000000000UL) {
        if (handle->attribute.dump_len) {
            AUDIO_DUMP_MEM(buf, handle->attribute.dump_len);
        }

        rec_timestamp = k_cycle_get_32();
        LOG_INF("** record[%d] performance %dB/s ** \n", handle->attribute.id, rec_total_size);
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

    if (handle->attribute.hw_trigger_src) {
        --handle->attribute.hw_trigger_src;
        ret = audio_in_control(handle->ain_dev, handle->ain_handle, AIN_CMD_SET_ADC_TRIGGER_SRC,
                               &handle->attribute.hw_trigger_src);
        if (!ret) {
            LOG_INF("set ADC external IRQ trigger source %d ok", handle->attribute.hw_trigger_src);
        }
    }

    if (handle->attribute.dma_separated_en) {
        uint8_t mode = LEFT_MUTE_RIGHT_MONO_MODE;
        ret = audio_in_control(handle->ain_dev, handle->ain_handle, AIN_CMD_SET_SEPARATED_MODE,
                               &mode);
        if (ret) {
            LOG_INF("set DMA interleaved mode error:%d", ret);
        }
    }
}

/* @brief Configure the low level audio device to record */
static int audio_record_config(audio_record_handle handle)
{
    ain_param_t ain_param = {0};
    adc_setting_t adc_setting = {0};
    /* initialize work item for printing device's error messages */
    /* open audio power gating leopard*/
    // sys_write32(sys_read32(PWRGATE_DIG) | (0x1 << 26), PWRGATE_DIG);
    if (!handle) {
        return -EINVAL;
    }

    memset(&ain_param, 0, sizeof(ain_param_t));

    ain_param.sample_rate = handle->attribute.sr;
    ain_param.callback = audio_rec_read_data_cb;
    ain_param.cb_data = (void *)handle;
    ain_param.reload_setting.reload_addr = handle->audio_buffer;
    ain_param.reload_setting.reload_len = handle->audio_buffer_size;
    ain_param.channel_type = handle->attribute.chl_type;
    ain_param.channel_width = handle->attribute.chl_width;
    ain_param.output_to = 1; // FIFO_SEL_DMA
    switch (handle->attribute.chl_type) {
    case AUDIO_CHANNEL_ADC:
        adc_setting.device = handle->attribute.input_dev;
        uint8_t i;
        for (i = 0; i < ADC_CH_NUM_MAX; i++) {
            adc_setting.gain.ch_gain[i] = handle->attribute.ch_gain[i];
        }
        ain_param.adc_setting = &adc_setting;
        break;
    default:
        LOG_ERR("Unsupport channel type: %d", handle->attribute.chl_type);
        return -ENOTSUP;
    }

    handle->ain_handle = audio_in_open(handle->ain_dev, &ain_param);
    if (!handle->ain_handle) {
        return -EFAULT;
    }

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
#else
    return NULL;
#endif

    hdl = &record_object[attr->id];
    memset(hdl, 0, sizeof(struct audio_record_object));

    hdl->audio_buffer_size = AUDIO_BUFFER_SIZE;

    hdl->audio_buffer = (uint8_t *)adc_buffer;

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
}

/* @brief command to creat a recorder channel instance */
static int cmd_record_create(int dev_id, bool adda_en)
{
    struct audio_record_attr record_attr = {0};
    audio_record_handle handle;
    int ret;

    record_attr.chl_type = get_audio_in_chl_type(dev_id);
    record_attr.chl_width = CHANNEL_WIDTH_24BITS;
    record_attr.sr = SAMPLE_RATE_48KHZ;
    record_attr.input_dev = ADC0_INPUT | ADC1_INPUT;
    record_attr.ch_gain[0] = 0; /* 0dB */
    record_attr.ch_gain[1] = 0; /* 0dB */
    record_attr.dump_len = 16;
    record_attr.id = dev_id;

    if (record_attr.id >= AUDIO_RECORD_MAX_HANLDER) {
        LOG_ERR("invalid channel id %d", record_attr.id);
        return -EINVAL;
    }
    record_attr.hw_trigger_src = 0;

    record_attr.adda_en = adda_en;

    record_attr.rec_file = 0;

    record_attr.dma_separated_en = 0;

    if (audio_recorder[record_attr.id]) {
        audio_record_stop(audio_recorder[record_attr.id]);
    }

    handle = audio_record_create(&record_attr);
    if (!handle) {
        return -EFAULT;
    }

    ret = audio_record_config(handle);
    if (ret) {
        return ret;
    }

    audio_recorder[record_attr.id] = handle;

    return ret;
}

/* @brief command to start recording */
static int cmd_record_start(int dev_id)
{
    int ret;

    if (!audio_recorder[dev_id]) {
        LOG_ERR("audio recorder[%d] does not create yet", dev_id);
        return -ENXIO;
    }

    ret = audio_record_start(audio_recorder[dev_id]);
    if (ret) {
        LOG_ERR("recorder[id:%d] start error:%d", dev_id, ret);
    } else {
        LOG_INF("recorder[id:%d] start successfully", dev_id);
    }

    return ret;
}

/* @brief command to stop recording */
static int cmd_record_stop(int dev_id)
{
    if (dev_id >= AUDIO_RECORD_MAX_HANLDER) {
        LOG_ERR("invalid channel id %d", dev_id);
        return -EINVAL;
    }

    if (audio_recorder[dev_id]) {
        audio_record_stop(audio_recorder[dev_id]);
    }

    return 0;
}

/* @brief command to control recording dynamically */
static int cmd_record_ioctl(int dev_id)
{
    int ret = 0;
    adc_gain gain = {0};
    if (!audio_recorder[dev_id]) {
        LOG_ERR("audio recorder[%d] does not create yet", dev_id);
        return -ENXIO;
    }

    gain.ch_gain[0] = 120;
    gain.ch_gain[1] = 120;

    /* AIN_CMD_SET_ADC_GAIN = 1*/
    ret = audio_in_control(audio_recorder[dev_id]->ain_dev, audio_recorder[dev_id]->ain_handle, 1,
                           (void *)&gain);
    if (ret) {
        LOG_ERR("Set gain error:%d", ret);
    }

    return ret;
}

int audio_sample_main(void)
{
    printk("Hello Audio! %s\n", CONFIG_BOARD);

    LOG_INF("enable ADDA ring buffer");
    ring_buf_init(&shell_audio_out_ringbuf, AUDIO_ADDA_BUFFER_SIZE,
                  (uint8_t *)audio_adda_out_buffer);

    ring_buf_init(&shell_audio_in_ringbuf, AUDIO_ADDA_BUFFER_SIZE, (uint8_t *)audio_adda_in_buffer);

    return 0;
}

static bool audio_player_en;
static bool audio_mic_en;

int speaker_interface_enable_audio_player(void)
{
    int dev_id = 0;

    if (!audio_player_en) {
        audio_player_en = true;
        cmd_play_start(dev_id, true);
        cmd_play_ioctl(dev_id);
    }

    return 0;
}

int speaker_interface_disable_audio_player(void)
{
    int dev_id = 0;

    if (audio_player_en) {
        cmd_play_stop(dev_id);
        audio_player_en = false;
    }

    return 0;
}

int speaker_out_put_data(void *buf, uint32_t len)
{
    int ret;

    ret = ring_buf_put(&shell_audio_out_ringbuf, buf, len);
    // printk("put %d-%d\n", len, ret);
    return 0;
}

int mic_interface_enable_audio_record(void)
{
    int dev_id = 0;

    if (!audio_mic_en) {
        audio_mic_en = true;
        cmd_record_create(dev_id, true);
        cmd_record_start(dev_id);
        cmd_record_ioctl(dev_id);
    }

    return 0;
}

int mic_interface_disable_audio_record(void)
{
    int dev_id = 0;

    if (audio_mic_en) {
        cmd_record_stop(dev_id);
        audio_mic_en = false;
    }

    return 0;
}

int mic_in_get_data(void *buf, uint32_t len)
{
    int ret;

    ret = ring_buf_get(&shell_audio_in_ringbuf, buf, len);
    // printk("get %d-%d\n", len, ret);
    return 0;
}
