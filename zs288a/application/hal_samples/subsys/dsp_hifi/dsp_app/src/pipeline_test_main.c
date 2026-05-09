/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/types.h>
#include <zephyr/sys/util.h>
#include <zephyr/kernel.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <dsp_hal.h>
#include "ipc.h"
#include "acts_ringbuf.h"
#include <sdfs.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/fs/fs.h>
#include "media_player.h"
#include "media_player_mem.h"
#include "pipeline_test_main.h"

static int layout_postprocess_node(dsp_app_context_t *ctx, void *player_handle, uint32_t pipeline, uint32_t positon_id)
{    
    dsp_func_param_t func_node = {
        .frame_size = 128,
        .func_id = DSP_FUNC_POST_PROCESS,
        .pipeline_id = pipeline,
        .stream_format = DSP_FORMAT_PCM,
        .thread_pos = 0,
        .thread_type = THREAD_TYPE_TIMER,
        .thread_sleep_time = 7,
        .thread_priority = 4,
        .thread_stack_size = 2048,
        .in_channel_count = 1,
        .out_channel_count = 1,
        .in_data_channels[0] = {
            .data_format = {32, 2, 48},
        },
        .out_data_channels[0] = {
            .data_format = {32, 2, 48},
        },
    };


    dsp_channel_connect_t in_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 0, pipeline, DSP_FUNC_DECODE, 0};
    memcpy(&func_node.in_data_channels[0].data_connect, &in_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.in_data_channels[0].data_buf = NULL;
    func_node.in_data_channels[0].data_buf_size = 2 * 1024;

    dsp_channel_connect_t out_data0_connect = 
        {pipeline, DSP_FUNC_POST_PROCESS, 0, pipeline, DSP_FUNC_AUDIO_PLAYBACK, 0};
    memcpy(&func_node.out_data_channels[0].data_connect, &out_data0_connect, sizeof(dsp_channel_connect_t));
    func_node.out_data_channels[0].data_buf = NULL;
    func_node.out_data_channels[0].data_buf_size = 2 * 1024;

    return media_player_layout_pipeline(player_handle, &func_node);
}

int pipeline_test_main(dsp_app_context_t *ctx)
{
    printk("pipeline_test_main enter\n");

    void *player_handle;
    player_param_t player_param;

    player_param.dsp_core = RUN_CORE_DSPHP;
    player_handle = media_player_open(ctx->player_type, &player_param);
    if (!player_handle) {
        printk("player open failed\n");
        return -1;
    }

    dsp_pipeline_param_t pipeline_param[1] = {
        {.pipeline_id=PIPELINE_BTMUSIC_PLAY, .run_core=RUN_CORE_DSPHP},
    };

    if (media_player_create_pipeline(player_handle, &pipeline_param[0]) < 0) {
        printk("create pipeline fail <%d>\n", pipeline_param[0].pipeline_id);
        return -1;
    }

    layout_postprocess_node(ctx, player_handle, PIPELINE_BTMUSIC_PLAY, 0);
    media_player_play(player_handle);

    uint32_t t1 = (uint32_t)k_uptime_get_32();
    while (1) {
        if (((uint32_t)k_uptime_get_32() - t1) > 20000) {
            printk("stop test\n");
            break;
        }

        k_msleep(1);
    }
    
    media_player_stop(player_handle);
    media_player_delete_pipeline(player_handle, PIPELINE_BTMUSIC_PLAY);
    media_player_close(player_handle);
    
    printk("media_test_main exit\n");

    return 0;
}

