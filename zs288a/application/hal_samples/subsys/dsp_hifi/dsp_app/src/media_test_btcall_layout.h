#ifndef __BTCALL_LAYOUT_H__
#define __BTCALL_LAYOUT_H__
#include "media_player.h"

#define BTCALL_PLAYER_RUN_CORE  RUN_CORE_DSPHP
#define BTCALL_TEST_FORMAT  DSP_FORMAT_CVSD

#define BTCALL_PIPELINE_NUM   2
#define BTCALL_PLAY_PIPELINE_RUN_CORE   RUN_CORE_DSPHP
#define BTCALL_CAPTURE_PIPELINE_RUN_CORE  RUN_CORE_DSPHP

extern int btcall_layout_pipeline(void *player_handle);
extern int btcall_destroy_pipeline(void *player_handle);

#endif