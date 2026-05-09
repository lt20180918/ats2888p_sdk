#ifndef _SINE_WAVE_H
#define _SINE_WAVE_H
#include <stdint.h>

#define SINE_WAVE_TABLE_LEN (2048)
#define POS_MAX             (0x10000 * SINE_WAVE_TABLE_LEN)
#define DEFAULT_STEP        (0x50000)
#define DEFAULT_VAL         (128)

struct sine_wave {
    int32_t vol;
    uint32_t step;
    uint32_t pos;
    // uint16_t sample_rate;
    const int32_t *sine_wave_table;
};

enum sample_bits_t {
    SAMPLE_16BITS = 2,
    SAMPLE_24BITS = 3,
    SAMPLE_32BITS = 4
};

void sine_wave_init(struct sine_wave *wave);

int32_t sine_wave_next_sample(struct sine_wave *wave);

uint32_t sine_wave_fill_samples(struct sine_wave *wave, uint8_t *buffer, uint32_t sample_count,
                                uint32_t bit_type, uint32_t chans);

// void sine_wave_get_samples(struct sine_wave *wave, int16_t *buffer, uint16_t sample_count);

#endif