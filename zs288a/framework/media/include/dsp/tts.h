
#ifndef SRC_APPLICATION_DSP_CMD_TTS_H_
#define SRC_APPLICATION_DSP_CMD_TTS_H_

#include <stdint.h>
#include <acts_ringbuf.h>
#include <dsp/app_cmd.h>

enum {
	DSP_CMD_TTS_START = DSP_CMD_TTS,
    DSP_CMD_TTS_STOP,
};


typedef struct {
    struct acts_ringbuf *tts_buf;
    uint32_t start:1;
    uint32_t mix_start:1;
    uint32_t drop:1;
    uint32_t reserved_1:29;
} app_tts_t;


#endif /* SRC_APPLICATION_DSP_CMD_TTS_H_ */
