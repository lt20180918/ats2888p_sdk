#ifndef __MEDIA_PLAYER_H__
#define __MEDIA_PLAYER_H__
#include "dsp_session_hal.h"
#include "stream.h"

#define MAX_FUNC_CMD_PLAYLOAD_SIZE   64  /* config命令的payload最大长度 */
#define MAX_PIPELINE_PER_DSP          8  /* 同时支持的最大pipeline条数 */
#define MAX_FUNCS_PER_PIPELINE        8  /* 单条pipeline同时支持的最大节点个数 */
#define MAX_CHANNELS_PER_FUNC         3  /* 每个func最大支持的单方向通道数 */

/* 输入输出端口用于填充playback节点的dst_channel_id或者capture的dst_channel_id */
#define DATA_CH_CONNECT_TO_HW_BASE    MAX_CHANNELS_PER_FUNC + 1
#define DATA_CH_CONNECT_TO_DAC0       DATA_CH_CONNECT_TO_HW_BASE + 0
#define DATA_CH_CONNECT_TO_DAC1       DATA_CH_CONNECT_TO_HW_BASE + 1
#define DATA_CH_CONNECT_TO_SPDIFTX    DATA_CH_CONNECT_TO_HW_BASE + 2
#define DATA_CH_CONNECT_TO_SPDIFRX    DATA_CH_CONNECT_TO_HW_BASE + 3
#define DATA_CH_CONNECT_TO_I2STX0     DATA_CH_CONNECT_TO_HW_BASE + 4
#define DATA_CH_CONNECT_TO_I2STX1     DATA_CH_CONNECT_TO_HW_BASE + 5
#define DATA_CH_CONNECT_TO_I2STX2     DATA_CH_CONNECT_TO_HW_BASE + 6
#define DATA_CH_CONNECT_TO_I2STX3     DATA_CH_CONNECT_TO_HW_BASE + 7
#define DATA_CH_CONNECT_TO_I2STX4     DATA_CH_CONNECT_TO_HW_BASE + 8
#define DATA_CH_CONNECT_TO_ADC0       DATA_CH_CONNECT_TO_HW_BASE + 9
#define DATA_CH_CONNECT_TO_ADC1       DATA_CH_CONNECT_TO_HW_BASE + 10
#define DATA_CH_CONNECT_TO_ADC2       DATA_CH_CONNECT_TO_HW_BASE + 11
#define DATA_CH_CONNECT_TO_ADC3       DATA_CH_CONNECT_TO_HW_BASE + 12
#define DATA_CH_CONNECT_TO_ADC4       DATA_CH_CONNECT_TO_HW_BASE + 13
#define DATA_CH_CONNECT_TO_I2SRX0     DATA_CH_CONNECT_TO_HW_BASE + 14
#define DATA_CH_CONNECT_TO_I2SRX1     DATA_CH_CONNECT_TO_HW_BASE + 15
#define DATA_CH_CONNECT_TO_I2SRX2     DATA_CH_CONNECT_TO_HW_BASE + 16
#define DATA_CH_CONNECT_TO_I2SRX3     DATA_CH_CONNECT_TO_HW_BASE + 17
#define DATA_CH_CONNECT_TO_I2SRX4     DATA_CH_CONNECT_TO_HW_BASE + 18
#define DATA_CH_CONNECT_TO_HW_MAX     DATA_CH_CONNECT_TO_HW_BASE + 31

#define DATA_CH_CONNECT_TO_SPECAIL_BASE    DATA_CH_CONNECT_TO_HW_MAX + 1
#define DATA_CH_CONNECT_TO_MONITOR         DATA_CH_CONNECT_TO_SPECAIL_BASE + 0
#define DATA_CH_CONNECT_TO_BT              DATA_CH_CONNECT_TO_SPECAIL_BASE + 1
#define DATA_CH_CONNECT_TO_SPECAIL_MAX     DATA_CH_CONNECT_TO_SPECAIL_BASE + 15

#define DATA_CH_CONNECT_TO_DSP_BASE        DATA_CH_CONNECT_TO_SPECAIL_MAX + 1
#define DATA_CH_CONNECT_TO_DSP_CH0         DATA_CH_CONNECT_TO_DSP_BASE + 0
#define DATA_CH_CONNECT_TO_DSP_CH1         DATA_CH_CONNECT_TO_DSP_BASE + 1
#define DATA_CH_CONNECT_TO_DSP_CH2         DATA_CH_CONNECT_TO_DSP_BASE + 2
#define DATA_CH_CONNECT_TO_DSP_MAX         DATA_CH_CONNECT_TO_DSP_BASE + 8


typedef enum {
    RUN_CORE_DSPHP = (1<<0),
    RUN_CORE_DSPLP = (1<<1),
} dsp_run_core_e;

typedef enum {
    THREAD_TYPE_SLEEP = 0,
    THREAD_TYPE_TIMER = 1,
    THREAD_TYPE_MAX
} dsp_thread_type_e;

typedef enum {
    DSP_CMD_PIPELINE_CREATE = 0,
    DSP_CMD_PIPELINE_DESTROY,
    DSP_CMD_PIPELINE_START,
    DSP_CMD_PIPELINE_STOP,
    DSP_CMD_PIPELINE_PAUSE,
    DSP_CMD_PIPELINE_RESUME,
    DSP_CMD_PIPELINE_ADD_FUNC,
    DSP_CMD_PIPELINE_CONFIG_FUNC,
} dsp_pipeline_cmd_e;

typedef enum {
    DSP_FUNC_NONE = 0,
    DSP_FUNC_DECODE,
    DSP_FUNC_ENCODE,
    DSP_FUNC_PRE_PROCESS,
    DSP_FUNC_POST_PROCESS,
    DSP_FUNC_AUDIO_CAPTURE,
    DSP_FUNC_AUDIO_PLAYBACK,
    DSP_FUNC_MAX
} dsp_func_id_e;

typedef enum {
	UNSUPPORT_TYPE_DSP = 0,
	DSP_FORMAT_MP3,
	DSP_FORMAT_WMA,
	DSP_FORMAT_WAV,
	DSP_FORMAT_FLA,
	DSP_FORMAT_APE,
	DSP_FORMAT_AAC,
	DSP_FORMAT_OGG,
	DSP_FORMAT_ACT,
	DSP_FORMAT_AMR,
	DSP_FORMAT_SBC,
	DSP_FORMAT_MSBC,
	DSP_FORMAT_OPUS,
	DSP_FORMAT_AAX,
	DSP_FORMAT_AA,
	DSP_FORMAT_CVSD,
	DSP_FORMAT_SPEEX,
	DSP_FORMAT_PCM,
	DSP_FORMAT_LDAC,
	DSP_FORMAT_NAV,
	DSP_FORMAT_NAV_SEP,
	DSP_FORMAT_M4A,
	DSP_FORMAT_MP3_MCU,
	DSP_FORMAT_PCM_MCU,

	DSP_FORMAT_ASRC_FRAME_SSRC = 32,
	DSP_FORMAT_ASRC_FRAME_SAMPS,
	DSP_FORMAT_ASRC_FRAME_PHASE,
	DSP_FORMAT_POSTPRO_AGC,
	DSP_FORMAT_POSTPRO_PEQ,
	DSP_FORMAT_POSTPRO_NR,
} dsp_stream_type_e;

typedef struct {
    uint32_t func_cmd : 6;
    uint32_t pipeline_id : 4;
    uint32_t func_id : 5;
    uint32_t func_instance_id : 3;
    uint32_t payload_size : 14;
    uint8_t payload[MAX_FUNC_CMD_PLAYLOAD_SIZE];
} dsp_config_cmd_t;

typedef struct {
	uint32_t width : 8;         // such as 16, 24, 32
	uint32_t channels : 8;      // such as 1, 2, 3
	uint32_t sample_rate : 8;   // such as 16
	uint32_t bit_rate : 8;      // no use
} dsp_data_format_t;

typedef struct {
    uint32_t pipeline_id : 4;
    uint32_t run_core : 4;
    uint32_t reserve : 24;
} dsp_pipeline_param_t;

typedef struct {
    uint32_t src_pipeline_id : 4;
    uint32_t src_func_id : 5;
    uint32_t src_func_instance_id : 3;
    uint32_t src_channel_id : 20;
    uint32_t dst_pipeline_id : 4;
    uint32_t dst_func_id : 5;
    uint32_t dst_func_instance_id : 3;
    uint32_t dst_channel_id : 20;
} dsp_channel_connect_t;


typedef struct {
    dsp_data_format_t data_format;
    dsp_channel_connect_t data_connect;
    struct acts_ringbuf *data_buf;
    unsigned int data_buf_size;
} dsp_data_channel_t;

typedef struct {
    uint32_t pipeline_id : 4;
    uint32_t func_id : 5;
    uint32_t func_instance_id : 3;
    uint32_t stream_format : 6;
    uint32_t frame_size : 12;
    uint32_t reserve1 : 2;
    
    uint32_t thread_pos : 4;
    uint32_t thread_type : 3;
    uint32_t thread_sleep_time : 4;
    uint32_t thread_priority : 4;
    uint32_t thread_stack_size : 12;
    uint32_t reserve2 : 5;
    
    uint32_t in_channel_count : 3;
    uint32_t out_channel_count : 3;
    uint32_t reserve3 : 26;
    dsp_data_channel_t in_data_channels[MAX_CHANNELS_PER_FUNC];
    dsp_data_channel_t out_data_channels[MAX_CHANNELS_PER_FUNC];
} dsp_func_param_t;

typedef enum {
    PIPELINE_BTMUSIC_PLAY = 0,
    PIPELIEN_BTCALL_PLAY,
    PIPELINE_BTCALL_CAPTURE,
    PIPELINE_TTS_PLAY,
    PIPELINE_AL_VERIFY,
    PIPELINE_MAX,
} dsp_pipeline_id_e;

typedef enum {
    MEDIA_PLAYER_TTS = 0,
    MEDIA_PLAYER_BTMUSIC,
    MEDIA_PLAYER_BTCALL,
    MEDIA_PLAYER_KARAOK,
    MEDIA_PLAYER_GAMEMUSIC,
    MEDIA_PLAYER_LOCALMUSIC,
    MEDIA_PLAYER_LEAUDIO,
    MEDIA_PLAYER_VERIFY,
    MEDIA_PLAYER_MAX,
} player_type_e;

typedef struct {
    uint32_t dsp_core;
} player_param_t;

typedef enum {
    PARSER_ID_LOCAL_MUSIC = 0,
    PARSER_ID_TTS,
    PARSER_ID_MAX,
} player_parser_id_e;

typedef struct {
    player_parser_id_e id;
    dsp_stream_type_e stream_type;
    io_stream_t indata_stream;
    struct acts_ringbuf *outdata_pool;
} player_parser_param_t;

typedef struct {
    uint32_t sample_rate;
    uint32_t channels;
} player_parser_info_t;

extern void *media_player_open(player_type_e type, player_param_t *param);
extern int media_player_close(void *handle);
extern int media_player_play(void *handle);
extern int media_player_stop(void *handle);
extern int media_player_pause(void *handle);
extern int media_player_resume(void *handle);

extern int media_player_create_pipeline(void *handle, dsp_pipeline_param_t *param);
extern int media_player_delete_pipeline(void *handle, dsp_pipeline_id_e id);
extern int media_player_layout_pipeline(void *handle, dsp_func_param_t *param);
extern int media_player_config_pipeline(void *handle, dsp_config_cmd_t *config_param);
extern void *media_player_create_ringbuffer(void *handle, dsp_pipeline_id_e pipeline_id, uint32_t buffer_len, uint32_t mem_id);
extern int media_player_destroy_ringbuffer(void *handle, dsp_pipeline_id_e pipeline_id, uint32_t mem_id);

extern int media_player_create_parser(void *handle, player_parser_param_t *param, player_parser_info_t *info);
extern int media_player_destroy_parser(void *handle, player_parser_id_e id);

#endif
