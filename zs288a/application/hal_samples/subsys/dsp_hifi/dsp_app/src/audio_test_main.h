#ifndef __AUDIO_TEST_MAIN_H__
#define __AUDIO_TEST_MAIN_H__
#include "dsp_session_hal.h"

#define AUDIO_TEST_HP_CORE  1
#define AUDIO_TEST_LP_CORE  2
#define AUDIO_TEST_DUAL_CORE 3

extern int audio_test_main(dsp_app_context_t *ctx);

#endif
