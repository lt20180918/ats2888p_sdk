#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// #include <os_api.h>
#include <acts_ringbuf.h>
#include <soc_regs.h>
#include "app_user.h"
#include "ipc.h"

extern ipc_handle_t ipchp_handle;
extern ipc_handle_t ipcll_handle;

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(dsp_app_play, LOG_LEVEL_INF);

extern struct sd_file *sd_fopen(const char *filename);
extern int sd_fseek(struct sd_file *sd_file, int offset, unsigned char whence);
extern int sd_fsize(const char *filename);
extern int sd_fread(struct sd_file *sd_file, void *buffer, int len);
extern void sd_fclose(struct sd_file *sd_file);

extern int sdcard_get_data(void *buffer, uint32_t per_len, uint32_t count);

typedef struct {
    uint32_t sample_rate;
    uint32_t channel_num;
    uint32_t channel_width;
} __packed cmd_private_t;

uint8_t audio_state = AUDIO_STATE_IDLE;

#define SINGLE_PKT_SIZE   (882)
#define AUDIO_FILE_NAME   "yequ1.wav"
#define AUDIO_BUFFER_SIZE (10 * SINGLE_PKT_SIZE)
static unsigned char audio_file_buf[AUDIO_BUFFER_SIZE];

void audio_play_thread(void *arg)
{
    uint32_t file_remain = 0;
    uint32_t file_size = 0;
    uint32_t read_offset = 0;
    uint32_t read_size = 0;
    struct sd_file *p_sdfs = NULL;

    LOG_INF("audio_play_thread enter\r\n");

    p_sdfs = sd_fopen(AUDIO_FILE_NAME);

    if (p_sdfs != NULL) {
        sd_fseek(p_sdfs, 0, 0);

        file_size = sd_fsize(AUDIO_FILE_NAME);
        LOG_INF("file_size:0x%x\n", file_size);
        if (file_size == 0) {
            LOG_ERR("invalid file_size\n");
        }
    }

    while (1) {
        k_msleep(10);

        if (audio_state == AUDIO_STATE_IDLE) {
            read_offset = 0;
            continue;
        }

        if (audio_state == AUDIO_STATE_LOCAL_RUNNING) {
            file_remain = file_size - read_offset;
            read_size = (file_remain >= AUDIO_BUFFER_SIZE) ? AUDIO_BUFFER_SIZE : (file_remain);
            sd_fseek(p_sdfs, read_offset, 0);
            int size_temp = sd_fread(p_sdfs, audio_file_buf, read_size);
            if (size_temp != read_size) {
                LOG_ERR("Failed to read, read_offset:0x%x, read_size:0x%x\n", read_offset,
                        read_size);
            }
            read_offset += read_size;
            if (read_offset >= file_size) {
                read_offset = 0;
            }

            if (size_temp > 0) {
                int offset = 0;
                int bytes_to_send = SINGLE_PKT_SIZE;
                while (offset < size_temp) {
                    if (audio_state != AUDIO_STATE_LOCAL_RUNNING) {
                        break;
                    }

                    if ((size_temp - offset) < SINGLE_PKT_SIZE) {
                        bytes_to_send = size_temp - offset;
                    }
                    int ret = ipc_send_data(ipchp_handle, WAV_DATA_CHANNEL, audio_file_buf + offset,
                                            bytes_to_send, true, IPC_BLOCK);
                    if (ret) {
                        LOG_ERR("ipc send err:%d\n", ret);
                    }

                    offset += bytes_to_send;
                    k_msleep(10);
                }
            }
        }
    }

    sd_fclose(p_sdfs);
}

struct k_thread user_thread;
#define USER_STACKSIZE 2048
K_THREAD_STACK_DEFINE(user_stack, USER_STACKSIZE);

void demo_audio_play_init(void)
{
    k_thread_create(&user_thread, (k_thread_stack_t *)user_stack, USER_STACKSIZE,
                    (k_thread_entry_t)audio_play_thread, NULL, NULL, NULL, 8, 0, K_NO_WAIT);
}
