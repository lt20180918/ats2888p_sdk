#ifndef __MEDIA_PLAYER_PARAMS_H__
#define __MEDIA_PLAYER_PARAMS_H__
#include "dsp_session_hal.h"
#include "media_player.h"
#include "media_player_parser.h"

typedef struct {
    uint8_t used_count;
    uint8_t core_type;
    int pipeline_id; //base on player_pipeline_cmd_e
    dsp_session_t *session;
} player_pipeline_t;

typedef struct {
    uint8_t used_count;
    player_type_e type;
    player_pipeline_t *pipeline_table[PIPELINE_MAX];
    dsp_session_t *session_table[DSP_TYPE_MAX];
    player_parser_t *parser_table[PARSER_ID_MAX];
} player_handle_t;

typedef struct {
    player_handle_t *player_table[MEDIA_PLAYER_MAX];
} player_context_t;

#endif
