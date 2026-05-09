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
#include "media_test_main.h"
#include "media_player.h"
#include "media_player_mem.h"
#include "media_test_btcall_layout.h"
#include "media_test_btmusic_layout.h"


sdfs_handle_t sdfs_input_handle;
card_handle_t card_input_handle;
card_handle_t card_output_handle;

extern void disk_mount(void);
extern const char *disk_get_mount_point(void);

int open_sdfs_file(dsp_app_context_t *ctx, const char *file_name, int input_flag)
{
    sdfs_handle_t *handle = &sdfs_input_handle;
    
    if (sd_fmap(file_name, (void **)&handle->file_ptr, (int *)&handle->file_size)) {
        printk("open file fail:%s\n", file_name);
        return -1;
    }

    printk("open sd file:%s,%d\n", file_name, handle->file_size);

    handle->read_buf_size = 512;
    handle->read_buf = mem_malloc(handle->read_buf_size);
    if (!handle->read_buf) {
        printk("mallco read buf failed\n");
        return -1;
    }
    
    struct acts_ringbuf *in_buf_ringbuf;
    if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
        in_buf_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTMUSIC, MEM_FOR_BT_INPUT_RINGBUF);
    } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
        in_buf_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INPUT_RINGBUF);
    } else {
        printk("not support player:%d\n", ctx->player_type);
        return -1;
    }
    handle->in_buf = in_buf_ringbuf;
    handle->read_finish_flag = 0;
    handle->read_offset = 0;

    ctx->sdfs_in_file = (void *)handle;

    return 0;
} 

int close_sdfs_file(dsp_app_context_t *ctx, int input_flag)
{
    sdfs_handle_t *handle = (sdfs_handle_t *)ctx->sdfs_in_file;
    
    if (handle->read_buf)
        mem_free(handle->read_buf);

    return 0;
}


int open_card_file(dsp_app_context_t *ctx, const char *file_name, int input_flag)
{
    int ret;
	char path[64] = {0};
	card_handle_t *handle;

	if (input_flag == 1) {
        handle = &card_input_handle;
	} else {
        handle = &card_output_handle;
        if (!ctx->dump_node_enable)
            return 0;
	}

	memset(handle, 0, sizeof(card_handle_t));

    snprintk(path, sizeof(path), "%s/%s", disk_get_mount_point(), file_name);
    printk("open card file:%s\n", path);

	fs_file_t_init(&(handle->file));

	if (input_flag == 1) {
	    ret = fs_open(&(handle->file), path, FS_O_READ);
	} else {
        ret = fs_open(&(handle->file), path, FS_O_WRITE | FS_O_CREATE);
	}
    
    if (ret < 0) {
        printk("open file fail: %s:%d", path, ret);
        return -1;
    }

    if (input_flag == 1) {
    	fs_seek(&(handle->file), 0, FS_SEEK_END);
    	handle->file_size = fs_tell(&(handle->file));
    	printk("file size:%d\n", handle->file_size);
    	fs_seek(&(handle->file), 0, FS_SEEK_SET);
    	
    	handle->read_buf_size = 2048;
        if (ctx->player_type == MEDIA_PLAYER_BTCALL)
            handle->read_buf_size = 60;
            
        handle->read_buf = mem_malloc(handle->read_buf_size);
        if (handle->read_buf == NULL) {
            printk("malloc read buf failed\n");
            return -1;
        }

#ifdef MEM_ALLOCATE_STATICAL
        struct acts_ringbuf *in_buf_ringbuf;
        if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
            in_buf_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTMUSIC, MEM_FOR_BT_INPUT_RINGBUF);
        } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
            in_buf_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_BT_INPUT_RINGBUF);
        } else {
            printk("not support player:%d\n", ctx->player_type);
            return -1;
        }
        handle->in_buf = in_buf_ringbuf;
#else
        handle->in_buf = NULL;
#endif
        
        handle->read_finish_flag = 0;
        ctx->card_in_file = (void *)handle;
    } else {
        if (ctx->player_type == MEDIA_PLAYER_BTCALL)
            handle->write_buf_size = 1024;
        else if (ctx->player_type == MEDIA_PLAYER_BTMUSIC)
            handle->write_buf_size = 2048;
        handle->write_buf = mem_malloc(handle->write_buf_size);
        if (handle->write_buf == NULL) {
            printk("malloc write buf failed\n");
            return -1;
        }

#ifdef MEM_ALLOCATE_STATICAL
        struct acts_ringbuf *monitor_ringbuf;
        if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
            monitor_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTMUSIC, MEM_FOR_MONITOR_RINGBUF);
        } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
            monitor_ringbuf = (struct acts_ringbuf *)media_player_get_memory(MEDIA_PLAYER_BTCALL, MEM_FOR_MONITOR_RINGBUF);
        } else {
            printk("not support player:%d\n", ctx->player_type);
            return -1;
        } 
        handle->out_buf = monitor_ringbuf;
#else
        handle->out_buf = NULL;
#endif
        handle->read_finish_flag = 0;
        ctx->card_out_file = (void *)handle;
    }

    return 0;
}

int close_card_file(dsp_app_context_t *ctx, int input_flag)
{
    card_handle_t *handle;

    printk("close card file\n");
    
    if (input_flag == 1) {
        handle = (card_handle_t *)ctx->card_in_file;
    
        if (handle->read_buf)
            mem_free(handle->read_buf);
        handle->read_buf = NULL;
        
        fs_close(&handle->file);
    } else {
        if (!ctx->dump_node_enable)
            return 0;
    
        handle = (card_handle_t *)ctx->card_out_file;
        if (handle->write_buf)
            mem_free(handle->write_buf);
        handle->write_buf = NULL;

        fs_close(&handle->file);
    }

    return 0;
}

int app_layout_pipeline(dsp_app_context_t *ctx)
{
    if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
        if (btmusic_layout_pipeline(ctx->player_handle) < 0) {
            printk("layout btmusic fail\n");
            return -1;
        }
    } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
        if (btcall_layout_pipeline(ctx->player_handle) < 0) {
            printk("layout btcall fail\n");
            return -1;
        }
    } 

#ifndef MEM_ALLOCATE_STATICAL
    if (ctx->data_type_input == DATA_TYPE_CARD) {
        card_handle_t *in_handle = (card_handle_t *)ctx->card_in_file;
        //printk("FGR check :%p\n", ctx->card_in_file);
        if (in_handle) {
            in_handle->in_buf = ctx->bt_in_buf;
            in_handle->out_buf2 = ctx->bt_out_buf;
        }
            
        card_handle_t *out_handle = (card_handle_t *)ctx->card_out_file;
        if (out_handle) {
            out_handle->out_buf = ctx->dump_buf;
        }

        //printk("FGR ringbuf:%p,%p,%p,%p,%p\n", ctx->bt_in_buf, in_handle->in_buf, out_handle->out_buf, ctx->bt_out_buf, out_handle->out_buf2);
            
    } else if (ctx->data_type_input == DATA_TYPE_SDFS) {
        sdfs_handle_t *handle;
        handle = (sdfs_handle_t *)ctx->sdfs_in_file;
        if (handle)
            handle->in_buf = ctx->bt_in_buf;
    }
#endif

    return 0;
}

int check_stream_is_playing(dsp_app_context_t *ctx)
{
    struct acts_ringbuf *in_buf = NULL;
    int frame_size = 0;
    static int empty_count = 0;
    
    if (ctx->data_type_input == DATA_TYPE_CARD) {
        card_handle_t *file = (card_handle_t *)ctx->card_in_file;
        in_buf = file->in_buf;
        frame_size = file->read_buf_size;
    } else if (ctx->data_type_input == DATA_TYPE_SDFS) {
        sdfs_handle_t *file = (sdfs_handle_t *)ctx->sdfs_in_file;
        in_buf = file->in_buf;
        frame_size = file->read_buf_size;
    }

    int data_len = acts_ringbuf_length(in_buf);
    if (data_len < frame_size) {
        empty_count ++;
        if (empty_count > 100) {
            empty_count = 0;
            printk("stop play:%d\n", frame_size);
            if (ctx->player_type == MEDIA_PLAYER_BTCALL)
                return 0;
            else
                return -1;
        }
    } else {
        empty_count = 0;
    }

    return 0;
}


int fill_input_stream(dsp_app_context_t *ctx)
{
    if (ctx->data_type_input == DATA_TYPE_CARD) {
        int ret;
        card_handle_t *file = (card_handle_t *)ctx->card_in_file;
        if (file->read_finish_flag)
            return 0;

        int space_len = acts_ringbuf_space(file->in_buf);

        if (space_len >= file->read_buf_size) {
        	ret = fs_read(&file->file, file->read_buf, file->read_buf_size);
            if (ret != file->read_buf_size) {
                printk("read finish: %d != %u\n", ret, file->read_buf_size);
                //file->read_finish_flag = 1;
                //return 0;
                fs_seek(&(file->file), 0, FS_SEEK_SET);
                fs_read(&file->file, file->read_buf, file->read_buf_size);
                acts_ringbuf_drop_all(file->in_buf);
            }
            
            acts_ringbuf_put(file->in_buf, file->read_buf, file->read_buf_size);

            printk("fill inbuf:%d,%d\n", file->read_buf_size, acts_ringbuf_length(file->in_buf));
        }
    } else if (ctx->data_type_input == DATA_TYPE_SDFS) {
        sdfs_handle_t *file = (sdfs_handle_t *)ctx->sdfs_in_file;
        if (file->read_finish_flag)
            return 0;
            
        int space_len = acts_ringbuf_space(file->in_buf);
        
        if (space_len >= file->read_buf_size) {
            if ((file->file_size - file->read_offset) < file->read_buf_size) {
                printk("read finish\n");
                file->read_finish_flag = 1;
                return -1;
            }

            char *src_ptr = (char *)file->file_ptr + file->read_offset;
            memcpy(file->read_buf, src_ptr, file->read_buf_size);
            file->read_offset += file->read_buf_size;
            acts_ringbuf_put(file->in_buf, file->read_buf, file->read_buf_size);

            printk("fill inbuf:%d,%d\n", file->read_buf_size, acts_ringbuf_length(file->in_buf));
        }
    }

    return 0;
}

int dump_output_stream(dsp_app_context_t *ctx)
{
    if (ctx->data_type_output != DATA_TYPE_CARD) //暂时只支持卡
        return 0;

    if (!ctx->dump_node_enable)
        return 0;


    card_handle_t *file = (card_handle_t *)ctx->card_out_file;

#if 0
    printk("dump outbuf:%p, %p,%p,%p\n", 
        (void *)ctx->card_out_file, 
        (void *)file->out_buf, 
        (void *)file->out_buf->cpu_ptr, 
        (void *)file->in_buf->dsp_ptr);
#endif

#if 0
    if (acts_ringbuf_length(file->out_buf) >= file->write_buf_size) {
        acts_ringbuf_get(file->out_buf, file->write_buf, file->write_buf_size);
        uint32_t t1 = (uint32_t)k_uptime_get_32();
        fs_write(&file->file, (void *)file->write_buf, file->write_buf_size);
        uint32_t t2 = (uint32_t)k_uptime_get_32();
        printk("write card:%d, %d\n", t2 - t1, acts_ringbuf_length(file->out_buf));
    }
#else
    if (acts_ringbuf_length(file->out_buf) >= file->write_buf_size) {
        uint32_t t1 = 0, t2 = 0;
    
        //缓冲池空间不足，先写卡
        if ((TEMP_BUF_MAX_SIZE - g_temp_buf_length) < file->write_buf_size) {
            printk("write real:%d\n", g_temp_buf_length);
            t1 = (uint32_t)k_uptime_get_32();
            fs_write(&file->file, (void *)g_temp_buf, g_temp_buf_length);
            t2 = (uint32_t)k_uptime_get_32();
            g_temp_buf_length = 0;
        }
    
        acts_ringbuf_get(file->out_buf, file->write_buf, file->write_buf_size);  
         
        if ((TEMP_BUF_MAX_SIZE - g_temp_buf_length) >= file->write_buf_size) {
            memcpy(&g_temp_buf[g_temp_buf_length], file->write_buf, file->write_buf_size);
            g_temp_buf_length += file->write_buf_size;
        } else {
            printk("write card error\n");
        }
 
        printk("write card:%d, %d, %d\n", t2 - t1, acts_ringbuf_length(file->out_buf), g_temp_buf_length);
    }
#endif
    

    return 0;
}


int read_output_stream(dsp_app_context_t *ctx)
{
    if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
        if (ctx->bt_out_buf) {
            if (acts_ringbuf_length(ctx->bt_out_buf) >= 60)
            acts_ringbuf_drop(ctx->bt_out_buf, 60);
        }
    }

    return 0;
}

int media_test_main(dsp_app_context_t *ctx)
{
    printk("media_test_main enter\n");

    if ((ctx->data_type_input == DATA_TYPE_CARD) || 
        (ctx->data_type_output == DATA_TYPE_CARD)) {
        disk_mount();
    }

    int test_count = 0;
    while (test_count < ctx->test_count) {
        test_count ++;
        if (ctx->test_loop_enable) {
            test_count = 0;
        }

        if (ctx->data_type_input == DATA_TYPE_CARD) {
            if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
                open_card_file(ctx, "aac.bin", 1);
            } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
                open_card_file(ctx, "cvsd.bin", 1);
            }
        } else if (ctx->data_type_input == DATA_TYPE_SDFS) {
            if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
                open_sdfs_file(ctx, "aac.bin", 1);
            } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
                open_sdfs_file(ctx, "cvsd.bin", 1);
            }
        }

        if (ctx->data_type_output == DATA_TYPE_CARD) {
            open_card_file(ctx, "dump.bin", 0);
        }

        player_param_t player_param;
        if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
            player_param.dsp_core = BTMUSIC_PLAYER_RUN_CORE;
        } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
            player_param.dsp_core = BTCALL_PLAYER_RUN_CORE;
        }

        ctx->player_handle = media_player_open(ctx->player_type, &player_param);
        if (!ctx->player_handle)
            return -1;

        app_layout_pipeline(ctx);
            
        media_player_play(ctx->player_handle);

        uint32_t t1 = (uint32_t)k_uptime_get_32();

        while (1) {
            if (((uint32_t)k_uptime_get_32() - t1) > 10000) {
                printk("stop test\n");
                break;
            }
  
            if (check_stream_is_playing(ctx) < 0)
                break;

            if (fill_input_stream(ctx) < 0)
                printk("fill error\n");

            if (dump_output_stream(ctx) < 0)
                printk("dump error\n");

            if (read_output_stream(ctx) < 0)
                printk("read error\n");
            
            k_busy_wait(100);
        }

        if (ctx->data_type_input == DATA_TYPE_CARD) {
            close_card_file(ctx, 1);
            ctx->card_in_file = NULL;
        } else if (ctx->data_type_input == DATA_TYPE_SDFS) {
            close_sdfs_file(ctx, 1);
            ctx->sdfs_in_file = NULL;
        }

        if (ctx->data_type_output == DATA_TYPE_CARD) {
            close_card_file(ctx, 0);
            ctx->card_out_file = NULL;
        }

        if (ctx->player_handle) {
            media_player_stop(ctx->player_handle);
            if (ctx->player_type == MEDIA_PLAYER_BTMUSIC) {
                if (btmusic_destroy_pipeline(ctx->player_handle) < 0)
                    return -1;
            } else if (ctx->player_type == MEDIA_PLAYER_BTCALL) {
                if (btcall_destroy_pipeline(ctx->player_handle) < 0)
                    return -1;
            } 
#if 1
            while (1) {
                k_msleep(2000);
                printk("wait boot\n");
            }
#endif            
            media_player_close(ctx->player_handle);
            ctx->player_handle = NULL;
        }
    }

    printk("media_test_main exit\n");

    return 0;
}

