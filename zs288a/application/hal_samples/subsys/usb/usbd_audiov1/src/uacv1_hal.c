#include <zephyr/kernel.h>
#include <zephyr/device.h>

#include "usbd_core.h"
#include "usbd_audio.h"

#include "uacv1_device_desc.h"
#include "uacv1_hal.h"

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(usb_composite_uac, LOG_LEVEL);

#define USB0_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t read_buffer[AUDIO_OUT_PACKET];
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t write_buffer[AUDIO_IN_PACKET];
#endif

#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
static uint8_t cur_speaker_alt_setting = 0;
#endif

#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
static uint8_t cur_mic_alt_setting = 0;
#endif

static uint16_t audio_out_packet_config = AUDIO_OUT_PACKET;
static uint16_t audio_in_packet_config = AUDIO_IN_PACKET;

struct usbd_interface intf0;
struct usbd_interface intf1;
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
struct usbd_interface intf2;
#endif

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
volatile bool ep_tx_busy_flag = false;
volatile bool tx_flag = 0;
#endif
volatile bool rx_flag = 0;

struct audio_entity_info audio_entity_table[] = {
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    {.bEntityId = AUDIO_IN_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_IN_EP},
#endif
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
#ifdef CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
        if (alt_setting == 1) {
            audio_out_packet_config = AUDIO_OUT_PACKET;
        } else if (alt_setting == 2) {
            audio_out_packet_config = AUDIO_OUT_PACKET_ALTER;
        } else {
            printk("err alt: %d\n", alt_setting);
            return;
        }
        rx_flag = 1;
        cur_speaker_alt_setting = alt_setting;
        usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, audio_out_packet_config);
        printk("open usb speaker alt: %d\n", alt_setting);
#else
        if (alt_setting == 1) {
            rx_flag = 1;
            audio_out_packet_config = AUDIO_OUT_PACKET;
            /* setup first out ep read transfer */
            usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, audio_out_packet_config);
            printk("open usb speaker 1\r\n");
        }
#endif
    }


#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    else if (intf == AUDIO_IN_INTERFACE_NUM) {
#ifdef CONFIG_USBDEV_UAC_MIC_ALTERNATE
        if (alt_setting == 1) {
            audio_in_packet_config = AUDIO_OUT_PACKET;
        } else if (alt_setting == 2) {
            audio_in_packet_config = AUDIO_OUT_PACKET_ALTER;
        }
        tx_flag = 1;
        ep_tx_busy_flag = false;
        cur_mic_alt_setting = alt_setting;
        memset(write_buffer, 0x11, audio_in_packet_config);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, audio_in_packet_config);
        printk("open usb microphone alt: %d\n", alt_setting);
#else
        if (alt_setting == 1) {
            tx_flag = 1;
            ep_tx_busy_flag = false;
            audio_in_packet_config = AUDIO_IN_PACKET;
            memset(write_buffer, 0x11, audio_in_packet_config);
            usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, audio_in_packet_config);
            printk("open usb microphone 1\r\n");
        }
#endif
    }
#endif
}

void usbd_audio_close(uint8_t busid, uint8_t intf)
{
    if (intf == AUDIO_OUT_INTERFACE_NUM) {
        rx_flag = 0;
        printk("close usb speaker 2\r\n");
    }
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    else if (intf == AUDIO_IN_INTERFACE_NUM) {
        tx_flag = 0;
        ep_tx_busy_flag = false;
        printk("close usb microphone 2\r\n");
    }
#endif
}

void usbd_audio_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // printk("actual out len:%d\r\n", nbytes);
#if 0
	for(int i=0; i<10; i++)
		printk("%x ", read_buffer[i]);
	printk("\n");
#endif
    usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer, audio_out_packet_config);

}

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
void usbd_audio_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // printk("actual in len:%d, tx_flag:%d\r\n", nbytes, tx_flag);
    ep_tx_busy_flag = false;
    if (tx_flag) {
        memset(write_buffer, 0xff, audio_in_packet_config);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer, audio_in_packet_config);
    }
}
#endif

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
    audio_cur_voice_data = (usb_audio_sink_pa_table[audio_cur_voice_level] / 100);

    return audio_cur_voice_data;
}

void usbd_audio_set_volume(uint8_t busid, uint8_t ep, uint8_t ch, int volume)
{
    (void)busid;
    (void)ep;
    (void)ch;
    printk("host set%d volume(0.1db):%d\n", ch, volume);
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
    if (ep == AUDIO_OUT_EP) {
#ifdef  CONFIG_USBDEV_UAC_SPEAKER_DOUBLE_SAMPLING_FREQ
        if (sampling_freq == AUDIO_SPEAKER_FREQ) {
#ifdef  CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
            audio_out_packet_config = (cur_speaker_alt_setting == 1) ? AUDIO_OUT_PACKET : AUDIO_OUT_PACKET_ALTER;
#else
            audio_out_packet_config = AUDIO_OUT_PACKET;
#endif
        } else if (sampling_freq == AUDIO_SPEAKER_OTHER_FREQ) {
#ifdef  CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
            audio_out_packet_config = (cur_speaker_alt_setting == 1) ? AUDIO_OUT_OTHER_PACKET : AUDIO_OUT_OTHER_PACKET_ALTER;
#else
            audio_out_packet_config = AUDIO_OUT_OTHER_PACKET;
#endif
        }
#endif
        printk("audio_out_packet_config = %d\n", audio_out_packet_config);
        printk("host set speaker samplerate:%d\n", sampling_freq);
    } else if (ep == AUDIO_IN_EP) {
#ifdef  CONFIG_USBDEV_UAC_MIC_DOUBLE_SAMPLING_FREQ
        if (sampling_freq == AUDIO_MIC_FREQ) {
#ifdef  CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
            audio_in_packet_config = (cur_mic_alt_setting == 1) ? AUDIO_IN_PACKET : AUDIO_IN_PACKET_ALTER;
#else
            audio_in_packet_config = AUDIO_IN_PACKET;
#endif
        } else if (sampling_freq == AUDIO_MIC_OTHER_FREQ) {
#ifdef  CONFIG_USBDEV_UAC_SPEAKER_ALTERNATE
            audio_in_packet_config = (cur_mic_alt_setting == 1) ? AUDIO_IN_OTHER_PACKET : AUDIO_IN_OTHER_PACKET_ALTER;
#else
            audio_in_packet_config = AUDIO_IN_OTHER_PACKET;
#endif
        }
#endif
        printk("audio_in_packet_config = %d\n", audio_in_packet_config);
        printk("host set microphone samplerate:%d\n", sampling_freq);
    }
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

#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
static struct usbd_endpoint audio_in_ep = {.ep_cb = usbd_audio_in_callback, .ep_addr = AUDIO_IN_EP};
#endif

static struct usbd_endpoint audio_out_ep = {.ep_cb = usbd_audio_out_callback,
                                            .ep_addr = AUDIO_OUT_EP};

void usb_audio_dev_init(uint8_t busid, uintptr_t reg_base)
{
    // register composite device descriptor(uac+hid)
    usbd_desc_register(busid, audio_v1_descriptor);

    // uac
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf0, 0x0100, audio_entity_table, 2));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf1, 0x0100, audio_entity_table, 2));
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf2, 0x0100, audio_entity_table, 2));
#endif
    usbd_audio_register_private_cmd_cb(usbd_audio_pro_private_cmd);
#ifndef CONFIG_USBDEV_UACV1_6CH_SPEAKER
    usbd_add_endpoint(busid, &audio_in_ep);
#endif
    usbd_add_endpoint(busid, &audio_out_ep);

    // hid
    usb_hid_dev_init(busid);

    usbd_initialize(busid, reg_base, usbd_event_handler);
}

int uac_hal_init(uac_event_cb_t cb)
{
    usb_audio_dev_init(0, USB0_REG_BASE);
    return 0;
}

int uac_hal_deinit(void)
{
    usbd_deinitialize(0);
    return 0;
}
