/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_audio_stream.h"

static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t
    audio_speaker_buffer[AUDIO_SPEAKER_MAX_PACKETS * AUDIO_SPEAKER_EP_MPS];
// static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t audio_temp_buffer[AUDIO_SPEAKER_EP_MPS];

static int speaker_fifo_create(usbh_audio_speaker_t *handle, uint32_t block_size, uint32_t count)
{
    handle->packet_size = block_size;
    ring_buf_init(&handle->rb, block_size * count, audio_speaker_buffer);
    return 0;
}

static uint8_t *speaker_fifo_get_block(usbh_audio_speaker_t *handle)
{
    uint8_t *data;
    if (ring_buf_size_get(&handle->rb) < handle->packet_size) {
        return NULL;
    }
    ring_buf_get_claim(&handle->rb, &data, handle->packet_size);
    // data = audio_temp_buffer;
    return data;
}

static void speaker_fifo_drop_block(usbh_audio_speaker_t *handle)
{
    ring_buf_get_finish(&handle->rb, handle->packet_size);
}

static uint32_t speaker_fifo_put(usbh_audio_speaker_t *handle, uint8_t *buf, uint32_t buf_size)
{
    return ring_buf_put(&handle->rb, buf, buf_size);
}

// static volatile uint32_t audio_speaker_freq = 0;
static void usbh_audio_speaker_trigger(usbh_audio_speaker_t *handle)
{
    uint8_t *buf;
    if (handle->urb->errorcode == -USB_ERR_BUSY) {
        return;
    }
    if (ring_buf_size_get(&handle->rb) < handle->packet_size) {
        return;
    }
    buf = speaker_fifo_get_block(handle);
    if (handle->urb->start_frame != ISO_FRAME_INVALID) {
        handle->urb->start_frame = (usbh_get_frame_number(handle->class->hport->bus) + 1) & 0x3ff;
    } else {
        handle->urb->start_frame = (handle->urb->start_frame + 1) & 0x3ff;
    }
    for (uint32_t i = 0; i < AUDIO_SPEAKER_ISO_PACKETS; i++) {
        handle->urb->iso_packet[i].transfer_buffer = buf;
        handle->urb->iso_packet[i].transfer_buffer_length = handle->packet_size;
    }
    usbh_submit_urb(handle->urb);
}

static usbh_audio_speaker_t speaker = {0};

static void usbh_audio_iso_out_complete_callback(void *arg, int nbytes)
{
    usbh_audio_speaker_t *handle = (usbh_audio_speaker_t *)arg;
    // int ret;
    if (nbytes >= 0) {
        speaker_fifo_drop_block(handle);
        usbh_audio_speaker_trigger(handle);
    } else {
        USB_LOG_ERR("uac abort2\r\n");
    }
}

int usbh_audio_speaker_open(struct usbh_audio_config *config)
{
    int ret;
    struct usbh_audio *audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        printk("audio mic not exists.\r\n");
        return -1;
    }

    speaker.urb = usb_osal_malloc(sizeof(struct usbh_urb) +
                                  sizeof(struct usbh_iso_frame_packet) * AUDIO_SPEAKER_ISO_PACKETS);
    if (speaker.urb == NULL) {
        USB_LOG_ERR("no memory to alloc uac urb\r\n");
        return -USB_ERR_NOMEM;
    }

    USB_LOG_DBG("open speaker freq:%d ch_num:%d bits:%d\r\n", config->samp_freq, config->channels,
                config->bitresolution);
    ret = usbh_audio_open(audio_class, "speaker", config);
    if (ret < 0) {
        USB_LOG_RAW("fail to open audio speaker, ret:%d\r\n", ret);
        return -USB_ERR_NODEV;
    }

    USB_LOG_INFO("uac mps :%d\r\n", audio_class->isoout_mps);
    if (audio_class->isoout_mps > AUDIO_SPEAKER_EP_MPS) {
        USB_LOG_ERR("uac error: mps size over\r\n");
        return -USB_ERR_RANGE;
    }

    speaker.packet_size =
        config->samp_freq * config->channels * (config->bitresolution >> 3) / 1000;

    speaker_fifo_create(&speaker, speaker.packet_size, AUDIO_SPEAKER_MAX_PACKETS);

    // preload a few dumy frame
    //  for (int i = 0; i < AUDIO_SPEAKER_ALLOW_LATENCY; i++ ) {
    //      uint32_t dumy = 0;
    //      for (int j = 0; j < speaker.packet_size; j=+4) {
    //          speaker_fifo_put(&speaker, (void *)&dumy, 4);
    //      }
    //  }

    memset(speaker.urb, 0,
           sizeof(struct usbh_urb) +
               sizeof(struct usbh_iso_frame_packet) * AUDIO_SPEAKER_ISO_PACKETS);
    speaker.urb->ep = audio_class->isoout;
    speaker.urb->hport = audio_class->hport;
    speaker.urb->num_of_iso_packets = AUDIO_SPEAKER_ISO_PACKETS;
    speaker.urb->arg = &speaker;
    speaker.urb->complete = usbh_audio_iso_out_complete_callback;
    speaker.urb->timeout = 0;
    speaker.urb->start_frame = ISO_FRAME_INVALID;

    return 0;
}

uint32_t usbh_audio_speaker_fifo_size()
{
    return ring_buf_size_get(&speaker.rb);
}
uint32_t usbh_audio_speaker_fifo_space()
{
    return ring_buf_space_get(&speaker.rb);
}

uint32_t usbh_audio_speaker_fifo_write(uint8_t *buf, uint32_t buf_size)
{
    uint32_t ret;
    usbh_audio_speaker_t *handle = &speaker;

    ret = speaker_fifo_put(handle, buf, buf_size);
    usbh_audio_speaker_trigger(handle);

    if (ret != buf_size) {
        USB_LOG_ERR("speaker fifo over write %dbytes\r\n", buf_size - ret);
    }

    return ret;
}

void usbh_audio_speaker_close()
{
    struct usbh_audio *audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        printk("audio mic not exists.\r\n");
        return;
    }
    k_msleep(20);

    if (audio_class) {
        usbh_audio_close(audio_class, "speaker");
    }

    usbh_kill_urb(speaker.urb);
    usb_osal_free(speaker.urb);
    speaker.urb = NULL;
    // return 0;
}