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
#include "dsp_app.h"
#include "media_test_main.h"
#include "audio_test_main.h"
#include "pipeline_test_main.h"
#include "algorithm_verify_main.h"

dsp_app_context_t g_ctx;

uint8_t g_temp_buf[TEMP_BUF_MAX_SIZE] __attribute__((aligned(4)));
uint32_t g_temp_buf_length = 0;

void dsp_app_config_init(dsp_app_context_t *ctx)
{
    ctx->test_mode = MEDIA_TEST_MODE;
    ctx->data_type_input = DATA_TYPE_CARD;
    ctx->data_type_output = DATA_TYPE_CARD;
    ctx->player_type = MEDIA_PLAYER_BTMUSIC;

    ctx->test_count = 10;
    ctx->test_loop_enable = 0;

    ctx->dump_node_enable = 0;
    ctx->dump_node = DUMP_PLAYBACK_OUT;

    printk("test mode:%d, data type:%d_%d, test count:%d_%d, dump:%d_%d\n", 
        ctx->test_mode, ctx->data_type_input, ctx->data_type_output,
        ctx->test_count, ctx->test_loop_enable, 
        ctx->dump_node, ctx->dump_node_enable);
}


int main(void)
{
    dsp_app_context_t *ctx = &g_ctx;
    memset(ctx, 0, sizeof(dsp_app_context_t));
    
    printf("dsp app run\n");

    soc_pmu_set_vdd_voltage(1000);

    uint32_t jtag_reg = sys_read32(JTAG_CTL);
    jtag_reg |= ((1 << 11) | (3 << 8));//HP group3
    jtag_reg |= ((1 << 15) | (3 << 12));//LP group3
    sys_write32(jtag_reg, JTAG_CTL);

    dsp_app_config_init(ctx);

    switch (ctx->test_mode) {
    case MEDIA_TEST_MODE:
        media_test_main(ctx);
        break;
    case AUDIO_TEST_MODE:
        audio_test_main(ctx);
        break;
    case PIPELINE_TEST_MODE:
        pipeline_test_main(ctx);
        break;  
    case AL_VERIFY_TEST_MODE:
        al_verify_test_main(ctx);
    default:
        break;
    }

    printf("dsp app exit\n");
    
    return 0;
}

