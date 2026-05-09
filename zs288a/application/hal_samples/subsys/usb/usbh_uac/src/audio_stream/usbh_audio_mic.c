/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_audio_stream.h"
#include "chry_mempool.h"

volatile usbh_audio_mic_t mic = {.is_opened = 0};
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t
    audio_mic_buffer1[AUDIO_MIC_ISO_PACKETS][AUDIO_MIC_EP_MPS];
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t
    audio_mic_buffer2[AUDIO_MIC_ISO_PACKETS][AUDIO_MIC_EP_MPS];
static uint8_t audio_mic_frame_pool_buf[AUDIO_MIC_EP_MPS * AUDIO_MIC_FRAME_PACKETS];
static struct usbh_audioframe audio_mic_frames[AUDIO_MIC_FRAME_PACKETS];

int usbh_uac_mic_frame_create(usbh_audio_mic_t *handle, struct usbh_audioframe *frame,
                              int32_t count)
{
    return chry_mempool_create(&handle->frame_pool, frame, sizeof(struct usbh_audioframe), count);
}

struct usbh_audioframe *usbh_uac_mic_frame_alloc(usbh_audio_mic_t *handle)
{
    return (struct usbh_audioframe *)chry_mempool_alloc(&handle->frame_pool);
}

int usbh_uac_mic_frame_free(usbh_audio_mic_t *handle, struct usbh_audioframe *frame)
{
    return chry_mempool_free(&handle->frame_pool, (uintptr_t *)frame);
}

int usbh_uac_mic_frame_send(usbh_audio_mic_t *handle, struct usbh_audioframe *frame)
{
    return chry_mempool_send(&handle->frame_pool, (uintptr_t *)frame);
}

int usbh_uac_mic_frame_recv(usbh_audio_mic_t *handle, struct usbh_audioframe **frame,
                            uint32_t timeout)
{
    return chry_mempool_recv(&handle->frame_pool, (uintptr_t **)frame, timeout);
}

static void usbh_audio_mic_frame_thread(void *argument)
{
    int ret;
    struct usbh_audioframe *frame;
    usbh_audio_mic_t *handle = (usbh_audio_mic_t *)argument;

    while (1) {
        ret = usbh_uac_mic_frame_recv(handle, &frame, 0xfffffff);
        if (ret < 0) {
            continue;
        }
        handle->callback(frame);
        usbh_uac_mic_frame_free(handle, frame);
    }
}

static int usbh_audio_mic_stream_init(usbh_audio_mic_t *handle, uint8_t prio, uint8_t pool_num)
{
    usb_osal_thread_t th;
    for (int i = 0; i < pool_num; i++) {
        audio_mic_frames[i].frame_buf = audio_mic_frame_pool_buf + i * AUDIO_MIC_EP_MPS;
        audio_mic_frames[i].frame_bufsize = AUDIO_MIC_EP_MPS;
    }
    if (usbh_uac_mic_frame_create(handle, audio_mic_frames, pool_num) < 0) {
        return -1;
    }
    th = usb_osal_thread_create("mic_frame", 3072, prio, usbh_audio_mic_frame_thread, handle);
    if (th == NULL) {
        return -2;
    }
    handle->th = th;
    return 0;
}

static int usbh_audio_mic_stream_stop(usbh_audio_mic_t *handle)
{
    if (handle->th) {
        usb_osal_thread_delete(handle->th);
    }
    chry_mempool_delete(&handle->frame_pool);
    return 0;
}

static void usbh_audio_iso_complete_callback1(void *arg, int nbytes)
{
    usbh_audio_mic_t *handle = (usbh_audio_mic_t *)arg;
    if (nbytes == 0) {
        handle->urb2->start_frame = (handle->urb1->start_frame + 1) & 0x3ff;
        usbh_submit_urb(handle->urb2);

        for (uint32_t i = 0; i < handle->urb1->num_of_iso_packets; i++) {
            if (handle->urb1->iso_packet[i].actual_length == 0) {
                continue;
            }
            struct usbh_audioframe *frame = usbh_uac_mic_frame_alloc(handle);
            if (frame) {
                memcpy(frame->frame_buf, handle->urb1->iso_packet[i].transfer_buffer,
                       handle->urb1->iso_packet[i].actual_length);
                frame->frame_size = handle->urb1->iso_packet[i].actual_length;
                usbh_uac_mic_frame_send(handle, frame);
            }
        }
        handle->complete_count++;
    } else {
        USB_LOG_ERR("uac abort1\r\n");
    }
}

static void usbh_audio_iso_complete_callback2(void *arg, int nbytes)
{
    usbh_audio_mic_t *handle = (usbh_audio_mic_t *)arg;
    if (nbytes == 0) {
        handle->urb1->start_frame = (handle->urb2->start_frame + 1) & 0x3ff;
        usbh_submit_urb(handle->urb1);
        for (uint32_t i = 0; i < handle->urb2->num_of_iso_packets; i++) {
            if (handle->urb2->iso_packet[i].actual_length == 0) {
                continue;
            }
            struct usbh_audioframe *frame = usbh_uac_mic_frame_alloc(handle);
            if (frame) {
                memcpy(frame->frame_buf, handle->urb2->iso_packet[i].transfer_buffer,
                       handle->urb2->iso_packet[i].actual_length);
                frame->frame_size = handle->urb2->iso_packet[i].actual_length;
                usbh_uac_mic_frame_send(handle, frame);
            }
        }
        handle->complete_count++;
    } else {
        USB_LOG_ERR("uac abort2\r\n");
    }
}

int usbh_audio_mic_open(struct usbh_audio_config *config, audio_mic_frame_callback callback)
{
    int ret;
    struct usbh_audio *audio_class;
    usbh_audio_mic_t *handle = (usbh_audio_mic_t *)&mic;

    if (handle->is_opened) {
        return -USB_ERR_BUSY;
    }

    handle->callback = callback;

    audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        return -USB_ERR_NODEV;
    }
    handle->class = audio_class;

    usbh_audio_mic_stream_init(handle, 4, AUDIO_MIC_FRAME_PACKETS);

    handle->urb1 = usb_osal_malloc(sizeof(struct usbh_urb) +
                                   sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
    if (handle->urb1 == NULL) {
        USB_LOG_ERR("no memory to alloc uac urb\r\n");
        ret = -USB_ERR_NOMEM;
        goto audio_mic_open_end;
    }
    handle->urb2 = usb_osal_malloc(sizeof(struct usbh_urb) +
                                   sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
    if (handle->urb2 == NULL) {
        USB_LOG_ERR("no memory to alloc uac urb\r\n");
        ret = -USB_ERR_NOMEM;
        goto audio_mic_open_end;
    }

    ret = usbh_audio_open(handle->class, "mic", config);
    if (ret < 0) {
        USB_LOG_RAW("fail to open audio mic, ret:%d\r\n", ret);
        goto audio_mic_open_end;
    }

    USB_LOG_INFO("uac mps :%d\r\n", handle->class->isoin_mps);
    if (handle->class->isoin_mps > AUDIO_MIC_EP_MPS) {
        USB_LOG_ERR("uac error: mps size over\r\n");
        goto audio_mic_open_end;
    }

    memset(handle->urb1, 0,
           sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
    handle->urb1->ep = handle->class->isoin;
    handle->urb1->hport = handle->class->hport;
    handle->urb1->num_of_iso_packets = AUDIO_MIC_ISO_PACKETS;
    handle->urb1->complete = usbh_audio_iso_complete_callback1;
    handle->urb1->timeout = 0;
    handle->urb1->arg = handle;
    handle->urb1->start_frame = (usbh_get_frame_number(handle->class->hport->bus) + 8) & 0x3ff;
    for (uint32_t i = 0; i < AUDIO_MIC_ISO_PACKETS; i++) {
        handle->urb1->iso_packet[i].transfer_buffer = audio_mic_buffer1[i];
        handle->urb1->iso_packet[i].transfer_buffer_length = handle->class->isoin_mps;
    }

    memset(handle->urb2, 0,
           sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
    handle->urb2->ep = handle->class->isoin;
    handle->urb2->hport = handle->class->hport;
    handle->urb2->num_of_iso_packets = AUDIO_MIC_ISO_PACKETS;
    handle->urb2->complete = usbh_audio_iso_complete_callback2;
    handle->urb2->timeout = 0;
    handle->urb2->arg = handle;
    handle->urb2->start_frame = handle->urb1->start_frame + 1;
    for (uint32_t i = 0; i < AUDIO_MIC_ISO_PACKETS; i++) {
        handle->urb2->iso_packet[i].transfer_buffer = audio_mic_buffer2[i];
        handle->urb2->iso_packet[i].transfer_buffer_length = handle->class->isoin_mps;
    }

    ret = usbh_submit_urb(handle->urb1);
    if (ret < 0) {
        USB_LOG_ERR("audio submit error:%d\r\n", ret);
    }

audio_mic_open_end:
    if (ret < 0) {
        usbh_audio_mic_close();
    } else {
        handle->is_opened = true;
    }
    return ret;
}

void usbh_audio_mic_close()
{
    struct usbh_audio *audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    usbh_audio_mic_t *handle = (usbh_audio_mic_t *)&mic;
    if (audio_class) {
        usbh_audio_close(audio_class, "mic");
    }

    if (handle->urb1) {
        usbh_kill_urb(mic.urb1);
    }
    if (handle->urb2) {
        usbh_kill_urb(mic.urb2);
    }

    if (handle->urb1) {
        usb_osal_free(mic.urb1);
    }
    if (handle->urb2) {
        usb_osal_free(mic.urb2);
    }
    usbh_audio_mic_stream_stop(handle);
    memset(handle, 0, sizeof(usbh_audio_mic_t));
}
