/*
 * dsp_hal_decoder.h
 *
 *  Created on: 2025-10-25
 *      Author: wuyufan
 */
#ifndef __DSP_HAL_DATA_PROCESS_H
#define __DSP_HAL_DATA_PROCESS_H

#ifdef __cplusplus
extern "C" {
#endif

#include <dsp.h>
#include <dsp_hal.h>

#define MAX_IN_CHANNELS   1//2
#define MAX_OUT_CHANNELS  1//2
#define MAX_EXPORT_CHANNELS 2//4

enum {
    SYS_DATA_CHANNEL = 0x0,
    TEST_DATA_IN_CHANNEL0 = 1,
    TEST_DATA_IN_CHANNEL1,
    TEST_DATA_OUT_CHANNEL0 = 3,
    TEST_DATA_OUT_CHANNEL1,
    TEST_DATA_CHANNEL_MAX = 0x9,
};

#define RINGBUF_TYPE  uint32_t

/* session function configuration ids for data process functions */
enum {
	/* configure the default parameter set, for basic functions */
	DSP_DATA_PROCESS_NONE = DSP_CMD_USER_DEFINED + 0x800,

	/* configure the data process parameter set, struct data_process_params  */
	DSP_DATA_PROCESS_CONFIG_PARAM,

	/* configure the data process input parameter set, struct data_process_input_params */
	DSP_DATA_PROCESS_CONFIG_INPUT_PARAM,

	/* configure the data process output parameter set, struct data_process_output_params */
	DSP_DATA_PROCESS_CONFIG_OUTPUT_PARAM,

	/* configure the data process output parameter set, struct data_process_output_params */
	DSP_DATA_PROCESS_CONFIG_EXPORT_PARAM,

	/* configure the data process enable */
	DSP_DATA_PROCESS_CONFIG_ENABLE,

	/* configure the data process enable */
	DSP_DATA_PROCESS_CONFIG_DISABLE,

	/* configure the data process effect update */
	DSP_DATA_PROCESS_CONFIG_EFFECT,

};


struct data_process_params {
	uint16_t enable_export;
	uint16_t change_flag;
	uint32_t pbuf;
	uint32_t pbuf_sz;
} __packed;

struct data_process_input_params {
	uint16_t format;
	uint16_t sample_bits : 6;
	uint16_t channels : 2;
	uint16_t stream_type : 4;
	uint16_t sub_format : 2;
	uint32_t frame_size;
	uint32_t sample_rate;
	RINGBUF_TYPE input_buffer;
	uint32_t ext_pbuf;
	uint32_t ext_pbufsz;
} __packed;

struct data_process_output_params {
	uint16_t format;
	uint16_t sample_bits : 6;
	uint16_t channels : 2;
	uint16_t stream_type : 4;
	uint16_t sub_format : 2;
	uint32_t frame_size;
	uint32_t sample_rate;
	RINGBUF_TYPE output_buffer;
	uint32_t ext_pbuf;
	uint32_t ext_pbufsz;
} __packed;


struct data_process_export_params{
	RINGBUF_TYPE src_buf;
	RINGBUF_TYPE export_buffer;
	uint16_t export_mode; //1: block 2: no block
}__packed;



/* decoder function runtime */
struct data_process_runtime {
    uint16_t dsp_ready;
    uint16_t processing;
    uint32_t processed_frames;
    uint32_t error_count;
} __packed;

/* decoder function information */
struct data_process_info {
	struct data_process_input_params in_params[MAX_IN_CHANNELS];
	struct data_process_output_params out_params[MAX_OUT_CHANNELS];
	struct data_process_params param;
	struct data_process_runtime runtime;
	struct data_process_export_params export_params[MAX_EXPORT_CHANNELS];
} __packed;


#ifdef __cplusplus
}
#endif

#endif

