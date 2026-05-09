#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/fs/fs.h>
#include <ff.h>
#include <types.h>
#include "dsp_test_inner.h"
#include <acts_ringbuf.h>
#include <ipc.h>

#undef mem_malloc
#undef mem_free
#define mem_malloc k_malloc
#define mem_free k_free

/**
 * @def MAX_PCM_DATA_IN_BUF_SIZE
 * @brief Internal working buffer size for partial data handling (512B = 2KB/4)
 * 
 * Codec algorithms may read data in chunks that don't perfectly align with
 * the buffer size. This smaller working buffer prevents write blocking when
 * the main buffer contains residual data.
 * 
 * Example scenario:
 * - Main buffer: 1024 bytes
 * - Algorithm reads: 1000 bytes
 * - Residual: 24 bytes remains
 * - Without this buffer: New writes might block due to insufficient contiguous space
 * - With this buffer: Residual data can be managed separately, ensuring write availability
 */
#define MAX_PCM_DATA_IN_BUF_SIZE (MAX_PCM_DATA_SIZE / 4)

#define INPUT_THREAD_STACK_SIZE 2048
#define OUTPUT_THREAD_STACK_SIZE 2048

struct data_process_info dsp_info;

struct k_sem input_sem[MAX_IN_CHANNELS];
struct k_sem output_sem[MAX_OUT_CHANNELS];

struct k_thread input_threads[MAX_IN_CHANNELS];
struct k_thread output_threads[MAX_OUT_CHANNELS];
struct k_thread dsp_thread;

K_THREAD_STACK_ARRAY_DEFINE(input_stack, MAX_IN_CHANNELS, INPUT_THREAD_STACK_SIZE);
K_THREAD_STACK_ARRAY_DEFINE(output_stack, MAX_OUT_CHANNELS, OUTPUT_THREAD_STACK_SIZE);

static char input_paths[MAX_IN_CHANNELS][64];
static char output_paths[MAX_OUT_CHANNELS][64];

static char input_config_flag[MAX_IN_CHANNELS];
static char output_config_flag[MAX_OUT_CHANNELS];

static char input_end_flag[MAX_IN_CHANNELS];
static char output_end_flag[MAX_OUT_CHANNELS];

void dsp_system_init(void)
{
    init_session_buffer();
}

// 配置输入通道
int configure_input_channel(dsp_input_config_param_t *param, const char *filename)
{
    int ret_val;
    struct fs_file_t file;

    if (param->ch >= MAX_IN_CHANNELS){
        return -EINVAL;
    }

    if (param->sample_bits == 0 || (param->sample_bits % 8 != 0)){
        return -EINVAL;
    }

    if (input_config_flag[param->ch]){
        printk("input channel %d config already\n", param->ch);
        return -EIO;
    }

    snprintk(input_paths[param->ch], sizeof(input_paths[param->ch]), "%s/%s", disk_get_mount_point(), filename);

    fs_file_t_init(&file);
    if (fs_open(&file, input_paths[param->ch], FS_O_READ) != 0) {
        printk("open failed: %s\n", input_paths[param->ch]);
        k_sleep(K_MSEC(10));
        return -EIO;
    }
    fs_close(&file);

    printk("input file %s open ok\n", input_paths[param->ch]);

    printk("config input channel %d: channels: %d file:%s, samplerate:%dHz, sample bits:%d \n", param->ch, param->channels, \
        filename, param->sample_rate, param->sample_bits);

    ret_val = mcu_set_input_config(param);

    if(ret_val == 0){
        input_config_flag[param->ch] = true;
    }else{
        input_config_flag[param->ch] = false;
    }

    return ret_val;
}

// 配置输出通道
int configure_output_channel(dsp_output_config_param_t *param, const char *filename)
{
    int ret_val;
    if (param->ch >= MAX_OUT_CHANNELS) {
        return -EINVAL;
    }

    if (output_config_flag[param->ch]){
        printk("output channel %d config already\n", param->ch);
        return -EIO;
    }

    // 保存文件路径
    snprintk(output_paths[param->ch], sizeof(output_paths[param->ch]), "%s/%s", disk_get_mount_point(), filename);

    printk("config output channel %d: channels: %d file:%s, samplerate:%dHz, sample bits:%d \n", param->ch, param->channels, \
        filename, param->sample_rate, param->sample_bits);

    ret_val = mcu_set_output_config(param);

    if(ret_val == 0){
        output_config_flag[param->ch] = true;
    }else{
        output_config_flag[param->ch] = false;
    }

    return ret_val;
}

void input_thread_func(void *ch_ptr, void *unused1, void *unused2)
{
    struct fs_file_t file;
    uint32_t cur_time;
    size_t free_space;
    size_t read_size;
    uint32_t file_size;
    uint32_t read_buf_size, read_total_size;
    int ret;
    uint8_t *buffer;
    uint8_t ch = (uint8_t)(uintptr_t)ch_ptr;
    dsp_data_process_handle_t *handle = dsp_get_data_process_handle();

    printk("input thread channel %d\n", ch);

    fs_file_t_init(&file);

    ret = fs_open(&file, input_paths[ch], FS_O_READ);
    if (ret) {
        printk("[ERR]open failed: %s %d\n", input_paths[ch], ret);
        return;
    }

    fs_seek(&file, 0, FS_SEEK_END);

    file_size = fs_tell(&file);

    fs_seek(&file, 0, FS_SEEK_SET);

    printk("input channel %d thread started\n", ch);

    read_total_size = 0;
    cur_time = k_uptime_get_32();

    buffer = mem_malloc(MAX_PCM_DATA_IN_BUF_SIZE);

    if(!buffer){
        printk("[ERR]input buffer malloc failed\n");
        return;
    }

    read_buf_size = MAX_PCM_DATA_IN_BUF_SIZE;

    while (read_total_size < file_size) {
        free_space = acts_ringbuf_space(handle->session_inbuf[ch]);

        if(free_space < read_buf_size){
            k_sleep(K_MSEC(2));
            continue;
        }

        memset(buffer, 0, read_buf_size);

        read_size = fs_read(&file, buffer, read_buf_size);

        read_total_size += read_size;

        acts_ringbuf_put(handle->session_inbuf[ch], buffer, read_size);

        if((k_uptime_get_32() - cur_time) > 5000){
            cur_time = k_uptime_get_32();
            printk("in channel %d: read %zu %zu bytes\n", ch, read_total_size, file_size);
        }
    }

    mem_free(buffer);
    fs_close(&file);
    printk("input file %s read end %d %d\n", input_paths[ch], read_total_size, file_size);
    input_end_flag[ch] = true;

    printk("input channel %d thread existed\n", ch);

}

void output_thread_func(void *ch_ptr, void *unused1, void *unused2)
{
    struct fs_file_t file;

    uint32_t data_size;
    uint32_t read_size;
    int ret;
    uint32_t write_buf_size, write_total_size;
    uint32_t end_count = 0;
    uint8_t ch = (uint8_t)(uintptr_t)ch_ptr;
    uint8_t *buffer;
    uint32_t cur_time;

    dsp_data_process_handle_t *handle = dsp_get_data_process_handle();

    fs_file_t_init(&file);
    ret = fs_open(&file, output_paths[ch], FS_O_CREATE | FS_O_WRITE);
    if (ret) {
        printk("[ERR]open failed: %s %d\n", output_paths[ch], ret);
        return;
    }

    buffer = mem_malloc(MAX_PCM_DATA_SIZE);

    if(!buffer){
        printk("[ERR]output buffer malloc failed\n");
        return;
    }

    printk("output thread channel %d started\n", ch);
    cur_time = k_uptime_get_32();
    write_total_size = 0;
    write_buf_size = MAX_PCM_DATA_SIZE;
    while (1) {
        data_size = acts_ringbuf_length(handle->session_outbuf[ch]);
        if (data_size == 0) {
            end_count++;

            if(end_count < 1000){
                k_sleep(K_MSEC(2));
                continue;
            }else{
                fs_close(&file);
                output_end_flag[ch] = true;
                printk("out channel %d thread exited\n", ch);
                break;
            }
        }else{
            end_count = 0;
        }

        //printk("read session out %p data %d\n", handle->session_outbuf[ch], data_size);

        if(data_size > write_buf_size){
            data_size = write_buf_size;
        }

        read_size = acts_ringbuf_get(handle->session_outbuf[ch], buffer, data_size);

        if(read_size){
            ret = fs_write(&file, buffer, read_size);

            if(ret < 0){
                printk("[ERR]write failed: %s %d\n", output_paths[ch], ret);
                break;
            }

            write_total_size += read_size;
            if((k_uptime_get_32() - cur_time) > 1000){
                cur_time = k_uptime_get_32();
                printk("out channel %d: write %u bytes to %s\n", ch, write_total_size, output_paths[ch]);
            }
        }
    }

    mem_free(buffer);
    printk("out channel %d: write %u bytes to %s\n", ch, write_total_size, output_paths[ch]);

}

void start_dsp_system(void)
{
    int ch;

    mcu_start_data_processing();

    for (ch = 0; ch < MAX_OUT_CHANNELS; ch++) {
        if (output_config_flag[ch]) {
            k_thread_create(&output_threads[ch],
                          output_stack[ch],
                          K_THREAD_STACK_SIZEOF(output_stack[ch]),
                          output_thread_func,
                          (void *)(uintptr_t)ch,
                          NULL, NULL,
                          7, 0, K_NO_WAIT);
        }
    }

    for (ch = 0; ch < MAX_IN_CHANNELS; ch++) {
        if (input_config_flag[ch]) {
            k_thread_create(&input_threads[ch],
                          input_stack[ch],
                          K_THREAD_STACK_SIZEOF(input_stack[ch]),
                          input_thread_func,
                          (void *)(uintptr_t)ch,
                          NULL, NULL,
                          7, 0, K_NO_WAIT);
        }
    }

    printk("dsp work threads started\n");
}

int check_dsp_system_end(void)
{
    int ch;

    for (ch = 0; ch < MAX_IN_CHANNELS; ch++) {
        if (input_config_flag[ch]) {
            if(!input_end_flag[ch]){
                return false;
            }
        }
    }

    for (ch = 0; ch < MAX_OUT_CHANNELS; ch++) {
        if (output_config_flag[ch]) {
            if(!output_end_flag[ch]){
                return false;
            }
        }
    }

    return true;
}

static void dsp_cmd_process(uint32_t cmd, uint8_t *param, uint32_t len, uint8_t from)
{
    char* from_str = "unknown";

    switch (from) {
    #if 0
        case IPC_FROM_CPU:
            from_str = "[CPU]";
            break;
    #endif
        case IPC_FROM_HP:
            from_str = "[HP]";
            break;
        case IPC_FROM_LL:
            from_str = "[LL]";
            break;
    }

    printk("from: %s cmd: 0x%x\n", from_str, cmd);
}

int main_recv_process(void)
{
    // uint32_t len = 0;
    uint8_t type = 0;
    void *p_data = NULL;

    while (1) {
        int ret = ipc_recv_poll(&type, &p_data, IPC_BLOCK);
        if (ret != 0x0)
        {
            continue;
        }
        printk("type:%d\r\n", type);
        if (type == IPC_TYPE_CMD) {
            ipc_cmd_t *cmd_pkg = (ipc_cmd_t *)p_data;
            dsp_cmd_process(cmd_pkg->cmd, cmd_pkg->parm, cmd_pkg->parm_len, cmd_pkg->from);
        } else if (IPC_TYPE_DATA == type) {
            dsp_data_process_handle_t *handle = dsp_get_data_process_handle();
            ipc_data_t *data_pkg = (ipc_data_t *)p_data;
            printk("ch:0x%x, from:%d\n", data_pkg->from, data_pkg->channel_id);

            handle->session_outbuf[0] = data_pkg->ringbuf_handle;
        }else{
            printk("unknow type:%d\r\n", type);
        }
    }
}
