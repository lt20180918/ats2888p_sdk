
#ifndef SRC_APPLICATION_CMD_H_
#define SRC_APPLICATION_CMD_H_

#include "dsp_hal.h"

/* app command ids */
enum {
	DSP_CMD_KARAOKE = DSP_CMD_USER_DEFINED + 0,
    DSP_CMD_PLAYER = DSP_CMD_USER_DEFINED + 0x100,
    DSP_CMD_RECORDER = DSP_CMD_USER_DEFINED + 0x200,
    DSP_CMD_LIVE_CAPTURE = DSP_CMD_USER_DEFINED + 0x300,
    DSP_CMD_TWS = DSP_CMD_USER_DEFINED + 0x400,
    DSP_CMD_TTS = DSP_CMD_USER_DEFINED + 0x500,
    DSP_CMD_CONSOLE = DSP_CMD_USER_DEFINED + 0x600,
    DSP_CMD_LIVE_PLAYER = DSP_CMD_USER_DEFINED + 0x700,
};

typedef struct {
    int32_t vol;
} dsp_vol_t;

#include <dsp/media_softvolume.h>
#include <dsp/karaoke.h>
#include <dsp/player.h>
#include <dsp/recorder.h>
#include <dsp/live_capture.h>
#include <dsp/live_player.h>
#include <dsp/tts.h>
#include <dsp/tws.h>
#include <dsp/console.h>

typedef struct {
    app_karaoke_t karaoke;
    app_player_t player;
    app_recorder_t recorder;
    app_live_capture_t live_capture;
    app_tts_t tts;
    app_tws_t tws;
    app_live_player_t live_player;
} app_main_t;


#endif /* SRC_APPLICATION_CMD_H_ */
