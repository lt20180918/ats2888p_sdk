/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/fs/fs.h>
#include <zephyr/sys/ring_buffer.h>
#include <drivers/input/input_dev.h>
#include <ff.h>
#include <c_wav.h>
#include "usbh_core.h"
#include "usbh_audio_stream.h"
// #include "hid_input.h"

#define HIDINPUT_NODE DT_NODELABEL(usbhid_input)
#define USB0_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

static FATFS fat_fs;
/* mounting info */
static struct fs_mount_t mp = {.type = FS_FATFS, .fs_data = &fat_fs, .mnt_point = "/SD:"};
// static const char *disk_mount_pt = "/SD:";
char record_file[30];
char play_file[30];

// void consumer_control_handle(hid_input_report_t *report)
//{
//     if(report->value) {
//         printk("Page:0x%x Usage:0x%x Pressed.\r\n", report->usage_page, report->usage);
//     }
//     else {
//         printk("Page:0x%x Usage:0x%x Relased.\r\n", report->usage_page, report->usage);
//     }
//     printk("Consumer Control audio not implemented.\r\n");
// }
void hid_keypad_handle(struct device *dev, struct input_value *val)
{
    if (val->keypad.value) {
        printk("Page:0x%x Usage:0x%x Pressed.\r\n", val->keypad.type, val->keypad.code);
    } else {
        printk("Page:0x%x Usage:0x%x Relased.\r\n", val->keypad.type, val->keypad.code);
    }
    //    printk("Consumer Control audio not implemented.\r\n");
}

int main(void)
{
    int ret;

    const struct device *dev = DEVICE_DT_GET(HIDINPUT_NODE);
    input_dev_register_notify(dev, hid_keypad_handle);
    input_dev_enable(dev);

    usbh_initialize(0, USB0_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);

    do {
        ret = fs_mount(&mp);
        if (ret != 0) {
            printk("Mount SD:/ failed.\r\n");
            k_msleep(1000);
        }
    } while (ret != 0);

    return 0;
}

#define SAMPLES (48000 * 5)
RING_BUF_DECLARE(mic_rb, 4096);

void usbh_audio_mic_frame_callback(struct usbh_audioframe *frame)
{
    // printk("arev %d\r\n", frame->frame_size);
    ring_buf_put(&mic_rb, frame->frame_buf, frame->frame_size);
}

uint8_t readbuf[1024];
static void usbh_audio_mic_record_thread(void *argument)
{
    int ret;
    struct fs_file_t fs;
    uint32_t actual_read_len;
    uint32_t samples = 0;
    wav_sample_t sample;

    struct usbh_audio_config config = {.samp_freq = 48000, .channels = 2, .bitresolution = 24};

    fs_file_t_init(&fs);
    ret = fs_open(&fs, record_file, FS_O_WRITE | FS_O_CREATE);
    if (ret != 0) {
        printk("can not open wav file err: %d\r\n", ret);
        goto arecord_task_exit;
    }

    write_wav_header(&fs, config.channels, config.samp_freq, config.bitresolution / 8, SAMPLES);

    usbh_audio_mic_open(&config, usbh_audio_mic_frame_callback);

    do {
        actual_read_len = ring_buf_get(&mic_rb, readbuf, 1024);
        sample.sampleData = readbuf;
        sample.DataSize = actual_read_len;
        samples += actual_read_len / config.channels / (config.bitresolution >> 3);
        write_wav_sample(&fs, &sample);
        if ((samples % 4800) == 0) {
            printk("rev %d samples\r\n", samples);
        }
        // k_msleep(1);
    } while (samples < SAMPLES);

    printk("record 5s mic data finish.\r\n");

    usbh_audio_mic_close();
    fs_close(&fs);

arecord_task_exit:
    usb_osal_thread_delete(NULL);
}

static void usbh_audio_speaker_play_thread(void *argument)
{
    int ret;
    struct fs_file_t fs;
    uint32_t packsize = 0;
    uint32_t samples = 0;
    uint8_t *read_buf = NULL;

    wav_header_t wav_hdr;
    // wav_sample_t sample;

    fs_file_t_init(&fs);
    ret = fs_open(&fs, play_file, FS_O_READ);
    if (ret != 0) {
        printk("can not open wav file err: %d\r\n", ret);
        goto aplay_task_exit;
    }

    read_wav_header(&fs, &wav_hdr);

    packsize = wav_hdr.Fmt.BlockAlign * 48;

    struct usbh_audio_config config = {.samp_freq = wav_hdr.Fmt.SampleRate,
                                       .channels = wav_hdr.Fmt.NumChannels,
                                       .bitresolution = wav_hdr.Fmt.BitsPerSample};

    read_buf = usb_osal_malloc(128 * wav_hdr.Fmt.BlockAlign);

    ret = usbh_audio_speaker_open(&config);
    if (ret != 0) {
        printk("can not open speaker, errcode: %d\r\n", ret);
        goto aplay_task_exit;
    }

    while (samples < (wav_hdr.Data.Subchunk2Size / wav_hdr.Fmt.BlockAlign)) {
        if (usbh_audio_speaker_fifo_space() < 128 * wav_hdr.Fmt.BlockAlign) {
            k_msleep(1);
            continue;
        }
        ret = read_wav_samples(&fs, (void *)read_buf, 128, wav_hdr.Fmt.BlockAlign, samples);
        if (ret < 0) {
            printk("read samples from wav fail.\r\n");
            break;
        }
        samples += ret / wav_hdr.Fmt.BlockAlign;
        usbh_audio_speaker_fifo_write(read_buf, ret);
        // printf("speak read %d samples\r\n", samples);
    };

    printk("play music data finish.\r\n");

aplay_task_exit:

    if (read_buf != NULL) {
        usb_osal_free(read_buf);
    }
    usbh_audio_speaker_close();
    fs_close(&fs);

    usb_osal_thread_delete(NULL);
}

static int cmd_arecord_handle(const struct shell *sh, size_t argc, char **argv)
{
    struct usbh_audio *audio_class;
    if (argv[1][0]) {
        strcpy(record_file, argv[1]);
    } else {
        strcpy(record_file, "/SD:/RECORD.WAV");
    }
    audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        printk("audio mic not exists.\r\n");
        return -1;
    }
    usb_osal_thread_create("usbh_mic", 3072, 5, usbh_audio_mic_record_thread, NULL);
    return 0;
    // usbh_audio_mic_stream_start(48000);
}

static int cmd_aplay_handle(const struct shell *sh, size_t argc, char **argv)
{
    struct usbh_audio *audio_class;
    if (argv[1][0]) {
        strcpy(play_file, argv[1]);
    } else {
        strcpy(play_file, "/SD:/HC24.WAV");
    }

    audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        printk("audio speacker not exists.\r\n");
        return -1;
    }
    usb_osal_thread_create("usbh_spk", 3072, 5, usbh_audio_speaker_play_thread, NULL);
    return 0;
    // usbh_audio_mic_stream_start(48000);
}

void usbh_audio_mic_loopback_callback(struct usbh_audioframe *frame)
{
    uint32_t write_len;
    write_len = usbh_audio_speaker_fifo_write(frame->frame_buf, frame->frame_size);
    if (write_len != frame->frame_size) {
        printk("mic loopback loss %dbytes\r\n", frame->frame_size - write_len);
    }
}

static int cmd_loopback_handle(const struct shell *sh, size_t argc, char **argv)
{
    struct usbh_audio *audio_class;
    audio_class = (struct usbh_audio *)usbh_find_class_instance("/dev/audio0");
    if (audio_class == NULL) {
        printk("audio device not exists.\r\n");
        return -1;
    }
    struct usbh_audio_config config = {.samp_freq = 48000, .channels = 2, .bitresolution = 24};
    if (strcmp(argv[1], "start") == 0) {
        usbh_audio_speaker_open(&config);
        usbh_audio_mic_open(&config, usbh_audio_mic_loopback_callback);
    } else if (strcmp(argv[1], "stop") == 0) {
        usbh_audio_mic_close();
        usbh_audio_speaker_close();
    }

    // usb_osal_thread_create("usbh_spk", 3072, 5, usbh_audio_speaker_play_thread, NULL);
    return 0;
    // usbh_audio_mic_stream_start(48000);
}

SHELL_STATIC_SUBCMD_SET_CREATE(
    sub_uac, SHELL_CMD(arecord, NULL, "Usage: arecord [FILE]... [OPTION]...", cmd_arecord_handle),
    SHELL_CMD(aplay, NULL, "Usage: aplay [FILE]... [OPTION]...", cmd_aplay_handle),
    SHELL_CMD(loopback, NULL, "Usage: loopback [start]/[stop] ", cmd_loopback_handle), );

SHELL_CMD_REGISTER(uach, &sub_uac, "USB Audio Host utils Cmd", NULL);