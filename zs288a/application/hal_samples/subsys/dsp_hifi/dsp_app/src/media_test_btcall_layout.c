#include "dsp_hal.h"
#include "dsp_session_hal.h"
#include "acts_ringbuf.h"
#include "dsp_app.h"
#include "media_player.h"
#include "media_test_btcall_layout.h"
#include "media_player_mem.h"

#define SUPPORT_ASRC_NODE
#define ASRC_OUTPUT_SAMPLERATE   48

extern dsp_app_context_t g_ctx;

/* 蓝牙通话布局说明:
   1. 此文件为应用层文件, 节点内所有的信息可根据应用层的参数来赋值;
   2. 包含2条pipeline, 每条pipeline包含3节点, 共6节点, 用了4个线程
      > PIPELIEN_BTCALL_PLAY的节点
        > 解码节点: 优先级为4, 栈大小为2048, 在线程中的位置为0号
        > 后处理节点: 优先级为4, 栈大小为2048, 在线程中的位置为1号
        > 播放节点: 优先级为3, 栈大小为2048, 在线程中的位置为0号
      > PIPELINE_BTCALL_CAPTURE的节点
        > 采集节点: 优先级为6, 栈大小为2048, 在线程中的位置为0号
        > 前处理节点: 优先级为6, 栈大小为2048, 在线程中的位置为1号
        > 编码节点: 优先级为5, 栈大小为2048, 在线程中的位置为0号
 */


static void _btcall_create_dump_channel(dsp_app_context_t *ctx, dsp_func_param_t *func_node)
{
    uint32_t buf_size;
#ifdef MEM_ALLOCATE_STATICAL
    struct acts_ringbuf *monitor_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR_RINGBUF);
    uint8_t *monitor_buf = media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR);
    buf_size = media_player_get_memory_size(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR);
    func_node->out_data_channels[1].data_buf = monitor_ringbuf;
    func_node->out_data_channels[1].data_buf_size = buf_size;
    acts_ringbuf_init(monitor_ringbuf, monitor_buf, buf_size);
#else
    buf_size = media_player_get_memory_size(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR);
    //uint32_t mem_id = media_player_get_memory_id(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR);
    //func_node.out_data_channels[1].data_buf = (struct acts_ringbuf *)media_player_create_ringbuffer(player_handle, pipeline, buf_size, mem_id);
    uint8_t *dump_share_buf = media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR);
    struct acts_ringbuf *monitor_ringbuf = (struct acts_ringbuf *)dump_share_buf;
    uint8_t *monitor_buf = dump_share_buf + sizeof(struct acts_ringbuf);
    acts_ringbuf_init(monitor_ringbuf, monitor_buf, buf_size);
    func_node->out_data_channels[1].data_buf = monitor_ringbuf;
    func_node->out_data_channels[1].data_buf_size = buf_size;
    ctx->dump_buf = func_node->out_data_channels[1].data_buf;
#endif
}


int btcall_layout_decode_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_DECODE,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = BTCALL_TEST_FORMAT,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 4,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_DECODE_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = 8;
        func_node.out_channel_count ++;
    }

    /* input channel 0 */
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_DECODE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_BT};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));

#ifdef MEM_ALLOCATE_STATICAL
    struct acts_ringbuf *input_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INPUT_RINGBUF);
    uint8_t *bt_buf = media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INDATA);
    uint32_t buf_size = media_player_get_memory_size(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INDATA);
    func_node.in_data_channels[0].data_buf = input_ringbuf;//ipc_data_channel_create(session->ipc_handle, 10 * 1024, DATA_CH_BT_INPUT);
    func_node.in_data_channels[0].data_buf_size = buf_size;
    acts_ringbuf_init(input_ringbuf, bt_buf, buf_size);
#else
    uint32_t buf_size = media_player_get_memory_size(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INDATA);
    uint32_t mem_id = media_player_get_memory_id(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INDATA);
    func_node.in_data_channels[0].data_buf = (struct acts_ringbuf *)media_player_create_ringbuffer(player_handle, pipeline, buf_size, mem_id);
    func_node.in_data_channels[0].data_buf_size = buf_size;
    ctx->bt_in_buf = func_node.in_data_channels[0].data_buf;
#endif
    /* output channel 0 */
    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_DECODE, 0, 0, pipeline, DSP_FUNC_POST_PROCESS, 0, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    /* output channel 1*/
    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_DECODE_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_DECODE, 1, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}

#ifdef SUPPORT_ASRC_NODE
int btcall_layout_asrc_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_POST_PROCESS,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_ASRC_FRAME_SSRC,
        .thread_pos = 1,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 4,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, ASRC_OUTPUT_SAMPLERATE},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_POST_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = ASRC_OUTPUT_SAMPLERATE;
        func_node.out_channel_count ++;
    }

    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 0, 0, pipeline, DSP_FUNC_DECODE, 0, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 0, 0, pipeline, DSP_FUNC_POST_PROCESS, 1, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_POST_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_POST_PROCESS, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}

int btcall_layout_peq_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_POST_PROCESS,
        .func_instance_id = 1,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_POSTPRO_PEQ,
        .thread_pos = 2,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 4,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, ASRC_OUTPUT_SAMPLERATE},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, ASRC_OUTPUT_SAMPLERATE},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_POST_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = ASRC_OUTPUT_SAMPLERATE;
        func_node.out_channel_count ++;
    }

    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 1, 0, pipeline, DSP_FUNC_POST_PROCESS, 0, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 1, 0, pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_POST_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_POST_PROCESS, 1, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}


int btcall_layout_playback_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 256,
        .func_id = DSP_FUNC_AUDIO_PLAYBACK,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_PCM,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 3,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, ASRC_OUTPUT_SAMPLERATE},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, ASRC_OUTPUT_SAMPLERATE},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_PLAYBACK_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = ASRC_OUTPUT_SAMPLERATE;
        func_node.out_channel_count ++;
    }
    
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 0, pipeline, DSP_FUNC_POST_PROCESS, 1, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_DAC0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_PLAYBACK_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}

#else
int btcall_layout_peq_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_POST_PROCESS,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_POSTPRO_PEQ,
        .thread_pos = 1,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 4,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_POST_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = 8;
        func_node.out_channel_count ++;
    }

    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 0, 0, pipeline, DSP_FUNC_DECODE, 0, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 0, 0, pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_POST_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_POST_PROCESS, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}


int btcall_layout_playback_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 256,
        .func_id = DSP_FUNC_AUDIO_PLAYBACK,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_PCM,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 3,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_PLAYBACK_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = 8;
        func_node.out_channel_count ++;
    }
    
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 0, pipeline, DSP_FUNC_POST_PROCESS, 0, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_DAC0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_PLAYBACK_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}
#endif

int btcall_layout_capture_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 256,
        .func_id = DSP_FUNC_AUDIO_CAPTURE,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_PCM,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 6,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_CAPTURE_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = 8;
        func_node.out_channel_count ++;
    }
    
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_AUDIO_CAPTURE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_ADC2};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 0;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_AUDIO_CAPTURE, 0, 0, pipeline, DSP_FUNC_PRE_PROCESS, 0, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_CAPTURE_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_AUDIO_CAPTURE, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}

int btcall_layout_preprocess_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_PRE_PROCESS,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_PCM,
        .thread_pos = 1,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 6,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_PRE_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = 8;
        func_node.out_channel_count ++;
    }

    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_PRE_PROCESS, 0, 0, pipeline, DSP_FUNC_AUDIO_CAPTURE, 0, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_PRE_PROCESS, 0, 0, pipeline, DSP_FUNC_ENCODE, 0, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_PRE_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_PRE_PROCESS, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}

int btcall_layout_encode_node(void *player_handle, uint32_t pipeline)
{
    dsp_app_context_t *ctx = &g_ctx;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_ENCODE,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = BTCALL_TEST_FORMAT,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 5,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
        .out_data_channels[0] = {
            .data_format = {32, 1, 8},
        },
    };

    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_ENCODE_OUT)) {
        dsp_data_format_t *data_format = &func_node.out_data_channels[func_node.out_channel_count].data_format;
        data_format->width = 32;
        data_format->channels = 1;
        data_format->sample_rate = 8;
        func_node.out_channel_count ++;
    }

    /* input channel 0 */
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_ENCODE, 0, 0, pipeline, DSP_FUNC_PRE_PROCESS, 0, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    /* output channel 0 */
    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_ENCODE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_BT};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));

#ifdef MEM_ALLOCATE_STATICAL
    struct acts_ringbuf *input_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_OUTPUT_RINGBUF);
    uint8_t *bt_buf = media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_OUTDATA);
    uint32_t buf_size = media_player_get_memory_size(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_OUTDATA);
    func_node.out_data_channels[0].data_buf = input_ringbuf;//ipc_data_channel_create(session->ipc_handle, 10 * 1024, DATA_CH_BT_INPUT);
    func_node.out_data_channels[0].data_buf_size = buf_size;
    acts_ringbuf_init(input_ringbuf, bt_buf, buf_size);
#else
    uint32_t buf_size = media_player_get_memory_size(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_OUTDATA);
    uint32_t mem_id = media_player_get_memory_id(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_OUTDATA);
    func_node.out_data_channels[0].data_buf = (struct acts_ringbuf *)media_player_create_ringbuffer(player_handle, pipeline, buf_size, mem_id);
    func_node.out_data_channels[0].data_buf_size = buf_size;
    ctx->bt_out_buf = func_node.out_data_channels[0].data_buf;
    printk("FGR bt out buf:%p\n", ctx->bt_out_buf);
#endif

    /* output channel 1*/
    if ((ctx->dump_node_enable) && (ctx->dump_node == DUMP_ENCODE_OUT)) {
        dsp_channel_connect_t out_data1_connect = 
            {pipeline, DSP_FUNC_ENCODE, 0, 1, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
        memcpy(&func_node.out_data_channels[1].data_connect, &out_data1_connect, sizeof(dsp_channel_connect_t));
        _btcall_create_dump_channel(ctx, &func_node);
    }

    return media_player_layout_pipeline(player_handle, &func_node);
}

int btcall_layout_pipeline(void *player_handle)
{
    dsp_pipeline_param_t pipeline_param[BTCALL_PIPELINE_NUM] = {
        {.pipeline_id=PIPELIEN_BTCALL_PLAY, .run_core=BTCALL_PLAY_PIPELINE_RUN_CORE},
        {.pipeline_id=PIPELINE_BTCALL_CAPTURE, .run_core=BTCALL_CAPTURE_PIPELINE_RUN_CORE},
    };

    //创建pipeline
    for (int i = 0; i < BTCALL_PIPELINE_NUM; i ++) {
        printk("layout pipe:%d,%d\n", pipeline_param[i].pipeline_id, pipeline_param[i].run_core);
        if (media_player_create_pipeline(player_handle, &pipeline_param[i]) < 0) {
            printk("create pipeline fail <%d>\n", pipeline_param[i].pipeline_id);
            return -1;
        }
    }

    //添加解码节点
    btcall_layout_decode_node(player_handle, PIPELIEN_BTCALL_PLAY);

#ifdef SUPPORT_ASRC_NODE
    //添加ASRC节点
    btcall_layout_asrc_node(player_handle, PIPELIEN_BTCALL_PLAY);
#endif

    //添加PEQ节点
    btcall_layout_peq_node(player_handle, PIPELIEN_BTCALL_PLAY);

    //添加播放节点
    btcall_layout_playback_node(player_handle, PIPELIEN_BTCALL_PLAY);

    //添加采集节点
    btcall_layout_capture_node(player_handle, PIPELINE_BTCALL_CAPTURE);

    //添加前处理节点
    btcall_layout_preprocess_node(player_handle, PIPELINE_BTCALL_CAPTURE);

    //添加编码节点
    btcall_layout_encode_node(player_handle, PIPELINE_BTCALL_CAPTURE);

    return 0;
}

int btcall_destroy_pipeline(void *player_handle)
{
    uint32_t mem_id;

    mem_id = media_player_get_memory_id(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INDATA);
    media_player_destroy_ringbuffer(player_handle, PIPELIEN_BTCALL_PLAY, mem_id);
    media_player_delete_pipeline(player_handle, PIPELIEN_BTCALL_PLAY);

    mem_id = media_player_get_memory_id(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_OUTDATA);
    media_player_destroy_ringbuffer(player_handle, PIPELINE_BTCALL_CAPTURE, mem_id);
    media_player_delete_pipeline(player_handle, PIPELINE_BTCALL_CAPTURE);

    return 0;
}


