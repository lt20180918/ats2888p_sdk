/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef USBH_AUDIO_STREAM_H
#define USBH_AUDIO_STREAM_H

#include <zephyr/sys/ring_buffer.h>
#include "usbh_core.h"
#include "usbh_audio.h"
#include "chry_mempool.h"

struct usbh_audioframe {
    uint8_t *frame_buf;
    uint32_t frame_bufsize;
    uint32_t frame_size;
};

#define ISO_FRAME_INVALID ((uint32_t)-1)

#define AUDIO_MIC_ISO_INTERVAL  (1)
#define AUDIO_MIC_ISO_PACKETS   (AUDIO_MIC_ISO_INTERVAL)
#define AUDIO_MIC_EP_MPS        512
#define AUDIO_MIC_FRAME_PACKETS (8)

#define AUDIO_SPEAKER_ALLOW_LATENCY (0)
#define AUDIO_SPEAKER_ISO_INTERVAL  (1)
#define AUDIO_SPEAKER_ISO_PACKETS   (1)
#define AUDIO_SPEAKER_MAX_PACKETS   (8)
#define AUDIO_SPEAKER_EP_MPS        512

#define ATTR_FAST_RAM_SECTION

typedef struct usbh_audio_speaker {
    struct usbh_audio *class;
    struct usbh_urb *urb;
    uint32_t packet_size;
    struct ring_buf rb;
    bool is_opened;
} usbh_audio_speaker_t;

typedef void (*audio_mic_frame_callback)(struct usbh_audioframe *frame);

typedef struct usbh_audio_mic {
    struct usbh_audio *class;
    struct usbh_urb *urb1;
    struct usbh_urb *urb2;
    struct chry_mempool frame_pool;
    void *frame_pool_buf;
    usb_osal_thread_t th;
    uint32_t complete_count;
    audio_mic_frame_callback callback;
    bool is_opened;
} usbh_audio_mic_t;

int usbh_audio_mic_open(struct usbh_audio_config *config, audio_mic_frame_callback callback);
void usbh_audio_mic_close();

int usbh_audio_speaker_open(struct usbh_audio_config *config);
void usbh_audio_speaker_close();
uint32_t usbh_audio_speaker_fifo_write(uint8_t *buf, uint32_t buf_len);
uint32_t usbh_audio_speaker_fifo_size();
uint32_t usbh_audio_speaker_fifo_space();

#endif