#ifndef __DSP_APP_H__
#define __DSP_APP_H__
#include "dsp_session_hal.h"
#include "media_player.h"

#define TEMP_BUF_MAX_SIZE  8*1024

extern uint8_t g_temp_buf[TEMP_BUF_MAX_SIZE];
extern uint32_t g_temp_buf_length;

typedef enum {
    AUDIO_TEST_MODE = 0,
    MEDIA_TEST_MODE,
    PIPELINE_TEST_MODE,
    AL_VERIFY_TEST_MODE,
} dsp_app_test_mode_e;

typedef enum {
    DATA_TYPE_SDFS = 0,
    DATA_TYPE_CARD,
    DATA_TYPE_BUFFER,
} dsp_app_data_type_e;

typedef enum {
    DUMP_DECODE_OUT = 0,
    DUMP_POST_OUT,
    DUMP_PLAYBACK_OUT,
    DUMP_ENCODE_OUT = 0,
    DUMP_PRE_OUT,
    DUMP_CAPTURE_OUT,
} dsp_app_dump_e;

typedef struct {
    dsp_app_test_mode_e test_mode;
    dsp_app_data_type_e data_type_input;
    dsp_app_data_type_e data_type_output;
    player_type_e player_type;

    uint8_t dump_node_enable;
    dsp_app_dump_e dump_node;

    uint8_t test_count;
    uint8_t test_loop_enable;
    
    void *sdfs_in_file;
    void *card_in_file;
    void *card_out_file;

    struct acts_ringbuf *bt_in_buf;
    struct acts_ringbuf *bt_out_buf;
    struct acts_ringbuf *dump_buf;

    void *player_handle;

    void *current_test_context;
} dsp_app_context_t;

#endif
