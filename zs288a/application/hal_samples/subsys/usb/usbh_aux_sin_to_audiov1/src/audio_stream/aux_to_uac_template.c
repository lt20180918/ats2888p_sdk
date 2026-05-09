/*
 * Copyright (c) 2024, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_core.h"
#include "usbh_audio.h"
#include "audio_hal.h"
#include "uac_template.h"
#include <zephyr/shell/shell.h>

static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t ping_buf[AUDIO_USB_BUFFER_LEN] __aligned(4);
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t pong_buf[AUDIO_USB_BUFFER_LEN] __aligned(4);
static volatile uint8_t active_buf = 0;
static volatile bool buf_available[2] = {false, false};

static uint8_t switch_ctl = ADIUO_SWITCH_AUX_CMD;
usbh_audio_speaker_t speaker = {0};

static uint8_t aux_in_data[AUDIO_IN_BUFFER_LEN]  __aligned(4);

static uint8_t converted_buf[AUDIO_USB_BUFFER_LEN];
const uint8_t sin_24_data[288] = {
    0x00,0x00,0x00, 0x00,0x00,0x00,
    0x0A,0x86,0x00, 0x0A,0x86,0x00,
    0xC2,0x09,0x01, 0xC2,0x09,0x01,
    0xD0,0x88,0x01, 0xD0,0x88,0x01,
    0x48,0x14,0x02, 0x48,0x14,0x02,
    0xE2,0x70,0x02, 0xE2,0x70,0x02,
    0xD0,0xD5,0x02, 0xD0,0xD5,0x02,
    0x58,0x2E,0x03, 0x58,0x2E,0x03,
    0xE8,0x78,0x03, 0xE8,0x78,0x03,
    0x5A,0xB4,0x03, 0x5A,0xB4,0x03,
    0x7C,0xDF,0x03, 0x7C,0xDF,0x03,
    0xB0,0xF9,0x03, 0xB0,0xF9,0x03,
    0x68,0x02,0x04, 0x68,0x02,0x04,
    0xB0,0xF9,0x03, 0xB0,0xF9,0x03,
    0x7C,0xDF,0x03, 0x7C,0xDF,0x03,
    0x56,0xB4,0x03, 0x56,0xB4,0x03,
    0xE8,0x78,0x03, 0xE8,0x78,0x03,
    0x50,0x2E,0x03, 0x50,0x2E,0x03,
    0xD4,0xD5,0x02, 0xD4,0xD5,0x02,
    0xE2,0x70,0x02, 0xE2,0x70,0x02,
    0x48,0x14,0x02, 0x48,0x14,0x02,
    0xD4,0x88,0x01, 0xD4,0x88,0x01,
    0xBE,0x09,0x01, 0xBE,0x09,0x01,
    0x06,0x86,0x00, 0x06,0x86,0x00,
    0xF6,0x79,0xFF, 0xF6,0x79,0xFF,
    0xEA,0xEF,0xFE, 0xEA,0xEF,0xFE,
    0x2E,0x77,0xFE, 0x2E,0x77,0xFE,
    0x2C,0xF7,0xFD, 0x2C,0xF7,0xFD,
    0x20,0xEC,0xFC, 0x20,0xFC,0xFC,
    0x1E,0x8F,0xFC, 0x1E,0x8F,0xFC,
    0x2C,0x2A,0xFC, 0x2C,0x2A,0xFC,
    0xA8,0xD1,0xFB, 0xA8,0xD1,0xFB,
    0x18,0x87,0xFB, 0x18,0x87,0xFB,
    0xA6,0x4B,0xFB, 0xA6,0x4B,0xFB,
    0x84,0x20,0xFB, 0x84,0x20,0xFB,
    0x50,0x06,0xFB, 0x50,0x06,0xFB,
    0x50,0x06,0xFB, 0x50,0x06,0xFB,
    0x84,0x20,0xFB, 0x84,0x20,0xFB,
    0xA6,0x4B,0xFB, 0xA6,0x4B,0xFB,
    0x18,0x87,0xFB, 0x18,0x87,0xFB,
    0xA8,0xD1,0xFB, 0xA8,0xD1,0xFB,
    0x2C,0x2A,0xFC, 0x2C,0x2A,0xFC,
    0x1E,0x8F,0xFC, 0x1E,0x8F,0xFC,
    0xD8,0x00,0xFD, 0xD8,0x00,0xFD,
    0x2C,0xF7,0xFD, 0x2C,0xF7,0xFD,
    0xEA,0xEF,0xFE, 0xEA,0xEF,0xFE,
    0xF6,0x79,0xFF, 0xF6,0x79,0xFF,
    0x06,0x86,0x00, 0x06,0x86,0x00
};

const uint8_t sin_16_data[192] = {
    0x00,0x00, 0x00,0x00,
    0xB4,0x10, 0xB4,0x10,
    0x21,0x21, 0x21,0x21,
    0xFC,0x30, 0xFC,0x30,
    0x00,0x40, 0x00,0x40,
    0xE4,0x4D, 0xE4,0x4D,
    0x82,0x5A, 0x82,0x5A,
    0x3F,0x65, 0x3F,0x65,
    0xE4,0x6E, 0xE4,0x6E,
    0x45,0x76, 0x45,0x76,
    0xA4,0x7B, 0xA4,0x7B,
    0xE7,0x7E, 0xE7,0x7E,
    0xFF,0x7F, 0xFF,0x7F,
    0xE7,0x7E, 0xE7,0x7E,
    0xA4,0x7B, 0xA4,0x7B,
    0x45,0x76, 0x45,0x76,
    0xE4,0x6E, 0xE4,0x6E,
    0x3F,0x65, 0x3F,0x65,
    0x82,0x5A, 0x82,0x5A,
    0xE4,0x4D, 0xE4,0x4D,
    0x00,0x40, 0x00,0x40,
    0xFC,0x30, 0xFC,0x30,
    0x21,0x21, 0x21,0x21,
    0xB4,0x10, 0xB4,0x10,
    0x00,0x00, 0x00,0x00,
    0x4C,0xEE, 0x4C,0xEE,
    0xDF,0xDE, 0xDF,0xDE,
    0x04,0xCF, 0x04,0xCF,
    0x00,0x80, 0x00,0x80,
    0x1C,0xB2, 0x1C,0xB2,
    0x7E,0xA5, 0x7E,0xA5,
    0xC1,0x9A, 0xC1,0x9A,
    0x1C,0x91, 0x1C,0x91,
    0xBB,0x89, 0xBB,0x89,
    0x5C,0x84, 0x5C,0x84,
    0x19,0x81, 0x19,0x81,
    0x01,0x80, 0x01,0x80,
    0x19,0x81, 0x19,0x81,
    0x5C,0x84, 0x5C,0x84,
    0xBB,0x89, 0xBB,0x89,
    0x1C,0x91, 0x1C,0x91,
    0xC1,0x9A, 0xC1,0x9A,
    0x7E,0xA5, 0x7E,0xA5,
    0x1C,0xB2, 0x1C,0xB2,
    0x00,0x80, 0x00,0x80,
    0x04,0xCF, 0x04,0xCF,
    0xDF,0xDE, 0xDF,0xDE,
    0x4C,0xEE, 0x4C,0xEE
};

static void *aux_adc_in_handle = NULL;
usbh_audio_speaker_t *last_handle = NULL;

static int aux_adc_callback(void *cb_data, u32_t reason)
{
    uint32_t half_buf_len = 0;
    uint8_t *src_buf = NULL;
    uint32_t data_len = 0;
    uint32_t target_len = 0;

    if (speaker.bitresolution == 24) {
        half_buf_len = AUDIO_IN_BUFFER_LEN / 2;
    } else {
        half_buf_len = AUDIO_IN_BUFFER_LEN / 4;
    }

    data_len = half_buf_len;
    target_len = data_len;

    switch (reason) {
        case AIN_DMA_IRQ_HF:
            src_buf = aux_in_data;
            break;
        case AIN_DMA_IRQ_TC:
            src_buf = aux_in_data + half_buf_len;
            break;
        default:
            USB_LOG_ERR("Unknown ADC interrupt reason: %d\n", reason);
            return -1;
    }

    if (speaker.bitresolution == 16) {
        if (data_len % 2 != 0) {
            USB_LOG_ERR("16bit ADC buffer length invalid (not multiple of 2)! len: %d\n", data_len);
            return -1;
        }
    } else if (speaker.bitresolution == 24) {
        if (data_len % 4 != 0) {
            USB_LOG_ERR("24bit ADC buffer length invalid (not multiple of 4)! len: %d\n", data_len);
            return -1;
        }
        uint32_t num_samples = data_len / 4;
        target_len = num_samples * 3;
        if (target_len > sizeof(converted_buf)) {
            USB_LOG_ERR("Converted buffer too small! Need %d, have %d\n", target_len, sizeof(converted_buf));
            return -1;
        }

        for (uint32_t i = 0; i < num_samples; i++) {
            converted_buf[i*3 + 0] = src_buf[i*4 + 1];
            converted_buf[i*3 + 1] = src_buf[i*4 + 2];
            converted_buf[i*3 + 2] = src_buf[i*4 + 3];
        }
    }

    uint8_t *dest_buf = (active_buf == 0) ? ping_buf : pong_buf;

    if (switch_ctl == ADIUO_SWITCH_AUX_CMD) {
        if (speaker.bitresolution == 16) {
            memcpy(dest_buf, src_buf, target_len);
        } else if (speaker.bitresolution == 24) {
            memcpy(dest_buf, converted_buf, target_len);
        }
    }

    buf_available[active_buf] = true;
    active_buf = (active_buf == 0) ? 1 : 0;

    return 0;
}

static s32_t aux_adc_start(void)
{
    audio_in_init_param_t init_param;
    int ret = 0;
    memset(&init_param, 0x0, sizeof(audio_in_init_param_t));

    init_param.need_dma = 1;
    init_param.dma_reload = 1;
    init_param.data_mode = AUDIO_MODE_STEREO;
    init_param.sample_rate = AUDIO_IN_SAMPLE_RATE;
    init_param.channel_type = AUDIO_CHANNEL_ADC;
    init_param.audio_device = 0x06;
    init_param.data_width = speaker.bitresolution;
    init_param.output_to = FIFO_SEL_DMA;

    init_param.adc_gain = 0;
    init_param.input_gain = 0;

    if (speaker.bitresolution == 24) {
        init_param.reload_len = AUDIO_IN_BUFFER_LEN;
    } else {
        init_param.reload_len = AUDIO_IN_BUFFER_LEN / 2;
    }
    init_param.reload_addr = (u8_t *)aux_in_data;
    init_param.callback = aux_adc_callback;

    ret = hal_audio_in_init();
    if (ret != 0) {
        USB_LOG_ERR("Failed to find device\n");
        return -1;
    }

    aux_adc_in_handle = hal_ain_channel_open(&init_param);
    if (aux_adc_in_handle == NULL) {
        USB_LOG_ERR("Failed to open ADC channel\n");
        return -1;
    }

    if (hal_ain_channel_start(aux_adc_in_handle) != 0) {
        USB_LOG_ERR("Failed to start ADC\n");
        hal_ain_channel_close(aux_adc_in_handle);
        aux_adc_in_handle = NULL;
        return -2;
    }

    USB_LOG_INFO("ADC started (%dbit, %dkHz stereo), buffer: %d bytes\n",
                 speaker.bitresolution, AUDIO_IN_SAMPLE_RATE, AUDIO_IN_BUFFER_LEN);
    return 0;
}

static s32_t aux_adc_stop(void)
{
    if (aux_adc_in_handle != NULL) {
        hal_ain_channel_stop(aux_adc_in_handle);
        hal_ain_channel_close(aux_adc_in_handle);
        aux_adc_in_handle = NULL;
    }
    return 0;
}

void usbh_audio_speaker_close();
void usbh_audio_speaker_trigger(usbh_audio_speaker_t *handle)
{
    int ret;
    if (handle == NULL || handle->urb == NULL) {
        USB_LOG_ERR("Invalid speaker handle/URB\n");
        return;
    }

    if (handle->urb->errorcode == -USB_ERR_BUSY) {
        USB_LOG_WRN("USB URB error: -USB_ERR_BUSY (bus busy), skip current processing\n");
        return;
    }

    uint8_t used_buf = 0xff;
    if (buf_available[0]) {
        used_buf = 0;
    } else if (buf_available[1]) {
        used_buf = 1;
    }

    if (used_buf == 0xff) {
        usb_osal_sem_give(usb_sumbit_sem);
        return;
    }

    uint8_t *buf = (used_buf == 0) ? ping_buf : pong_buf;

    handle->urb->start_frame = (usbh_get_frame_number(handle->class->hport->bus) + 1) & 0x3ff;

    for (uint32_t i = 0; i < AUDIO_SPEAKER_ISO_PACKETS; i++) {
        handle->urb->iso_packet[i].transfer_buffer = buf;
        handle->urb->iso_packet[i].transfer_buffer_length = handle->packet_size;
    }

    buf_available[used_buf] = false;

    ret = usbh_submit_urb(speaker.urb);
    if (ret < 0) {
        USB_LOG_ERR("Submit initial URB failed: %d\n", ret);
        usbh_audio_speaker_close();
    }
}

static void usbh_audio_iso_out_complete_callback(void *arg, int nbytes)
{
    usbh_audio_speaker_t *handle = (usbh_audio_speaker_t *)arg;
    if (handle == NULL) {
        return;
    }

    if (nbytes >= 0) {
        usb_osal_sem_give(usb_sumbit_sem);
    } else {
        USB_LOG_ERR("Speaker URB abort: %d\n", nbytes);
        usb_osal_sem_give(usb_sumbit_sem);
    }

    last_handle = handle;
}

int usbh_audio_speaker_open(struct usbh_audio_config *config)
{
    if (config == NULL) {
        USB_LOG_ERR("Invalid speaker config\n");
        return -USB_ERR_INVAL;
    }

    struct usbh_audio *audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        USB_LOG_ERR("Audio class instance not found (/dev/audio0)\n");
        return -USB_ERR_NODEV;
    }

    speaker.urb = usb_osal_malloc(sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_SPEAKER_ISO_PACKETS);
    if (speaker.urb == NULL) {
        USB_LOG_ERR("Failed to allocate speaker URB memory\n");
        return -USB_ERR_NOMEM;
    }

    config->samp_freq = AUDIO_IN_SAMPLE_RATE * 1000;
    config->bitresolution = AUDIO_IN_BIT_WIDTH;
    config->channels = AUDIO_IN_CHANNELS;

    int ret = usbh_audio_open(audio_class, "speaker", config);
    if (ret < 0) {
        config->bitresolution = (AUDIO_IN_BIT_WIDTH == 24) ? 16 : 24;
        ret = usbh_audio_open(audio_class, "speaker", config);
        USB_LOG_INFO("The attempt to open this configuration failed. Try another one.\n");
        if(ret < 0) {
            USB_LOG_ERR("Failed to open speaker: %d\n", ret);
            usb_osal_free(speaker.urb);
            speaker.urb = NULL;
            return ret;
        }
    }

    USB_LOG_INFO("Speaker ISO MPS: %d bytes (max: %d)\n", audio_class->isoout_mps, AUDIO_SPEAKER_EP_MPS);
    if (audio_class->isoout_mps > AUDIO_SPEAKER_EP_MPS) {
        USB_LOG_ERR("Speaker MPS exceeds limit: %d > %d\n", audio_class->isoout_mps, AUDIO_SPEAKER_EP_MPS);
        usbh_audio_close(audio_class, "speaker");
        usb_osal_free(speaker.urb);
        speaker.urb = NULL;
        return -USB_ERR_RANGE;
    }

    speaker.packet_size = (config->samp_freq / 1000) * config->channels * (config->bitresolution / 8);
    USB_LOG_INFO("Speaker packet size: %d bytes/ms\n", speaker.packet_size);

    buf_available[0] = false;
    buf_available[1] = false;
    active_buf = 0;

    memset(speaker.urb, 0, sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_SPEAKER_ISO_PACKETS);
    speaker.urb->ep = audio_class->isoout;
    speaker.urb->hport = audio_class->hport;
    speaker.urb->num_of_iso_packets = AUDIO_SPEAKER_ISO_PACKETS;
    speaker.urb->arg = &speaker;
    speaker.urb->complete = usbh_audio_iso_out_complete_callback;
    speaker.urb->timeout = 0;
    speaker.urb->start_frame = (usbh_get_frame_number(audio_class->hport->bus) + 8) & 0x3ff;

    for (uint32_t i = 0; i < AUDIO_SPEAKER_ISO_PACKETS; i++) {
        speaker.urb->iso_packet[i].transfer_buffer = ping_buf;
        speaker.urb->iso_packet[i].transfer_buffer_length = audio_class->isoout_mps;
    }

    speaker.bitresolution = config->bitresolution;
    speaker.class = audio_class;
    speaker.is_opened = true;

    if (speaker.bitresolution == 24) {
        memcpy(ping_buf, sin_24_data, sizeof(sin_24_data));
        memcpy(pong_buf, sin_24_data, sizeof(sin_24_data));
    } else if (speaker.bitresolution == 16) {
        memcpy(ping_buf, sin_16_data, sizeof(sin_16_data));
        memcpy(pong_buf, sin_16_data, sizeof(sin_16_data));
    }

    USB_LOG_INFO("USB Speaker opened successfully (mode: %dbit)\n", speaker.bitresolution);
    return 0;
}

void usbh_audio_speaker_close()
{
    if (speaker.class != NULL) {
        usbh_audio_close(speaker.class, "speaker");
        speaker.class = NULL;
    }

    if (speaker.urb != NULL) {
        usbh_kill_urb(speaker.urb);
        usb_osal_free(speaker.urb);
        speaker.urb = NULL;
    }

    speaker.bitresolution = 0;
    speaker.is_opened = false;
    speaker.packet_size = 0;
    USB_LOG_INFO("USB Speaker closed\n");
}

int usbh_audio_init()
{
    struct usbh_audio_config config = {0};
    int ret;

    ret = usbh_audio_speaker_open(&config);
    if (ret < 0) {
        USB_LOG_ERR("Speaker init failed: %d\n", ret);
        aux_adc_stop();
        return ret;
    }

    ret = aux_adc_start();
    if (ret < 0) {
        USB_LOG_ERR("ADC init failed: %d\n", ret);
        return ret;
    }

    k_msleep(1);

    ret = usbh_submit_urb(speaker.urb);
    if (ret < 0) {
        USB_LOG_ERR("Failed to submit initial speaker URB: %d\n", ret);
        usbh_audio_speaker_close();
        return ret;
    }

    USB_LOG_INFO("Aux->USB UAC init completed (ADC+Speaker, %dbit)\n", speaker.bitresolution);
    return 0;
}

void usbh_audio_deinit()
{
    aux_adc_stop();
    usbh_audio_speaker_close();
    USB_LOG_INFO("Aux->USB UAC deinit completed\n");
}

void usbh_audio_run(struct usbh_audio *audio_class)
{
    (void)audio_class;
    if (usbh_audio_init() != 0) {
        USB_LOG_ERR("Failed to run Aux->USB UAC\n");
    }
}

void usbh_audio_stop(struct usbh_audio *audio_class)
{
    (void)audio_class;
    usbh_audio_deinit();
}

int usb_audio_switch_sin(void)
{
    switch_ctl = ADIUO_SWITCH_SIN_CMD;
    if (speaker.bitresolution == 24) {
        memcpy(ping_buf, sin_24_data, sizeof(sin_24_data));
        memcpy(pong_buf, sin_24_data, sizeof(sin_24_data));
    } else if (speaker.bitresolution == 16) {
        memcpy(ping_buf, sin_16_data, sizeof(sin_16_data));
        memcpy(pong_buf, sin_16_data, sizeof(sin_16_data));
    }
    USB_LOG_INFO("usb audio switch sin\n");
    return 0;
}

int usb_audio_switch_aux(void)
{
    switch_ctl = ADIUO_SWITCH_AUX_CMD;
    USB_LOG_INFO("usb audio switch aux\n");
    return 0;
}

static int shell_audio_media_key_trl(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "sin")) {
        usb_audio_switch_sin();
    } else if (!strcmp(argv[1], "aux")) {
        usb_audio_switch_aux();
    }

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(usb_audio_media,
                               SHELL_CMD(switch, NULL, "audio media key control",
                                         shell_audio_media_key_trl), );

SHELL_CMD_REGISTER(usb_audio, &usb_audio_media, "audio media switch ctrl", NULL);

