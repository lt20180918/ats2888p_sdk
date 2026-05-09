/*
 * Copyright (c) 2024, actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef UAC_TEMPLATE_H
#define UAC_TEMPLATE_H

#define AUDIO_IN_SAMPLE_RATE    48
#define AUDIO_IN_BIT_WIDTH      24
#define AUDIO_IN_CHANNELS       2
#define AUDIO_IN_BUFFER_LEN     384 * 2

#define AUDIO_SPEAKER_ALLOW_LATENCY (0)
#define AUDIO_SPEAKER_ISO_INTERVAL (1)
#define AUDIO_SPEAKER_ISO_PACKETS  (1)
#define AUDIO_SPEAKER_MAX_PACKETS  (8)
#define AUDIO_SPEAKER_EP_MPS       AUDIO_IN_BUFFER_LEN

#define AUDIO_USB_BUFFER_LEN    AUDIO_IN_SAMPLE_RATE * AUDIO_IN_BIT_WIDTH / 8 * AUDIO_IN_CHANNELS

#define ADIUO_SWITCH_AUX_CMD        0
#define ADIUO_SWITCH_SIN_CMD        1

typedef struct usbh_audio_speaker
{
    struct usbh_audio *class;
    struct usbh_urb *urb;
    uint32_t packet_size;
    uint8_t bitresolution;
    bool is_opened;
} usbh_audio_speaker_t;

extern usbh_audio_speaker_t speaker;
extern usb_osal_sem_t usb_sumbit_sem;

void usbh_audio_speaker_trigger(usbh_audio_speaker_t *handle);


#endif
