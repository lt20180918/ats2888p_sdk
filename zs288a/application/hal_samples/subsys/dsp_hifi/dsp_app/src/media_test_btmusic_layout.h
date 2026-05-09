#ifndef __BTMUSIC_LAYOUT_H__
#define __BTMUSIC_LAYOUT_H__
#include "media_player.h"

#define BTMUSIC_PLAYER_RUN_CORE RUN_CORE_DSPHP
#define BTMUSIC_TEST_FORMAT DSP_FORMAT_AAC

#define BTMUSIC_PIPELINE_NUM   1
#define BTMUSIC_PLAY_PIPELINE_RUN_CORE   RUN_CORE_DSPHP

extern int btmusic_layout_pipeline(void *player_handle);
extern int btmusic_destroy_pipeline(void *player_handle);

#endif