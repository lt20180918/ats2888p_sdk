#ifndef __ALGORITHM_VERIFY_MAIN_H__
#define __ALGORITHM_VERIFY_MAIN_H__
#include <sdfs.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include "acts_ringbuf.h"
#include "dsp_session_hal.h"
#include "dsp_app.h"

typedef enum {
    VERIFY_DECODE_MODE = 0,
    VERIFY_ENCODE_MODE,
} verify_test_mode_e;

typedef struct {
    uint8_t input_file[12];
    uint8_t output_file[12];
    uint32_t width;
    uint32_t channels;
    uint32_t sample_rate;
    uint32_t bit_rate;
    uint32_t frame_len;
    uint32_t hr_flag;
} verify_file_item_t;

typedef struct {
    dsp_stream_type_e stream_type;
    player_type_e player_type;
    verify_test_mode_e test_mode;
    
    void *player_handle;
    
    uint32_t test_count;
    uint32_t test_loop_enable;

    struct fs_file_t in_file;
    uint32_t in_file_size;
    struct fs_file_t out_file;
    uint32_t out_file_size;

    dsp_app_data_type_e indata_type;
    char *indata_buf;
    uint32_t indata_buf_size;
    uint32_t indata_finish_flag;
    
    dsp_app_data_type_e outdata_type;
    char *outdata_buf;
    uint32_t outdata_buf_size;

    uint32_t need_parser_flag;
    io_stream_t indata_stream;
    player_parser_info_t parser_info;
    
    struct acts_ringbuf *indata_pool;
    struct acts_ringbuf *outdata_pool;

    uint32_t prev_length;
    uint32_t check_count;
    
} al_verify_context_t;

extern int al_verify_test_main(dsp_app_context_t *ctx);

#endif
