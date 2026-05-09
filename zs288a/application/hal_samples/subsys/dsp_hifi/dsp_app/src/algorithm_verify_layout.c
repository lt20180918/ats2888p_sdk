#include "dsp_hal.h"
#include "dsp_session_hal.h"
#include "acts_ringbuf.h"
#include "dsp_app.h"
#include "algorithm_verify_layout.h"
#include "media_player_mem.h"


extern dsp_app_context_t g_ctx;

static void _al_verify_create_dump_channel(al_verify_context_t *ctx, dsp_func_param_t *func_node)
{
    uint32_t buf_size;
#ifdef MEM_ALLOCATE_STATICAL
    printk("error: not support statical mem\n");
#else
    buf_size = media_player_get_memory_size(MEDIA_PLAYER_VERIFY, MEM_FOR_MONITOR);
    uint8_t *dump_share_buf = media_player_get_memory(MEDIA_PLAYER_VERIFY, MEM_FOR_MONITOR);
    struct acts_ringbuf *monitor_ringbuf = (struct acts_ringbuf *)dump_share_buf;
    uint8_t *monitor_buf = dump_share_buf + sizeof(struct acts_ringbuf);
    acts_ringbuf_init(monitor_ringbuf, monitor_buf, buf_size);
    func_node->out_data_channels[0].data_buf = monitor_ringbuf;
    func_node->out_data_channels[0].data_buf_size = buf_size;
    ctx->outdata_pool = func_node->out_data_channels[0].data_buf;
    printk("outdata pool:%x, len:%d\n", (uint32_t)ctx->outdata_pool, acts_ringbuf_length(ctx->outdata_pool));
#endif
}

int al_verify_layout_decode_node(void *player_handle, uint32_t pipeline, verify_file_item_t *file_item)
{
    al_verify_context_t *ctx = (al_verify_context_t *)g_ctx.current_test_context;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_DECODE,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = ctx->stream_type,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 5,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {file_item->width, file_item->channels, file_item->sample_rate},
        },
        .out_data_channels[0] = {
            .data_format = {file_item->width, file_item->channels, file_item->sample_rate},
        },
    };


    /* input channel 0 */
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_DECODE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_BT};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));

#ifdef MEM_ALLOCATE_STATICAL
    printk("error: not support statical mem\n");
#else
    uint32_t buf_size = media_player_get_memory_size(MEDIA_PLAYER_VERIFY, MEM_FOR_VERIFY_INDATA);
    uint32_t mem_id = media_player_get_memory_id(MEDIA_PLAYER_VERIFY, MEM_FOR_VERIFY_INDATA);
    func_node.in_data_channels[0].data_buf = (struct acts_ringbuf *)media_player_create_ringbuffer(player_handle, pipeline, buf_size, mem_id);
    func_node.in_data_channels[0].data_buf_size = buf_size;
    ctx->indata_pool = func_node.in_data_channels[0].data_buf;
    printk("verify indata ringbuf:%p\n", ctx->indata_pool);
#endif

    /* output channel 0 */
    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_DECODE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    _al_verify_create_dump_channel(ctx, &func_node);

    return media_player_layout_pipeline(player_handle, &func_node);
}

int al_verify_layout_encode_node(void *player_handle, uint32_t pipeline, verify_file_item_t *file_item)
{
    al_verify_context_t *ctx = (al_verify_context_t *)g_ctx.current_test_context;
    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_ENCODE,
        .func_instance_id = 0,
        .pipeline_id = pipeline,
        .stream_format = ctx->stream_type,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_SLEEP,
        .thread_sleep_time = 1,
        .thread_priority = 5,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {file_item->width, file_item->channels, file_item->sample_rate},
        },
        .out_data_channels[0] = {
            .data_format = {file_item->width, file_item->channels, file_item->sample_rate},
        },
    };

    /* input channel 0 */
    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_ENCODE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_BT};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));

#ifdef MEM_ALLOCATE_STATICAL
    printk("error: not support statical mem\n");
#else
    uint32_t buf_size = media_player_get_memory_size(MEDIA_PLAYER_VERIFY, MEM_FOR_VERIFY_INDATA);
    uint32_t mem_id = media_player_get_memory_id(MEDIA_PLAYER_VERIFY, MEM_FOR_VERIFY_INDATA);
    func_node.in_data_channels[0].data_buf = (struct acts_ringbuf *)media_player_create_ringbuffer(player_handle, pipeline, buf_size, mem_id);
    func_node.in_data_channels[0].data_buf_size = buf_size;
    ctx->indata_pool = func_node.in_data_channels[0].data_buf;
    printk("verify indata ringbuf:%p\n", ctx->indata_pool);
#endif

    /* output channel 0 */
    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_ENCODE, 0, 0, pipeline, DSP_FUNC_NONE, 0, DATA_CH_CONNECT_TO_MONITOR};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    _al_verify_create_dump_channel(ctx, &func_node);

    return media_player_layout_pipeline(player_handle, &func_node);
}


int al_verify_layout_pipeline(void *player_handle, verify_file_item_t *file_item)
{
    al_verify_context_t *ctx = (al_verify_context_t *)g_ctx.current_test_context;
    
    dsp_pipeline_param_t pipeline_param[AL_VERIFY_PIPELINE_NUM] = {
        {.pipeline_id=PIPELINE_AL_VERIFY, .run_core=AL_VERIFY_PLAY_PIPELINE_RUN_CORE},
    };

    for (int i = 0; i < AL_VERIFY_PIPELINE_NUM; i++) {
        printk("layout pipe:%d,%d\n", pipeline_param[i].pipeline_id, pipeline_param[i].run_core);
        if (media_player_create_pipeline(player_handle, &pipeline_param[i]) < 0) {
            printk("create pipeline fail <%d>\n", pipeline_param[i].pipeline_id);
            return -1;
        }
    }

    if (ctx->test_mode == VERIFY_DECODE_MODE)
        al_verify_layout_decode_node(player_handle, PIPELINE_AL_VERIFY, file_item);

    if (ctx->test_mode == VERIFY_ENCODE_MODE)
        al_verify_layout_encode_node(player_handle, PIPELINE_AL_VERIFY, file_item);

    return 0;
}

int al_verify_destroy_pipeline(void *player_handle)
{
    uint32_t mem_id;

    mem_id = media_player_get_memory_id(MEDIA_PLAYER_VERIFY, MEM_FOR_VERIFY_INDATA);
    media_player_destroy_ringbuffer(player_handle, PIPELINE_AL_VERIFY, mem_id);
    media_player_delete_pipeline(player_handle, PIPELINE_AL_VERIFY);
    
    return 0;
}

