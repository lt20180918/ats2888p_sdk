#ifndef __ALGORITHM_VERIFY_LAYOUT_H__
#define __ALGORITHM_VERIFY_LAYOUT_H__
#include "media_player.h"
#include "algorithm_verify_main.h"

#define AL_VERIFY_PLAYER_RUN_CORE RUN_CORE_DSPHP
#define AL_VERIFY_PIPELINE_NUM   1
#define AL_VERIFY_PLAY_PIPELINE_RUN_CORE   RUN_CORE_DSPHP

extern int al_verify_layout_pipeline(void *player_handle, verify_file_item_t *file_item);
extern int al_verify_destroy_pipeline(void *player_handle);

#endif