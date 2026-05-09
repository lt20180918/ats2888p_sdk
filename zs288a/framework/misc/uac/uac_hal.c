/*
 * USB Audio device(UAC + HID) HAL layer.
 *
 * Copyright (C) 2020 Actions Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <uac_hal.h>
#include "uac_device_desc.h"
#include "uac_hid_report_desc.h"
#ifdef CONFIG_NVRAM_CONFIG
#include <drivers/nvram_config.h>
#endif
#ifdef CONFIG_DVFS
#include "drivers/dvfs.h"
#endif

#define LOG_LEVEL LOG_LEVEL_DBG
#include <zephyr/logging/log.h>


/* USB max packet size */
#define UAC_TX_UNIT_SIZE	MAX_UPLOAD_PACKET
#define UAC_TX_DUMMY_SIZE	MAX_UPLOAD_PACKET

#define AUDIO_STREAM_INTER2	2
#define AUDIO_STREAM_INTER3	3

static uac_stream_format sink_format_arr[3]={
{CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_SINK_RESOLUTION_01, CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_01},
{CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_SINK_RESOLUTION_02, CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_02},
{CONFIG_USB_AUDIO_DOWNLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_SINK_RESOLUTION_03, CONFIG_USB_AUDIO_SINK_SAM_FREQ_DOWNLOAD_03},
};

static uac_stream_format source_format_arr[3]={
{CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_SOURCE_RESOLUTION_01, CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_01},
{CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_SOURCE_RESOLUTION_02, CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_02},
{CONFIG_USB_AUDIO_UPLOAD_CHANNEL_NUM, CONFIG_USB_AUDIO_SOURCE_RESOLUTION_03, CONFIG_USB_AUDIO_SOURCE_SAM_FREQ_UPLOAD_03},
};

static u32_t uac_tx_len;
static u32_t uac_rx_len;

static u8_t alt_download, alt_upload;

static void usb_audio_device_start_stop(bool start, u32_t bit_width);

typedef struct {
	os_work call_back_work;
	u16_t play_state:1;
	u16_t zero_frame_cnt:8;
	int pre_left_volume_db;
	int pre_right_volume_db;
	uac_event_e cb_event;
	int call_back_param;
	u8_t call_back_chan_num;
	uac_event_cb_t cb;
	io_stream_t download_stream;
	io_stream_t upload_stream;
	u8_t *upload_buffer;
	u8_t *download_buffer;
}usb_audio_info_t;
static usb_audio_info_t *p_usb_audio = NULL;

usb_audio_info_t *get_usb_audio_context(void)
{
	return p_usb_audio;
}

static uint32_t energy_statistics(const short *pcm_data, uint32_t samples_cnt)
{
	uint32_t sample_value = 0, i;
	int32_t temp_value;

	for (i = 0; i < samples_cnt; i++)
	{
		if (pcm_data[i] < 0)
			temp_value = 0 - pcm_data[i];
		else
			temp_value = pcm_data[i];
		sample_value += (uint32_t)temp_value;
	}

	return (sample_value / samples_cnt);
}

static void usb_audio_device_status_cb(enum usb_dc_status_code status, u8_t *param)
{
	int ret;
	uint32_t read_bytes;
	u8_t alt_setting, iface;
	bool audio_streaming_enabled;
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	/* Check the USB status and do needed action if required */
	switch (status) {
	case USB_DC_ERROR:
		LOG_INF("USB audio device error");
		break;
	case USB_DC_RESET:
		LOG_INF("USB audio device reset detected");
		break;
	case USB_DC_CONNECTED:
		LOG_INF("USB audio device connected");
		break;
	case USB_DC_CONFIGURED:
		LOG_INF("USB audio device configured");
		break;

	case USB_DC_INTERFACE:
		/* iface: the higher byte, alt_setting: the lower byte */
		iface = *(u16_t *)param >> 8;
		alt_setting = *(u16_t *)param & 0xff;
		LOG_INF("Set_Int: %d, alt_setting: %d", iface, alt_setting);
		switch (iface) {
			case AUDIO_STREAM_INTER2:
				/* start the first DMA transfer for OUT endpoint data. */
				alt_download = alt_setting;
				if (alt_download != 0) {
					uac_rx_len = ((sink_format_arr[alt_download-1].sample_rate / 1000) * sink_format_arr[alt_download-1].bit_width * sink_format_arr[alt_download-1].ch_number)>>3;
					ret=usb_audio_device_ep_read(usb_audio->download_buffer, uac_rx_len, &read_bytes);
					//printk("ret:%d, read_bytes:%d\n", ret, read_bytes);
				}
				break;

			case AUDIO_STREAM_INTER3:
				alt_upload = alt_setting;
				if (!alt_upload) {
					audio_streaming_enabled = false;
				} else {
					audio_streaming_enabled = true;
				}

				if (audio_streaming_enabled) {
					printk("ch_number:%d, bit_width:%d, sample_rate:%d\n", source_format_arr[alt_upload-1].ch_number, source_format_arr[alt_upload-1].bit_width, source_format_arr[alt_upload-1].sample_rate);
					uac_tx_len = ((source_format_arr[alt_upload-1].sample_rate / 1000) * source_format_arr[alt_upload-1].bit_width * source_format_arr[alt_upload-1].ch_number)>>3;
					printk("uac_tx_len:%d\n", uac_tx_len);
				} else {
					uac_tx_len=0;
				}

				usb_audio_device_start_stop(audio_streaming_enabled, source_format_arr[alt_upload-1].bit_width);
				break;

			default:
				LOG_ERR("Unavailable interface number");
				break;
		}
		break;

	case USB_DC_DISCONNECTED:
		LOG_INF("USB audio device disconnected");
		break;
	case USB_DC_SUSPEND:
		LOG_INF("USB audio device suspended");
		break;
	case USB_DC_RESUME:
		LOG_INF("USB audio device resumed");
		break;
	case USB_DC_HIGHSPEED:
		LOG_INF("USB audio device stack work in high-speed mode");
		break;
	case USB_DC_UNKNOWN:
	default:
		LOG_INF("USB audio unknown state");
		break;
	}
}

static int usb_audio_tx_unit(u8_t *buf, u32_t write_len)
{
	u32_t wrote;

	return usb_write(CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR, buf,
					write_len, &wrote);
}

static int usb_audio_tx_dummy(u32_t write_len)
{
	/* NOTE: Could use stack to save memory */
	static u8_t dummy_buf[UAC_TX_DUMMY_SIZE] __aligned(4);
	LOG_DBG("write_len:%d", write_len);
	u32_t wrote;
	return usb_write(CONFIG_USB_AUDIO_DEVICE_SOURCE_IN_EP_ADDR, dummy_buf,
					write_len, &wrote);
}

static void _usb_audio_stream_state_notify(uac_event_e stream_event)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	usb_audio->cb_event = stream_event;
	os_work_submit(&usb_audio->call_back_work);
}

static struct k_work_delayable usb_audio_dat_detect_work;
static u32_t usb_audio_cur_cnt, usb_audio_pre_cnt;

/* Work item process function */
static void usb_audio_handle_dat_detect(struct k_work *item)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (usb_audio_pre_cnt < usb_audio_cur_cnt) {
		usb_audio_pre_cnt = usb_audio_cur_cnt;
		os_delayed_work_submit(&usb_audio_dat_detect_work, 500);
	} else if (usb_audio_pre_cnt == usb_audio_cur_cnt) {
		if (usb_audio->play_state) {
			usb_audio->play_state = 0;
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_STOP);
		}
	}
}

/*energy saving*/
int _usb_audio_check_stream(short *pcm_data, u32_t samples)
{
	usb_audio_info_t *usb_audio_context = get_usb_audio_context();
	if(!usb_audio_context)
		return -1;

	if (energy_statistics(pcm_data, samples) == 0) {
		usb_audio_context->zero_frame_cnt++;
		if (usb_audio_context->play_state && usb_audio_context->zero_frame_cnt > 50) {
			usb_audio_context->play_state = 0;
			usb_audio_context->zero_frame_cnt = 0;
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_STOP);
		}
	} else {
		usb_audio_context->zero_frame_cnt = 0;
		if (!usb_audio_context->play_state) {
			usb_audio_context->play_state = 1;
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_START);
			os_delayed_work_submit(&usb_audio_dat_detect_work, 500);
			usb_audio_cur_cnt = 0;
			usb_audio_pre_cnt = 0;
		}
		usb_audio_cur_cnt++;
	}
	return 0;
}


static void _usb_audio_callback(struct k_work *work)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (usb_audio && usb_audio->cb) {
		usb_audio->cb(usb_audio->cb_event, usb_audio->call_back_param, usb_audio->call_back_chan_num);
	}
}

static void pcm_16to32bit(int *dst_buf, short *src_buf, uint32_t src_len)
{
	for (int i = 0; i < src_len; ++i) {
		*dst_buf++ = ((int) *src_buf++) << 16;
	}
}

static void pcm_24to32bit(int *dst_buf, u8_t *src_buf, uint32_t src_len)
{
	int src;
	for (int i = 0; i < src_len; i+=3) {
		memcpy(&src, src_buf +i, 3);
		src <<= 8;
		*dst_buf++ = src;
	}
}

static void pcm_32to24bit(u8_t *dst_buf, int *src_buf, uint32_t src_len)
{
	int dst_ofs = 0;
	int src;

	for (int i = 0; i < src_len; i++) {
		src = src_buf[i];
		src >>= 8;
		memcpy(dst_buf +dst_ofs, &src, 3);
		dst_ofs += 3;
	}
}

/*
 * Interrupt Context
 */
static void _usb_audio_device_in_ep_complete(u8_t ep, uint32_t *ret_bytes,
	enum usb_dc_ep_cb_status_code cb_status)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	LOG_DBG("complete: ep = 0x%02x  ep_status_code = %d", ep, cb_status);
	int tx_len = 0;
	int stream_len;

	/* In transaction request on this EP, send recording data to PC */
	if (USB_EP_DIR_IS_IN(ep)) {
		if(usb_audio->upload_stream && alt_upload > 0) {
			stream_len = stream_get_length(usb_audio->upload_stream);

			if(source_format_arr[alt_upload-1].bit_width == 24) {
				if(stream_len >= uac_tx_len/3*4) {
					u8_t bit32_buf[MAX_UPLOAD_PACKET];
					memset(bit32_buf, 0, sizeof(bit32_buf));
					stream_read(usb_audio->upload_stream, bit32_buf, uac_tx_len/3*4);
					pcm_32to24bit(usb_audio->upload_buffer, (int *)bit32_buf, uac_tx_len/3);
				}
			}
			else {
				if(stream_len >= uac_tx_len) {
					memset(usb_audio->upload_buffer, 0, uac_tx_len);
					stream_read(usb_audio->upload_stream, usb_audio->upload_buffer, uac_tx_len);
				}
			}

			//SYS_LOG_INF("-------> alt_upload %d, uac_tx_len %d", alt_upload, uac_tx_len);
			usb_audio_tx_unit(usb_audio->upload_buffer, uac_tx_len);
			tx_len = uac_tx_len;
		}
	}

	if(tx_len == 0) {
		LOG_WRN("in_ep: tx dummy! in %d\n", USB_EP_DIR_IS_IN(ep));
		usb_audio_tx_dummy(tx_len);
	}
}

/*
 * Interrupt Context
 */
static void _usb_audio_device_out_ep_complete(u8_t ep, uint32_t *ret_bytes,
		enum usb_dc_ep_cb_status_code cb_status)
{
	LOG_DBG("*ret_bytes:%d",*ret_bytes);

	usb_audio_info_t *usb_audio = get_usb_audio_context();
	u32_t read_bytes, ret;

	/* Out transaction on this EP, data is available for read */
	if (USB_EP_DIR_IS_OUT(ep) && cb_status == USB_DC_EP_DATA_OUT) {
		//01. Copy data to the next audio link
		uint32_t irq_lock_key = irq_lock();

		if(usb_audio->download_stream && alt_download>0) {
			if(stream_get_space(usb_audio->download_stream) >= uac_rx_len) {
				u8_t dst_buf[MAX_DOWNLOAD_PACKET];
				if(sink_format_arr[alt_download-1].bit_width == 16) {
					pcm_16to32bit((int *)dst_buf, (short *)usb_audio->download_buffer, uac_rx_len/2);
					stream_write(usb_audio->download_stream, dst_buf, uac_rx_len*2);
				}
				else if(sink_format_arr[alt_download-1].bit_width == 24) {
					pcm_24to32bit((int *)dst_buf, (u8_t *)usb_audio->download_buffer, uac_rx_len);
					stream_write(usb_audio->download_stream, dst_buf, uac_rx_len/3*4);
				}
				else {
					stream_write(usb_audio->download_stream, usb_audio->download_buffer, uac_rx_len);
				}
			}
			else{
				SYS_LOG_WRN("space %d not enough!", stream_get_space(usb_audio->download_stream));
			}
		}
		irq_unlock(irq_lock_key);
	}

	//02. start DMA for the next transfer
	memset(usb_audio->download_buffer, 0, uac_rx_len);
	ret=usb_audio_device_ep_read(usb_audio->download_buffer, uac_rx_len, &read_bytes);
}


static void usb_audio_device_start_stop(bool start, u32_t bit_width)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (!start) {
		usb_audio_source_inep_flush();
		/*
		 * Don't cleanup in "Set Alt Setting 0" case, Linux may send
		 * this before going "Set Alt Setting 1".
		 */
		/* uac_cleanup(); */
		usb_audio->cb_event = UAC_EVE_STREAM_PAUSE;
		usb_audio->call_back_param = 0;
		usb_audio->call_back_chan_num = 0;
		os_work_submit(&usb_audio->call_back_work);
	} else {
		/*
		 * First packet is all-zero in case payload be flushed (Linux
		 * may send "Set Alt Setting" several times).
		 */
		usb_audio->cb_event = UAC_EVE_STREAM_RESUME;
		usb_audio->call_back_param = bit_width;
		usb_audio->call_back_chan_num = 0;
		os_work_submit(&usb_audio->call_back_work);
		usb_audio_tx_dummy(uac_tx_len);
	}
}

int uac_set_download_stream(io_stream_t stream)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	uint32_t irq_lock_key = irq_lock();
	usb_audio->download_stream = stream;
	irq_unlock(irq_lock_key);
	SYS_LOG_INF("stream %p\n", stream);
	return 0;
}

int uac_set_upload_stream(io_stream_t stream)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	uint32_t irq_lock_key = irq_lock();
	usb_audio->upload_stream = stream;
	irq_unlock(irq_lock_key);
	SYS_LOG_INF("stream %p\n", stream);
	return 0;
}


int usb_host_sync_volume_to_device(int host_volume)
{
	int vol_db;

	if (host_volume == 0x0000) {
		vol_db = 0;
	} else {
		vol_db = (int)((host_volume - 65536)*10 / 256.0);
	}
	return vol_db;
}

/*channel number:
*/
static void usb_audio_device_vol_changed_notify(u8_t info_type, int chan_num, int *pstore_info)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	uac_event_e event;
	int volume_db = 0;
	int submit = 0;

	LOG_INF("info_type: %d chan_num: %d *pstore_info: 0x%04x", info_type, chan_num, *pstore_info);

	if (info_type == USOUND_SYNC_HOST_MUTE) {
		event = UAC_EVE_HOST_MUTE;
		submit = 1;
		LOG_INF("USOUND_SYNC_HOST_MUTE host set channel_%d: %d", chan_num, *pstore_info);
	} else if (info_type == USOUND_SYNC_HOST_UNMUTE) {
		event = UAC_EVE_HOST_UNMUTE;
		submit = 1;
		LOG_INF("USOUND_SYNC_HOST_UNMUTE host set channel_%d: %d", chan_num, *pstore_info);
	} else if (info_type == USOUND_SYNC_HOST_VOL_TYPE) {
		event = UAC_EVE_HOST_VOL_CHANGE;
		volume_db = usb_host_sync_volume_to_device(*pstore_info);
		LOG_INF("USOUND_SYNC_HOST_VOL_TYPE host set channel_%d volume: %d", chan_num, volume_db);
		if (chan_num == MAIN_CHANNEL_NUMBER1) {
			if (usb_audio  && volume_db != usb_audio->pre_left_volume_db){
				usb_audio->pre_left_volume_db = volume_db;
			}
		}
		else if(chan_num == MAIN_CHANNEL_NUMBER2){
			if (usb_audio  && volume_db != usb_audio->pre_right_volume_db){
				usb_audio->pre_right_volume_db = volume_db;
			}

			submit = 1;
		}
	}

	if(submit) {
		usb_audio->cb_event = event;
		usb_audio->call_back_param = volume_db;
		usb_audio->call_back_chan_num = chan_num;
		os_work_submit(&usb_audio->call_back_work);
	}
}

static int usb_audio_fix_dev_sn(void)
{
	int ret;
#ifdef CONFIG_NVRAM_CONFIG
	int read_len;

	u8_t mac_str[CONFIG_USB_DEVICE_STRING_DESC_MAX_LEN];

	read_len = nvram_config_get(CONFIG_APP_USB_DEVICE_AUDIO_SN, mac_str, CONFIG_USB_DEVICE_STRING_DESC_MAX_LEN);
	if (read_len < 0) {
		LOG_DBG("no sn data in nvram: %d", read_len);
		ret = usb_device_register_string_descriptor(DEV_SN_DESC, CONFIG_APP_USB_DEVICE_AUDIO_SN, strlen(CONFIG_APP_USB_DEVICE_AUDIO_SN));
		if (ret)
			return ret;
	} else {
		ret = usb_device_register_string_descriptor(DEV_SN_DESC, mac_str, read_len);
		if (ret)
			return ret;
	}
#else
	ret = usb_device_register_string_descriptor(DEV_SN_DESC, CONFIG_APP_USB_DEVICE_AUDIO_SN, strlen(CONFIG_APP_USB_DEVICE_AUDIO_SN));
		if (ret)
			return ret;
#endif
	return 0;
}

int uac_hal_init(uac_event_cb_t cb)
{
	usb_audio_info_t *usb_audio = NULL;
	int ret = 0;

	p_usb_audio = mem_malloc(sizeof(usb_audio_info_t));
	if(p_usb_audio == NULL)
		goto exit;

	usb_audio = p_usb_audio;
	memset(usb_audio, 0, sizeof(usb_audio_info_t));

	usb_audio->download_buffer = mem_malloc(MAX_DOWNLOAD_PACKET);
	if (usb_audio->download_buffer == NULL)
		goto exit;

	usb_audio->upload_buffer = mem_malloc(MAX_UPLOAD_PACKET);
	if (usb_audio->upload_buffer == NULL)
		goto exit;

	os_work_init(&usb_audio->call_back_work, _usb_audio_callback);
	usb_audio->cb = cb;
	usb_audio->play_state = 0;
	usb_audio->zero_frame_cnt = 0;

#ifdef CONFIG_DVFS
	dvfs_set_level(DVFS_LEVEL_PERFORMANCE, "uac_hal");
#endif

	/* 01. register composite device string descriptor */
	ret = usb_device_register_string_descriptor(MANUFACTURE_STR_DESC, CONFIG_APP_USB_DEVICE_AUDIO_MANUFACTURER, strlen(CONFIG_APP_USB_DEVICE_AUDIO_MANUFACTURER));
	if (ret) {
		goto exit;
	}

	ret = usb_device_register_string_descriptor(PRODUCT_STR_DESC, CONFIG_APP_USB_DEVICE_AUDIO_PRODUCT, strlen(CONFIG_APP_USB_DEVICE_AUDIO_PRODUCT));
	if (ret) {
		goto exit;
	}

	ret = usb_audio_fix_dev_sn();
	if (ret) {
		goto exit;
	}

	/* 02. USB hid device init(composite device) */
	ret = usb_hid_dev_init();
	if (ret) {
		LOG_ERR("usb hid init failed");
		goto exit;
	}

	/* 03. register composite device descriptor */
	usb_device_register_descriptors(usb_audio_dev_fs_desc, usb_audio_dev_hs_desc);

	/* register callbacks */
	usb_audio_device_register_start_cb(usb_audio_device_start_stop);	//useless
	usb_audio_device_register_inter_in_ep_cb(_usb_audio_device_in_ep_complete);
	usb_audio_device_register_inter_out_ep_cb(_usb_audio_device_out_ep_complete);
	usb_audio_device_sink_register_volume_sync_cb(usb_audio_device_vol_changed_notify);
	usb_audio_device_register_status_cb(usb_audio_device_status_cb);


	/* 04. USB audio device init(composite device) */
	ret = usb_audio_composite_dev_init();
	if (ret) {
		LOG_ERR("usb audio init failed");
		goto exit;
	}

	usb_device_composite_init(NULL);

	/* init system work item */
	os_delayed_work_init(&usb_audio_dat_detect_work, usb_audio_handle_dat_detect);
	return 0;
exit:
	if(usb_audio->upload_buffer)
		mem_free(usb_audio->upload_buffer);

	if(usb_audio->download_buffer)
		mem_free(usb_audio->download_buffer);

	if(usb_audio) {
		mem_free(usb_audio);
		usb_audio = NULL;
	}

	return ret;
}

int uac_hal_deinit(void)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	usb_device_composite_exit();

	os_work_cancel(&usb_audio->call_back_work);
    
	os_delayed_work_cancel(&usb_audio_dat_detect_work);

#ifdef CONFIG_DVFS
	dvfs_unset_level(DVFS_LEVEL_PERFORMANCE, "uac_hal");
#endif

	if (usb_audio) {
		if (usb_audio->upload_buffer)
			mem_free(usb_audio->upload_buffer);

		if(usb_audio->download_buffer)
			mem_free(usb_audio->download_buffer);

		mem_free(usb_audio);
		usb_audio = NULL;
	}
	return 0;
}

