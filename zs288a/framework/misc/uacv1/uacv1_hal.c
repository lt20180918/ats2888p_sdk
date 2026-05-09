#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include "usbd_core.h"
#include "usbd_audio.h"
#include <drivers/usb/usb_hotplug.h>

#include "uacv1_device_desc.h"
#include <uacv1_hal.h>

#define USB_REG_BASE  (0xC0050000)

#define USB_DETECT_SAMPLE_CNT   8  // max:96--(AUDIO_OUT_PACKET/3)

//USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[AUDIO_OUT_PACKET];
//USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[AUDIO_IN_PACKET];

static u32_t usb_audio_cur_cnt, usb_audio_pre_cnt;

struct usbd_interface intf0;
struct usbd_interface intf1;
struct usbd_interface intf2;

volatile bool tx_flag = 0;
volatile bool rx_flag = 0;
volatile bool ep_tx_busy_flag = false;

static u8_t ISOC_out_Buf[AUDIO_OUT_PACKET*4/3] __aligned(4);

struct audio_entity_info audio_entity_table[] = {
	{ .bEntityId = AUDIO_IN_FU_ID,
		.bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
		.ep = AUDIO_IN_EP },
	{ .bEntityId = AUDIO_OUT_FU_ID,
		.bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
		.ep = AUDIO_OUT_EP },
};

typedef struct {
	os_work call_back_work;
	struct k_work_delayable usb_audio_dat_detect_work;
	struct k_work_delayable volume_work;
	u16_t mute:1;
	u16_t volume_state:1;
	u16_t play_state:1;
	u16_t upload_state:1;
	u16_t zero_frame_cnt;
	int pre_volume_db;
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
} usb_audio_info_t;

static usb_audio_info_t *p_usb_audio = NULL;

#ifdef CONFIG_USB_ACTIONS_VENDOR_CTRL

usb_audio_info_t* get_usb_audio_context(void)
{
	return p_usb_audio;
}

static int _usb_actions_cmd_callback(uint8_t busid, uint8_t cmd, uint16_t param)
{
    (void)busid;
    usb_audio_info_t *usb_audio = get_usb_audio_context();

    if (cmd == SWITCH_USB_DEVICE_CLASS) {
        switch (param) {
            case SWITCH_TO_ADFU_MODE:
                SYS_LOG_INF("SWITCH_TO_ADFU_MODE\n");
		if (usb_audio) {
			usb_audio->cb_event = UAC_EVE_SWITCH_ADFU;
			os_work_submit(&usb_audio->call_back_work);
		}
                return 0;

            case SWITCH_TO_CDC_MODE:
                SYS_LOG_INF("SWITCH_TO_CDC_MODE\n");
                return 0;

            case SWITCH_TO_STUB_MODE:
                SYS_LOG_INF("SWITCH_TO_STUB_MODE\n");
                return -1;

            default:
                SYS_LOG_ERR("Invalid actions command parameters\r\n");
                return -1;
        }
    }

    return -1;
}
#endif

static void _usb_audio_callback(struct k_work *work)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (usb_audio && usb_audio->cb) {
		usb_audio->cb(usb_audio->cb_event, usb_audio->call_back_param, usb_audio->call_back_chan_num);
	}
}

static void _usb_audio_volume_callback(struct k_work *work)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (usb_audio && usb_audio->cb) {
		usb_audio->cb(UAC_EVE_HOST_VOL_CHANGE, usb_audio->call_back_param, usb_audio->call_back_chan_num);
	}
}

static void _usb_audio_stream_state_notify(uac_event_e stream_event)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	usb_audio->cb_event = stream_event;
	os_work_submit(&usb_audio->call_back_work);
}

static void usb_audio_handle_dat_detect(struct k_work *item)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (usb_audio_pre_cnt < usb_audio_cur_cnt) {
		usb_audio_pre_cnt = usb_audio_cur_cnt;
		os_delayed_work_submit(&usb_audio->usb_audio_dat_detect_work, 500);
	} else if (usb_audio_pre_cnt == usb_audio_cur_cnt) {
		if (usb_audio->play_state) {
			usb_audio->play_state = 0;
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_STOP);
			printk("data stop\n");
		}
	}
}

static void usbd_event_handler(uint8_t busid, uint8_t event)
{
	switch (event) {
	case USBD_EVENT_RESET:
		break;
	case USBD_EVENT_CONNECTED:
		break;
	case USBD_EVENT_DISCONNECTED:
		break;
	case USBD_EVENT_RESUME:
		break;
	case USBD_EVENT_SUSPEND:
		break;
	case USBD_EVENT_CONFIGURED:
		break;
	case USBD_EVENT_SET_REMOTE_WAKEUP:
		break;
	case USBD_EVENT_CLR_REMOTE_WAKEUP:
		break;

	default:
		break;
	}
}

static int _usb_audio_tx_dummy(uint8_t busid, uint8_t intf)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (!usb_audio && !usb_audio->upload_buffer) {
		SYS_LOG_ERR("");
		return -1;
	}

	memset(usb_audio->upload_buffer, 0, AUDIO_IN_PACKET);

	return usbd_ep_start_write(busid, AUDIO_IN_EP, usb_audio->upload_buffer, AUDIO_IN_PACKET);
}

void usbd_audio_open(uint8_t busid, uint8_t intf, uint8_t alt_setting)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (intf == AUDIO_OUT_INTERFACE_NUM) {
		rx_flag = 1;
		printk("open usb speaker\r\n");

		if (usb_audio->download_buffer) {
			usbd_ep_start_read(busid, AUDIO_OUT_EP, usb_audio->download_buffer, AUDIO_OUT_PACKET);
		} else {
			SYS_LOG_ERR("");
		}
	} else if (intf == AUDIO_IN_INTERFACE_NUM) {
		tx_flag = 1;
		ep_tx_busy_flag = false;
		printk("open usb microphone\r\n");
		if (usb_audio->upload_stream) {
			/**drop stream data before */
			stream_flush(usb_audio->upload_stream);
		}

		usb_audio->cb_event = UAC_EVE_STREAM_RESUME;
		usb_audio->call_back_param = 32;
		usb_audio->call_back_chan_num = 0;
		os_work_submit(&usb_audio->call_back_work);
		_usb_audio_tx_dummy(busid, intf);
		usb_audio->upload_state = 1;
	}
}

void usbd_audio_close(uint8_t busid, uint8_t intf)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (intf == AUDIO_OUT_INTERFACE_NUM) {
		rx_flag = 0;
		printk("close usb speaker\r\n");

		if (usb_audio->play_state) {
//			usb_audio->play_state = 0;
//			_usb_audio_stream_state_notify(UAC_EVE_STREAM_STOP);
		}
	 } else if(intf == AUDIO_IN_INTERFACE_NUM) {
		tx_flag = 0;
		ep_tx_busy_flag = false;
		printk("close usb microphone\r\n");

		usb_audio->cb_event = UAC_EVE_STREAM_PAUSE;
		usb_audio->call_back_param = 0;
		usb_audio->call_back_chan_num = 0;
		os_work_submit(&usb_audio->call_back_work);
		usb_audio->upload_state = 0;
	}
}

int uac_set_download_stream(io_stream_t stream)
{
	usb_audio_info_t *usb_audio = NULL;

	uint32_t irq_lock_key = irq_lock();
	usb_audio = get_usb_audio_context();
	if (usb_audio) {
		usb_audio->download_stream = stream;
		if (usb_audio->play_state == 0 && stream) {
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_STOP);
		}
	}
	irq_unlock(irq_lock_key);
	SYS_LOG_INF("stream %p %p\n", stream, usb_audio);
	return 0;
}

int uac_set_upload_stream(io_stream_t stream)
{
	usb_audio_info_t *usb_audio = NULL;

	uint32_t irq_lock_key = irq_lock();
	usb_audio = get_usb_audio_context();
	if (usb_audio) {
		usb_audio->upload_stream = stream;
		if (usb_audio->upload_state == 0 && stream) {
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_PAUSE);
		}
	}
	irq_unlock(irq_lock_key);
	SYS_LOG_INF("stream %p\n", stream);
	return 0;
}

static void pcm_24to32bit(int *dst_buf, u8_t *src_buf, uint32_t src_len)
{
	int src;
	for (int i = 0; i < src_len; i+=3) {
		src = (src_buf[i]<<8)|(src_buf[i+1]<<16)|(src_buf[i+2]<<24);
		*dst_buf++ = src;
	}
}

static uint32_t energy_statistics(const int *pcm_data, uint32_t samples_cnt)
{
	uint64_t sample_value = 0;
	int32_t temp_value, i;

	for (i = 0; i < samples_cnt; i++)
	{
		if (pcm_data[i] < 0)
			temp_value = 0 - pcm_data[i];
		else
			temp_value = pcm_data[i];
		sample_value += (uint32_t)temp_value;
	}
	//printk("energy:%d\n", (sample_value / samples_cnt));
	return (sample_value / samples_cnt);
}

static int _usb_audio_check_stream(int *pcm_data, u32_t samples)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	if (!usb_audio)
		return -1;

#if 0
	if (!usb_audio->play_state) {
		usb_audio->play_state = 1;
		_usb_audio_stream_state_notify(UAC_EVE_STREAM_START);
		os_delayed_work_submit(&usb_audio->usb_audio_dat_detect_work, 500);
		usb_audio_cur_cnt = 0;
		usb_audio_pre_cnt = 0;
	}

	usb_audio_cur_cnt++;
#else
	if (energy_statistics(pcm_data, samples) == 0) {
		usb_audio->zero_frame_cnt++;
		if (usb_audio->play_state && usb_audio->zero_frame_cnt > 1000) {
			usb_audio->play_state = 0;
			usb_audio->zero_frame_cnt = 0;
			usb_audio->play_state = 0;
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_STOP);
			printk("date zero\n");
		}
	}else{
		if (usb_audio->zero_frame_cnt != 0) {
			printk("date zero cnt:%d\n", usb_audio->zero_frame_cnt);
		}
		usb_audio->zero_frame_cnt = 0;
		if (!usb_audio->play_state) {
			usb_audio->play_state = 1;
			_usb_audio_stream_state_notify(UAC_EVE_STREAM_START);
			os_delayed_work_submit(&usb_audio->usb_audio_dat_detect_work, 500);
			usb_audio_cur_cnt = 0;
			usb_audio_pre_cnt = 0;
		}
	}
	usb_audio_cur_cnt++;
#endif
	return 0;
}

void usbd_audio_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	static int lost_cnt = 0;

	if (!usb_audio || !usb_audio->download_buffer) {
		SYS_LOG_ERR("");
	}

	usbd_ep_start_read(busid, AUDIO_OUT_EP, usb_audio->download_buffer, AUDIO_OUT_PACKET);

	pcm_24to32bit((int *)ISOC_out_Buf, (u8_t *)usb_audio->download_buffer, (USB_DETECT_SAMPLE_CNT * 3));
	_usb_audio_check_stream((int *)ISOC_out_Buf, USB_DETECT_SAMPLE_CNT);

	if (usb_audio->download_stream) {
		if (usb_audio->mute) {
			memset(usb_audio->download_buffer, 0, AUDIO_OUT_PACKET);
		}

		int ret = stream_write(usb_audio->download_stream, usb_audio->download_buffer, AUDIO_OUT_PACKET);
		if (ret == AUDIO_OUT_PACKET) {
			lost_cnt = 0;
		} else {
			if((lost_cnt % 500) == 0) {
				SYS_LOG_WRN("space %d not enough!", stream_get_space(usb_audio->download_stream));
			}
			lost_cnt++;
		}
	}
}

void usbd_audio_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	int stream_len = 0;
	static int data_not_enough_flag = 0;

	ep_tx_busy_flag = false;
	if (tx_flag) {

		if (usb_audio->upload_stream) {
			stream_len = stream_get_length(usb_audio->upload_stream);
			if (stream_len >= AUDIO_IN_PACKET) {
				memset(usb_audio->upload_buffer, 0, AUDIO_IN_PACKET);
				stream_read(usb_audio->upload_stream, usb_audio->upload_buffer, AUDIO_IN_PACKET);
				data_not_enough_flag = 0;
			}else{
				if (!data_not_enough_flag) {
					SYS_LOG_WRN("data %d not enough!", stream_len);
					data_not_enough_flag = 1;
				}
			}
		}else{
			memset(usb_audio->upload_buffer, 0, AUDIO_IN_PACKET);
		}

		usbd_ep_start_write(busid, AUDIO_IN_EP, usb_audio->upload_buffer, AUDIO_IN_PACKET);
	}
}

static const int usb_audio_sink_pa_table[16] = {
       -59000, -44000, -38000, -33900,
       -29000, -24000, -22000, -19400,
       -17000, -14700, -12300, -10000,
       -7400,  -5000,  -3000,  0,
};

//Host get initial volume value
int usbd_audio_get_volume(uint8_t busid, uint8_t ep, uint8_t ch)
{
	printk("usbd_audio_get_volume:%d\n", ch);
	int audio_cur_voice_level, audio_cur_voice_data;

	/* get current audio volume level of device. */
	//audio_cur_voice_level = audio_system_get_current_volume(AUDIO_STREAM_USOUND);
	audio_cur_voice_level=8;

	/* get volume(db) */
	//audio_cur_voice_data = (usb_audio_sink_pa_table[audio_cur_level]/1000) * 256 + 65536;
	audio_cur_voice_data = (usb_audio_sink_pa_table[audio_cur_voice_level]/1000);

	return audio_cur_voice_data;
}

void usbd_audio_set_volume(uint8_t busid, uint8_t ep, uint8_t ch, int volume)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	uac_event_e event;
	int volume_db = 0;

	(void)busid;
	(void)ep;
	(void)ch;
	printk("host set volune(db):%d pre(db)%d\n", volume, usb_audio->pre_volume_db);

	event = UAC_EVE_HOST_VOL_CHANGE;
	volume_db = volume;

	if (volume_db != usb_audio->pre_volume_db || !usb_audio->volume_state) {
		usb_audio->cb_event = event;
		usb_audio->pre_volume_db = volume_db;
		usb_audio->call_back_param = volume_db;
//		os_work_submit(&usb_audio->call_back_work);
		if (usb_audio->volume_state) {
			os_delayed_work_cancel(&usb_audio->volume_work);
			os_delayed_work_submit(&usb_audio->volume_work, 200);
		}else{
			os_delayed_work_submit(&usb_audio->volume_work, 0);
		}
		usb_audio->volume_state = 1;
	}
}

void usbd_audio_set_mute(uint8_t busid, uint8_t ep, uint8_t ch, bool mute)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();
	uac_event_e event = mute ? UAC_EVE_HOST_MUTE : UAC_EVE_HOST_UNMUTE;
	printk("usbd_audio_set_mute:%d\n", mute);

	usb_audio->mute = mute;
	_usb_audio_stream_state_notify(event);
}

void usbd_audio_set_sampling_freq(uint8_t busid, uint8_t ep, uint32_t sampling_freq)
{
	printk("host set samplerate:%d\n", sampling_freq);
}

void usbd_audio_pro_private_cmd(uint8_t cmd_type, int *cmd_len, uint8_t *cmd_data)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	if (UAC_PC_TOOL_SWITCH_CMD == cmd_type)
	{
		printk("pc tool switch cmd\n");
		for (uint8_t i=0; i<*cmd_len; i++)
			printk("%02x ", cmd_data[i]);
		printk("\n");

		const char switch_cmd[4] = {0xcb, 0x21, 0xcb, 0x22};

		if(4 == *cmd_len && !memcmp(cmd_data, switch_cmd, 4))
		{
			usb_audio->cb_event = UAC_EVE_SWITCH_CDC_ENUM;
			os_work_submit(&usb_audio->call_back_work);
		}
	}
}

static struct usbd_endpoint audio_in_ep = {
	.ep_cb = usbd_audio_in_callback,
	.ep_addr = AUDIO_IN_EP
};

static struct usbd_endpoint audio_out_ep = {
	.ep_cb = usbd_audio_out_callback,
	.ep_addr = AUDIO_OUT_EP
};

void usb_audio_dev_init(uint8_t busid, uintptr_t reg_base)
{
	//register composite device descriptor(uac+hid)
    usbd_desc_register(busid, audio_v1_descriptor);

	//uac
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf0, 0x0100, audio_entity_table, 2));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf1, 0x0100, audio_entity_table, 2));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf2, 0x0100, audio_entity_table, 2));
	usbd_audio_register_private_cmd_cb(usbd_audio_pro_private_cmd);
	usbd_add_endpoint(busid, &audio_in_ep);
    usbd_add_endpoint(busid, &audio_out_ep);

#ifdef CONFIG_USB_ACTIONS_VENDOR_CTRL
    usbd_actions_cmd_cb_register(busid, _usb_actions_cmd_callback);
#endif
	//hid
	usb_hid_dev_init(busid);

    usbd_initialize(busid, reg_base, usbd_event_handler);
	usbd_hotplug_init(busid);
}

int uac_hal_init(uac_event_cb_t cb)
{
	usb_audio_info_t *usb_audio = NULL;

	p_usb_audio = mem_malloc(sizeof(usb_audio_info_t));
	if (p_usb_audio == NULL) {
		goto exit;
	}

	usb_audio = p_usb_audio;
	memset(usb_audio, 0, sizeof(usb_audio_info_t));

	usb_audio->download_buffer = mem_malloc(AUDIO_OUT_PACKET);
	if (usb_audio->download_buffer == NULL)
		goto exit;

	usb_audio->upload_buffer = mem_malloc(AUDIO_IN_PACKET);
	if (usb_audio->upload_buffer == NULL)
		goto exit;

	os_work_init(&usb_audio->call_back_work, _usb_audio_callback);
	usb_audio->cb = cb;
	usb_audio->play_state = 0;
	usb_audio->zero_frame_cnt = 0;
	usb_audio->volume_state = 0;

	os_delayed_work_init(&usb_audio->usb_audio_dat_detect_work, usb_audio_handle_dat_detect);
	os_delayed_work_init(&usb_audio->volume_work, _usb_audio_volume_callback);
	LOG_DBG("usb_audio_dev_init");
	usb_audio_dev_init(0, USB_REG_BASE);
	return 0;

exit:
	if (usb_audio->upload_buffer)
		mem_free(usb_audio->upload_buffer);

	if (usb_audio->download_buffer)
		mem_free(usb_audio->download_buffer);

	if (usb_audio) {
		mem_free(usb_audio);
		usb_audio = NULL;
	}
	SYS_LOG_ERR("uac_hal_init failed!");
	return -1;
}

int uac_hal_deinit(void)
{
	usb_audio_info_t *usb_audio = get_usb_audio_context();

	usbd_deinitialize(0);
	usbd_hotplug_deinit(0);

	os_work_cancel(&usb_audio->call_back_work);

	os_delayed_work_cancel(&usb_audio->usb_audio_dat_detect_work);

	os_delayed_work_cancel(&usb_audio->volume_work);

	if (usb_audio) {
		if (usb_audio->upload_buffer)
			mem_free(usb_audio->upload_buffer);

		if (usb_audio->download_buffer)
			mem_free(usb_audio->download_buffer);

		mem_free(usb_audio);
		p_usb_audio = NULL;
	}

	return 0;
}

