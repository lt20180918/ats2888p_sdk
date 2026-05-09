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
#include "algorithm_verify_main.h"
#include "file_stream.h"
#include "media_player.h"
#include "media_player_mem.h"
#include "algorithm_verify_layout.h"
#include "func_decode.h"
#include "func_encode.h"

#if 0
verify_file_item_t verify_file_table[] = {
    {"input1.bin",  "output1.bin",  32, 2, 48, 0, 0, 0},
    {"input2.bin",  "output2.bin",  32, 2, 48, 0, 0, 0},
    {"input3.bin",  "output3.bin",  32, 2, 48, 0, 0, 0},
    {"input4.bin",  "output4.bin",  32, 2, 48, 0, 0, 0},
    {"input5.bin",  "output5.bin",  32, 2, 48, 0, 0, 0},
    {"input6.bin",  "output6.bin",  32, 2, 48, 0, 0, 0},
    {"input7.bin",  "output7.bin",  32, 2, 48, 0, 0, 0},
    {"input8.bin",  "output8.bin",  32, 2, 48, 0, 0, 0},
    {"input9.bin",  "output9.bin",  32, 2, 48, 0, 0, 0},
    {"input10.bin", "output10.bin", 32, 2, 48, 0, 0, 0},
};
#else
verify_file_item_t verify_file_table[] = {
    {"input1.bin",  "output1.bin",  32, 2, 48, 0, 0, 0},
};
#endif


extern void disk_mount(void);
extern const char *disk_get_mount_point(void);

int verify_set_decode_param(void *player_handle, user_decode_param_t *param)
{
    dsp_config_cmd_t cmd;
    cmd.func_cmd = DEC_CMD_SET_DECODE_PARAMS;
    cmd.pipeline_id = PIPELINE_AL_VERIFY;
    cmd.func_id = DSP_FUNC_DECODE;
    cmd.func_instance_id = 0;
    cmd.payload_size = sizeof(user_decode_param_t);
    memcpy(cmd.payload, param, sizeof(user_decode_param_t));
    return media_player_config_pipeline(player_handle, &cmd);
}

int verify_set_encode_param(void *player_handle, user_encode_param_t *param)
{
    dsp_config_cmd_t cmd;
    cmd.func_cmd = ENC_CMD_SET_ENCODE_PARAMS;
    cmd.pipeline_id = PIPELINE_AL_VERIFY;
    cmd.func_id = DSP_FUNC_ENCODE;
    cmd.func_instance_id = 0;
    cmd.payload_size = sizeof(user_encode_param_t);
    memcpy(cmd.payload, param, sizeof(user_encode_param_t));
    return media_player_config_pipeline(player_handle, &cmd);
}

//inout_flag = 1 is input file, inout_flag = 2 is output file
int verify_open_card_file(al_verify_context_t *ctx, const char *file_name, int inout_flag)
{
    int ret;
	char path[64] = {0};
	struct fs_file_t *fs_file;

    snprintk(path, sizeof(path), "%s/%s", disk_get_mount_point(), file_name);
    printk("open card file:%s\n", path);

    if (inout_flag == 1) {
        if (ctx->need_parser_flag) {
            ctx->indata_stream = file_stream_create((void*)path);
            if (ctx->indata_stream == NULL)
                return -1;
                
            if (stream_open(ctx->indata_stream, MODE_IN_OUT) < 0)
                return -1;
        } else {
            fs_file = &ctx->in_file;
            fs_file_t_init(fs_file);
            ret = fs_open(fs_file, path, FS_O_READ);
            if (ret < 0)
                return -1;

            fs_seek(fs_file, 0, FS_SEEK_END);
            ctx->in_file_size = fs_tell(fs_file);
            printk("file size:%d\n", ctx->in_file_size);
            fs_seek(fs_file, 0, FS_SEEK_SET);
        }
    } else if (inout_flag == 2) {
        fs_file = &ctx->out_file;
        fs_file_t_init(fs_file);
        fs_unlink(path);
        ret = fs_open(fs_file, path, FS_O_WRITE | FS_O_CREATE);
        if (ret < 0)
            return -1;
    } else {
        printk("inout flag error\n");
        return -1;
    }

    return 0;
}

//inout_flag = 1 is input file, inout_flag = 2 is output file
int verify_close_card_file(al_verify_context_t *ctx, int inout_flag)
{
    printk("close card file:%d\n", inout_flag);

    if (inout_flag == 1) {
        if (ctx->need_parser_flag) {
            if (ctx->indata_stream) {
                stream_close(ctx->indata_stream);
                stream_destroy(ctx->indata_stream);
            }
        } else {
            fs_close(&ctx->in_file);
        }
    } else if (inout_flag == 2){
        fs_close(&ctx->out_file);
    } else {
        printk("inout flag error\n");
        return -1;
    }

    return 0;
}


int verify_check_stream_status(al_verify_context_t *ctx)
{
    if (ctx->indata_finish_flag) {
        uint32_t outdata_length = acts_ringbuf_length(ctx->outdata_pool);
        if (outdata_length == ctx->prev_length) {
            ctx->check_count ++;
        } else {
            ctx->check_count = 0;
            ctx->prev_length = outdata_length;
        }

        //last frame
        if (ctx->check_count > 100) {
            ctx->check_count = 0;
            if (outdata_length > 0) {
                acts_ringbuf_get(ctx->outdata_pool, ctx->outdata_buf, outdata_length);  
                fs_write(&ctx->out_file, (void *)ctx->outdata_buf, outdata_length);
            }

            ctx->indata_finish_flag = 0;
            
            return -1;
        }
    }
    
    return 0;
}


int verify_fill_input_stream(al_verify_context_t *ctx)
{
    int ret;
    uint32_t real_len;
    
    if (ctx->outdata_type != DATA_TYPE_CARD)
        return 0;

    if (ctx->indata_finish_flag)
        return 0;

    int space_len = acts_ringbuf_space(ctx->indata_pool);

    real_len = ctx->indata_buf_size;
    if (space_len >= ctx->indata_buf_size) {
    	ret = fs_read(&ctx->in_file, ctx->indata_buf, ctx->indata_buf_size);
        if (ret != ctx->indata_buf_size) {
            printk("read finish: %d != %u\n", ret, ctx->indata_buf_size);
#if 1
            ctx->indata_finish_flag = 1;
            real_len = ret;
#else
            fs_seek(&ctx->in_file, 0, FS_SEEK_SET);
            fs_read(&ctx->in_file, ctx->indata_buf, ctx->indata_buf_size);
            acts_ringbuf_drop_all(ctx->indata_pool);
#endif
        }
        
        acts_ringbuf_put(ctx->indata_pool, ctx->indata_buf, real_len);

        printk("fill inbuf:%d,%d\n", real_len, acts_ringbuf_length(ctx->indata_pool));
    }

    return 0;
}

int verify_dump_output_stream(al_verify_context_t *ctx)
{
    if (ctx->outdata_type != DATA_TYPE_CARD)
        return 0;

    printk("out pool:%x, %d\n", (uint32_t)ctx->outdata_pool, acts_ringbuf_length(ctx->outdata_pool));
    if (acts_ringbuf_length(ctx->outdata_pool) >= ctx->outdata_buf_size) {
        uint32_t t1 = 0, t2 = 0;
    
        if ((TEMP_BUF_MAX_SIZE - g_temp_buf_length) < ctx->outdata_buf_size) {
            t1 = (uint32_t)k_uptime_get_32();
            fs_write(&ctx->out_file, (void *)g_temp_buf, g_temp_buf_length);
            t2 = (uint32_t)k_uptime_get_32();
            printk("dump real:%d, %d\n", g_temp_buf_length, t2 - t1);
            g_temp_buf_length = 0;
        }
    
        acts_ringbuf_get(ctx->outdata_pool, ctx->outdata_buf, ctx->outdata_buf_size);  
         
        if ((TEMP_BUF_MAX_SIZE - g_temp_buf_length) >= ctx->outdata_buf_size) {
            memcpy(&g_temp_buf[g_temp_buf_length], ctx->outdata_buf, ctx->outdata_buf_size);
            g_temp_buf_length += ctx->outdata_buf_size;
        } else {
            printk("write card error\n");
        }
    }    

    return 0;
}

int verify_config_init(al_verify_context_t *ctx)
{
    ctx->stream_type = DSP_FORMAT_AAC;
    ctx->test_mode = VERIFY_DECODE_MODE;
    
    ctx->player_type = MEDIA_PLAYER_VERIFY;
    ctx->indata_type = DATA_TYPE_CARD;
    ctx->outdata_type = DATA_TYPE_CARD;
    ctx->test_count = 1;
    ctx->test_loop_enable = 0;
    
	ctx->indata_buf_size = 2048;
    if ((ctx->stream_type == DSP_FORMAT_CVSD) || (ctx->stream_type == DSP_FORMAT_MSBC))
        ctx->indata_buf_size = 60;
        
    ctx->indata_buf = mem_malloc(ctx->indata_buf_size);
    if (!ctx->indata_buf) {
        printk("malloc in buf failed:%d\n", ctx->indata_buf_size);
        return -1;
    }

	ctx->outdata_buf_size = 2048;
    if ((ctx->stream_type == DSP_FORMAT_CVSD) || (ctx->stream_type == DSP_FORMAT_MSBC))
        ctx->outdata_buf_size = 1024;

    ctx->outdata_buf = mem_malloc(ctx->outdata_buf_size);
    if (!ctx->outdata_buf) {
        printk("malloc out buf failed:%d\n", ctx->outdata_buf_size);
        return -1;
    }

    if ((ctx->stream_type == DSP_FORMAT_M4A) || (ctx->stream_type == DSP_FORMAT_MP3)) {
        ctx->need_parser_flag = 1;
    }

    return 0;
}

int verify_config_exit(al_verify_context_t *ctx)
{
    if (ctx->indata_buf) {
        mem_free(ctx->indata_buf);
        ctx->indata_buf = NULL;
    }

    if (ctx->outdata_buf) {
        mem_free(ctx->outdata_buf);
        ctx->outdata_buf = NULL;
    }

    return 0;
}

int al_verify_test_main(dsp_app_context_t *app_ctx)
{
    al_verify_context_t *ctx = NULL;
    
    printk("al verify test start\n");
    
    if (!app_ctx->current_test_context) {
        app_ctx->current_test_context = mem_malloc(sizeof(al_verify_context_t));
        if (!app_ctx->current_test_context) {
            printk("malloc error\n");
            return -1;
        }
    }

    ctx = (al_verify_context_t *)app_ctx->current_test_context;
    if (verify_config_init(ctx) < 0) {
        printk("verify config failed\n");
        return -1;
    }

    if ((ctx->indata_type == DATA_TYPE_CARD) ||
        (ctx->outdata_type == DATA_TYPE_CARD)) {
        disk_mount();
    }

    uint32_t file_num =  (sizeof(verify_file_table) / sizeof(verify_file_table[0]));
    printk("verify file num:%d\n", file_num);

    int test_count = 0;
    while (test_count < ctx->test_count) {

        test_count ++;
        if (ctx->test_loop_enable) {
            test_count = 0;
        }

        for (int i = 0; i < file_num; i++) {
            verify_file_item_t *file_item;
            file_item = &verify_file_table[i];

            printk("start test file[%d]:%s\n", i, file_item->input_file);

            if (ctx->indata_type == DATA_TYPE_CARD) {
                if (verify_open_card_file(ctx, file_item->input_file, 1) < 0)
                    return -1;
            }

            if (ctx->outdata_type == DATA_TYPE_CARD) {
                if (verify_open_card_file(ctx, file_item->output_file, 2) < 0)
                    return -1;
            }

            player_param_t player_param;
            player_param.dsp_core = AL_VERIFY_PLAYER_RUN_CORE;

            ctx->player_handle = media_player_open(ctx->player_type, &player_param);
            if (!ctx->player_handle)
                return -1;

            if (ctx->need_parser_flag) {
                player_parser_param_t parser_param;
                parser_param.id = PARSER_ID_LOCAL_MUSIC;
                parser_param.stream_type = ctx->stream_type;
                parser_param.indata_stream = ctx->indata_stream;
                parser_param.outdata_pool = ctx->outdata_pool;
                if (media_player_create_parser(ctx->player_handle, &parser_param, &ctx->parser_info) < 0) {
                    printk("create parser failed\n");
                    media_player_destroy_parser(ctx->player_handle, PARSER_ID_LOCAL_MUSIC);
                    return -1;
                }

                file_item->channels = ctx->parser_info.channels;
                file_item->sample_rate = ctx->parser_info.sample_rate;
                printk("update audio format:%d, %d\n", ctx->parser_info.channels, ctx->parser_info.sample_rate);
            }

            al_verify_layout_pipeline(ctx->player_handle, file_item);

            if (ctx->test_mode == VERIFY_DECODE_MODE) {
                user_decode_param_t decode_param;
                decode_param.test_value = 88;
                verify_set_decode_param(ctx->player_handle, &decode_param);
            }

            if (ctx->test_mode == VERIFY_ENCODE_MODE) {
                user_encode_param_t encode_param;
                encode_param.test_value = 66;
                verify_set_encode_param(ctx->player_handle, &encode_param);
            }
                
            media_player_play(ctx->player_handle);

            while (1) {
                if (verify_check_stream_status(ctx) < 0) {
                    printk("stop test file[%d]\n", i);
                    break;
                }

                if (verify_fill_input_stream(ctx) < 0)
                    printk("fill error\n");

                if (verify_dump_output_stream(ctx) < 0)
                    printk("dump error\n");
                
                k_busy_wait(100);
            }

            if (ctx->indata_type == DATA_TYPE_CARD) {
                verify_close_card_file(ctx, 1);
            }
            
            if (ctx->indata_type == DATA_TYPE_CARD) {
                verify_close_card_file(ctx, 2);
            }


            if (ctx->player_handle) {
                media_player_stop(ctx->player_handle);
                al_verify_destroy_pipeline(ctx->player_handle); 
                if (ctx->need_parser_flag)
                    media_player_destroy_parser(ctx->player_handle, PARSER_ID_LOCAL_MUSIC);
                media_player_close(ctx->player_handle);
                ctx->player_handle = NULL;
            }
        }
    }

    verify_config_exit(ctx);
    if (app_ctx->current_test_context) {
        mem_free(app_ctx->current_test_context);
        app_ctx->current_test_context = NULL;
    }

    printk("al verify test end\n");
    
    return 0;
}

