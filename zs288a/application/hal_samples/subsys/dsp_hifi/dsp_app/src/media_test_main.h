#ifndef __MEDIA_TEST_MAIN_H__
#define __MEDIA_TEST_MAIN_H__
#include <sdfs.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include "acts_ringbuf.h"
#include "dsp_session_hal.h"
#include "dsp_app.h"


typedef struct {
    void *file_ptr;
    int file_size;
    uint32_t read_offset;
    char *read_buf;
    uint32_t read_buf_size;
    uint32_t read_finish_flag;
    struct acts_ringbuf *in_buf;
} sdfs_handle_t;

typedef struct {
    struct fs_file_t file;
    uint32_t file_size;
    char *read_buf;
    uint32_t read_buf_size;
    uint32_t read_finish_flag;
    char *write_buf;
    uint32_t write_buf_size;
    struct acts_ringbuf *in_buf; //btmusic in buf or btcall in buf
    struct acts_ringbuf *out_buf; //dump buf
    struct acts_ringbuf *out_buf2; //btcall enc buf
} card_handle_t;

extern int media_test_main(dsp_app_context_t *ctx);

#endif
