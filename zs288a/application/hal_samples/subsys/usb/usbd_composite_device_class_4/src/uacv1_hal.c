#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include "usbd_core.h"
#include "usbd_audio.h"

#include "uacv1_device_desc.h"
#include "uacv1_hal.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_uac, LOG_LEVEL);

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[AUDIO_OUT_PACKET];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[AUDIO_IN_PACKET];

struct usbd_interface intf0;
struct usbd_interface intf1;
struct usbd_interface intf2;

volatile bool tx_flag = 0;
volatile bool rx_flag = 0;
volatile bool ep_tx_busy_flag = false;

struct audio_entity_info audio_entity_table[] = {
    {.bEntityId = AUDIO_IN_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_IN_EP},
    {.bEntityId = AUDIO_OUT_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_OUT_EP},
};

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

// int uac_set_download_stream(io_stream_t stream)
//{
//	return 0;
// }
//
// int uac_set_upload_stream(io_stream_t stream)
//{
//	return 0;
// }

void usbd_audio_open(uint8_t busid, uint8_t intf, uint8_t alt_setting)
{
    if (intf == AUDIO_OUT_INTERFACE_NUM) {
        rx_flag = 1;
        /* setup first out ep read transfer */
        usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, AUDIO_OUT_PACKET);
        printk("open usb speaker 1\r\n");
    } else if (intf == AUDIO_IN_INTERFACE_NUM && alt_setting == 1) {
        tx_flag = 1;
        ep_tx_busy_flag = false;
        memset(write_buffer, 0x11, AUDIO_IN_PACKET);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, AUDIO_IN_PACKET);
        printk("open usb microphone 1\r\n");
    }
}

void usbd_audio_close(uint8_t busid, uint8_t intf)
{
    if (intf == AUDIO_OUT_INTERFACE_NUM) {
        rx_flag = 0;
        printk("close usb speaker 2\r\n");
    } else if (intf == AUDIO_IN_INTERFACE_NUM) {
        tx_flag = 0;
        ep_tx_busy_flag = false;
        printk("close usb microphone 2\r\n");
    }
}

void usbd_audio_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // printk("actual out len:%d\r\n", nbytes);
#if 0
	for(int i=0; i<10; i++)
		printk("%x ", read_buffer[i]);
	printk("\n");
#endif
    usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, AUDIO_OUT_PACKET);
}

void usbd_audio_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // printk("actual in len:%d, tx_flag:%d\r\n", nbytes, tx_flag);
    ep_tx_busy_flag = false;
    if (tx_flag) {
        memset(write_buffer, 0xff, AUDIO_IN_PACKET);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, AUDIO_IN_PACKET);
    }
}

static const int usb_audio_sink_pa_table[16] = {
    -59000, -44000, -38000, -33900, -29000, -24000, -22000, -19400,
    -17000, -14700, -12300, -10000, -7400,  -5000,  -3000,  0,
};

// Host get initial volume value
int usbd_audio_get_volume(uint8_t busid, uint8_t ep, uint8_t ch)
{
    printk("usbd_audio_get_volume:%d\n", ch);
    int audio_cur_voice_level, audio_cur_voice_data;

    /* get current audio volume level of device. */
    // audio_cur_voice_level = audio_system_get_current_volume(AUDIO_STREAM_USOUND);
    audio_cur_voice_level = 8;

    /* get volume(db) */
    // audio_cur_voice_data = (usb_audio_sink_pa_table[audio_cur_level]/1000) * 256 + 65536;
    audio_cur_voice_data = (usb_audio_sink_pa_table[audio_cur_voice_level] / 1000);

    return audio_cur_voice_data;
}

void usbd_audio_set_volume(uint8_t busid, uint8_t ep, uint8_t ch, int volume)
{
    (void)busid;
    (void)ep;
    (void)ch;
    printk("host set%d volune(db):%d\n", ch, volume);
}

bool usbd_audio_get_mute(uint8_t busid, uint8_t ep, uint8_t ch)
{
    return 0;
}

void usbd_audio_set_mute(uint8_t busid, uint8_t ep, uint8_t ch, bool mute)
{
    printk("usbd_audio_set_mute:%d\n", mute);
}

void usbd_audio_set_sampling_freq(uint8_t busid, uint8_t ep, uint32_t sampling_freq)
{
    printk("host set samplerate:%d\n", sampling_freq);
}

void usbd_audio_pro_private_cmd(uint8_t cmd_type, int *cmd_len, uint8_t *cmd_data)
{
    if (cmd_type == UAC_PC_TOOL_SWITCH_CMD) {
        printk("pc tool switch cmd\n");
        for (uint8_t i = 0; i < *cmd_len; i++) {
            printk("%02x ", cmd_data[i]);
        }
        printk("\n");
    }
}

static struct usbd_endpoint audio_in_ep = {.ep_cb = usbd_audio_in_callback, .ep_addr = AUDIO_IN_EP};

static struct usbd_endpoint audio_out_ep = {.ep_cb = usbd_audio_out_callback,
                                            .ep_addr = AUDIO_OUT_EP};

void usb_audio_dev_init(uint8_t busid, uintptr_t reg_base)
{
    // register composite device descriptor(uac+hid)
    usbd_desc_register(busid, audio_v1_descriptor);

    // uac
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf0, 0x0100, audio_entity_table, 2));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf1, 0x0100, audio_entity_table, 2));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf2, 0x0100, audio_entity_table, 2));
    usbd_audio_register_private_cmd_cb(usbd_audio_pro_private_cmd);
    usbd_add_endpoint(busid, &audio_in_ep);
    usbd_add_endpoint(busid, &audio_out_ep);

    // hid
    usb_hid_dev_init(busid);

    usbd_initialize(busid, reg_base, usbd_event_handler);
}

int uac_hal_init(uac_event_cb_t cb)
{
    usb_audio_dev_init(0, USB_REG_BASE);
    return 0;
}

int uac_hal_deinit(void)
{
    usbd_deinitialize(0);
    return 0;
}
