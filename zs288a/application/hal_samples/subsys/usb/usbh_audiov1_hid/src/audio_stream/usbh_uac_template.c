/*
 * Copyright (c) 2024, sakumisu
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "usbh_core.h"
#include "usbh_audio.h"
#include "chry_mempool.h"

/***********************************************************************************/

struct usbh_audioframe {
    uint8_t *frame_buf;
    uint32_t frame_bufsize;
    uint32_t frame_size;
};

#define ISO_FRAME_INVALID      ((uint32_t)-1)

#define AUDIO_MIC_ISO_INTERVAL (1)
#define AUDIO_MIC_ISO_PACKETS  (AUDIO_MIC_ISO_INTERVAL)
#define AUDIO_MIC_EP_MPS       512
#define AUDIO_MIC_FRAME_PACKETS  (8)

#define AUDIO_SPEAKER_ALLOW_LATENCY (0)
#define AUDIO_SPEAKER_ISO_INTERVAL (1)
#define AUDIO_SPEAKER_ISO_PACKETS  (1)
#define AUDIO_SPEAKER_MAX_PACKETS  (8)
#define AUDIO_SPEAKER_EP_MPS       512

#define ATTR_FAST_RAM_SECTION

typedef struct usbh_audio_speaker
{
    struct usbh_audio *class;
    struct usbh_urb *urb;
    uint32_t packet_size;
    chry_ringbuffer_t rb;;
    bool is_opened;
} usbh_audio_speaker_t;


typedef void (*audio_mic_frame_callback)(struct usbh_audioframe *frame);

typedef struct usbh_audio_mic
{
    struct usbh_audio *class;
    struct usbh_urb *urb1;
    struct usbh_urb *urb2;
    struct chry_mempool frame_pool;
    void *frame_pool_buf;
    usb_osal_thread_t th;
    //uint32_t complete_count;
    audio_mic_frame_callback callback;
    bool is_opened;
} usbh_audio_mic_t;

volatile usbh_audio_mic_t mic = {.is_opened = 0};
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t audio_mic_buffer1[AUDIO_MIC_ISO_PACKETS][AUDIO_MIC_EP_MPS];
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t audio_mic_buffer2[AUDIO_MIC_ISO_PACKETS][AUDIO_MIC_EP_MPS];
static uint8_t audio_mic_frame_pool_buf[AUDIO_MIC_EP_MPS * AUDIO_MIC_FRAME_PACKETS];
static struct usbh_audioframe audio_mic_frames[AUDIO_MIC_FRAME_PACKETS];
static USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t audio_speaker_buffer[AUDIO_SPEAKER_MAX_PACKETS * AUDIO_SPEAKER_EP_MPS];

/***********************************************************************************/

int usbh_uac_mic_frame_create(usbh_audio_mic_t *handle, struct usbh_audioframe *frame, int32_t count)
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

int usbh_uac_mic_frame_recv(usbh_audio_mic_t *handle, struct usbh_audioframe **frame, uint32_t timeout)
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
    for (int i = 0; i < pool_num; i++)
    {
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
    if (nbytes >= 0) {
        handle->urb2->start_frame = (handle->urb1->start_frame + 1) & 0x3ff;
        usbh_submit_urb(handle->urb2);

        for (uint32_t i = 0; i < handle->urb1->num_of_iso_packets; i++) {
            if (handle->urb1->iso_packet[i].actual_length == 0)
                continue;
            struct usbh_audioframe *frame = usbh_uac_mic_frame_alloc(handle);
            if (frame) {
                memcpy(frame->frame_buf, handle->urb1->iso_packet[i].transfer_buffer, handle->urb1->iso_packet[i].actual_length);
                frame->frame_size = handle->urb1->iso_packet[i].actual_length;
                usbh_uac_mic_frame_send(handle, frame);
            }
        }

        //handle->complete_count++;
    } else {
        USB_LOG_ERR("uac abort1\r\n");
    }
}

static void usbh_audio_iso_complete_callback2(void *arg, int nbytes)
{
    usbh_audio_mic_t *handle = (usbh_audio_mic_t *)arg;
    if (nbytes >= 0) {
        handle->urb1->start_frame = (handle->urb2->start_frame + 1) & 0x3ff;
        usbh_submit_urb(handle->urb1);

        for (uint32_t i = 0; i < handle->urb2->num_of_iso_packets; i++) {
            if (handle->urb2->iso_packet[i].actual_length == 0)
                continue;
            struct usbh_audioframe *frame = usbh_uac_mic_frame_alloc(handle);
            if (frame) {
                memcpy(frame->frame_buf, handle->urb2->iso_packet[i].transfer_buffer, handle->urb2->iso_packet[i].actual_length);
                frame->frame_size = handle->urb2->iso_packet[i].actual_length;
                usbh_uac_mic_frame_send(handle, frame);
            }
        }

        //handle->complete_count++;
    } else {
        USB_LOG_ERR("uac abort2\r\n");
    }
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

    handle->urb1 = usb_osal_malloc(sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
    if (handle->urb1 == NULL) {
        USB_LOG_ERR("no memory to alloc uac urb\r\n");
        ret = -USB_ERR_NOMEM;
        goto audio_mic_open_end;
    }
    handle->urb2 = usb_osal_malloc(sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
    if (handle->urb2 == NULL) {
        USB_LOG_ERR("no memory to alloc uac urb\r\n");
        ret = -USB_ERR_NOMEM;
        goto audio_mic_open_end;
    }

    // 设置音频配置为 48K 24bit 双声道
    config->samp_freq = 48000;
    config->bitresolution = 24;
    config->channels = 2;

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

    memset(handle->urb1, 0, sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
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

    memset(handle->urb2, 0, sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_MIC_ISO_PACKETS);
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
    }
    else {
        handle->is_opened = true;
    }
    return ret;
}

/***********************************************************************************/

static int speaker_fifo_create(usbh_audio_speaker_t *handle, uint32_t block_size, uint32_t count)
{
    uint32_t fifo_size = block_size * count;

    uint32_t power_of_two = 1;
    while (power_of_two < fifo_size) {
        power_of_two <<= 1;
    }
    handle->packet_size = block_size;
    return chry_ringbuffer_init(&handle->rb, audio_speaker_buffer, power_of_two);
}

static uint8_t *speaker_fifo_get_block(usbh_audio_speaker_t *handle)
{
    uint32_t available_size = chry_ringbuffer_get_used(&handle->rb);
    if (available_size < handle->packet_size) {
        return NULL;
    }

    uint32_t linear_size;
    uint8_t *data = (uint8_t *)chry_ringbuffer_linear_read_setup(&handle->rb, &linear_size);

    if (linear_size >= handle->packet_size) {
        return data;
    }

    uint32_t remaining_size = handle->packet_size - linear_size;

    uint32_t wrap_around_size = chry_ringbuffer_get_used(&handle->rb) - linear_size;
    if (wrap_around_size >= remaining_size) {
        chry_ringbuffer_drop(&handle->rb, linear_size);

        data = (uint8_t *)chry_ringbuffer_linear_read_setup(&handle->rb, &linear_size);
        if (linear_size >= remaining_size) {
            return data;
        }
    }

    return NULL;
}

static void speaker_fifo_drop_block(usbh_audio_speaker_t *handle)
{
    chry_ringbuffer_drop(&handle->rb, handle->packet_size);
}

static uint32_t speaker_fifo_put(usbh_audio_speaker_t *handle, uint8_t *buf, uint32_t buf_size)
{
	chry_ringbuffer_write(&handle->rb, buf, buf_size);

    return buf_size;
}

// static volatile uint32_t audio_speaker_freq = 0;
static void usbh_audio_speaker_trigger(usbh_audio_speaker_t *handle)
{
    uint8_t *buf;
    if (handle->urb->errorcode == -USB_ERR_BUSY) {
        return;
    }
    if (chry_ringbuffer_get_used(&handle->rb) < handle->packet_size) {
        return;
    }
    buf = speaker_fifo_get_block(handle);
    if (handle->urb->start_frame != ISO_FRAME_INVALID) {
        handle->urb->start_frame = (usbh_get_frame_number(handle->class->hport->bus) + 1) & 0x3ff;
    }
    else {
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
        USB_LOG_ERR("Audio class instance not found.\r\n");
        return -USB_ERR_NODEV;
    }

    speaker.class = audio_class;
    speaker.urb = usb_osal_malloc(sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_SPEAKER_ISO_PACKETS);
    if (speaker.urb == NULL) {
        USB_LOG_ERR("Failed to allocate memory for speaker URB.\r\n");
        return -USB_ERR_NOMEM;
    }

    config->samp_freq = 48000;
    config->bitresolution = 24;
    config->channels = 2;

    ret = usbh_audio_open(audio_class, "speaker", config);
    if (ret < 0) {
        USB_LOG_ERR("Failed to open audio speaker, ret: %d\r\n", ret);
        usb_osal_free(speaker.urb);
        return ret;
    }

    USB_LOG_INFO("Audio speaker mps: %d\r\n", audio_class->isoout_mps);
    if (audio_class->isoout_mps > AUDIO_SPEAKER_EP_MPS) {
        USB_LOG_ERR("Speaker MPS size exceeds limit.\r\n");
        usbh_audio_close(audio_class, "speaker");
        usb_osal_free(speaker.urb);
        return -USB_ERR_RANGE;
    }

    speaker.packet_size = config->samp_freq * config->channels * (config->bitresolution >> 3) / 1000;

    speaker_fifo_create(&speaker, speaker.packet_size, AUDIO_SPEAKER_MAX_PACKETS);

    memset(speaker.urb, 0, sizeof(struct usbh_urb) + sizeof(struct usbh_iso_frame_packet) * AUDIO_SPEAKER_ISO_PACKETS);
    speaker.urb->ep = audio_class->isoout;
    speaker.urb->hport = audio_class->hport;
    speaker.urb->num_of_iso_packets = AUDIO_SPEAKER_ISO_PACKETS;
    speaker.urb->arg = &speaker;
    speaker.urb->complete = usbh_audio_iso_out_complete_callback;
    speaker.urb->timeout = 0;
    speaker.urb->start_frame = ISO_FRAME_INVALID;

    speaker.is_opened = true;
    return 0;
}

uint32_t usbh_audio_speaker_fifo_size()
{
    return chry_ringbuffer_get_used(&speaker.rb);
}

uint32_t usbh_audio_speaker_fifo_space()
{
    return chry_ringbuffer_get_free(&speaker.rb);
}

void usbh_audio_speaker_close()
{
    struct usbh_audio *audio_class = speaker.class;
    if (audio_class == NULL) {
        return;
    }

    if (speaker.urb) {
        usbh_kill_urb(speaker.urb);
        usb_osal_free(speaker.urb);
        speaker.urb = NULL;
    }

    usbh_audio_close(audio_class, "speaker");
    speaker.is_opened = false;
}

// 新的麦克风数据回调函数，将数据写入扬声器 FIFO
static void mic_data_callback(struct usbh_audioframe *frame)
{
    usbh_audio_speaker_t *speaker_handle = &speaker;
    speaker_fifo_put(speaker_handle, frame->frame_buf, frame->frame_size);
    usbh_audio_speaker_trigger(speaker_handle);
}

int usbh_audio_init()
{
    struct usbh_audio_config config = {0};
    int ret;

    ret = usbh_audio_speaker_open(&config);
    if (ret < 0) {
        USB_LOG_ERR("Failed to open audio speaker, ret: %d\r\n", ret);
        return ret;
    }

    ret = usbh_audio_mic_open(&config, mic_data_callback);
    if (ret < 0) {
        USB_LOG_ERR("Failed to open audio mic, ret: %d\r\n", ret);
        return ret;
    }

    return 0;
}

void usbh_audio_deinit()
{
    usbh_audio_mic_close();
    usbh_audio_speaker_close();
}

void usbh_audio_run(struct usbh_audio *audio_class)
{
    (void)audio_class;
	usbh_audio_init();
}

void usbh_audio_stop(struct usbh_audio *audio_class)
{
    (void)audio_class;
	usbh_audio_deinit();
}

