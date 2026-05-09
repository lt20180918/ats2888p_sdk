#ifndef __DSP_TEST_INNER_H
#define __DSP_TEST_INNER_H

enum {
    DSP_CMD_USER_DEFINED = 0x100,
};

/**
 * @def MAX_PCM_DATA_SIZE
 * @brief Maximum PCM data buffer size (2KB) required by validated codec library
 */
#define MAX_PCM_DATA_SIZE  (2048)

#include "dsp_data_process.h"

typedef struct
{
	/** pointer of dsp session handle */
	void *dsp_session_handle;

	/** pointer of dsp session handle */
	void *session_inbuf[MAX_IN_CHANNELS];
	void *session_outbuf[MAX_OUT_CHANNELS];
    void *session_export[MAX_EXPORT_CHANNELS];

} dsp_data_process_handle_t;

typedef struct{
	uint8_t ch;
	uint16_t format;
	uint16_t sample_bits;
	uint16_t channels;
	uint16_t stream_type;
	uint16_t sub_format;
    uint32_t frame_size;
	uint32_t sample_rate;
} dsp_input_config_param_t;

typedef struct{
	uint8_t ch;
	uint16_t format;
	uint16_t sample_bits;
	uint16_t channels;
	uint16_t stream_type;
	uint16_t sub_format;
    uint32_t frame_size;
	uint32_t sample_rate;
} dsp_output_config_param_t;

dsp_data_process_handle_t *dsp_get_data_process_handle(void);

void disk_mount();

const char *disk_get_mount_point(void);

void init_session_buffer(void);

int mcu_set_input_config(dsp_input_config_param_t *param);

int mcu_set_output_config(dsp_output_config_param_t *param);


int mcu_start_data_processing(void);

void dsp_system_init(void);

int configure_input_channel(dsp_input_config_param_t *param, const char *filename);

int configure_output_channel(dsp_output_config_param_t *param, const char *filename);


void start_dsp_system(void);

int check_dsp_system_end(void);

int load_dsp_config(const char *filename);

#endif
