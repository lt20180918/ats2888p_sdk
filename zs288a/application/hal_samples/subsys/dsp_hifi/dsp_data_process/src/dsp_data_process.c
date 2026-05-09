#include <drivers/dvfs.h>
#include <dsp.h>
#include <dsp_hal.h>
#include <soc_clock.h>
#include <soc_dsp.h>
#include <soc_regs.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>
#include <zephyr/arch/cpu.h>
#include "dsp_test_inner.h"
#include "ipc.h"

extern ipc_handle_t ipchp_handle;

static dsp_data_process_handle_t dsp_data_process_handle;

uint32_t mcu_to_dsp_data_address(uint32_t addr)
{
    return addr;
}

dsp_data_process_handle_t *dsp_get_data_process_handle(void)
{
    return &dsp_data_process_handle;
}

void init_session_buffer(void)
{
    int i;
    int ret = 0;

    dsp_data_process_handle_t *handle = dsp_get_data_process_handle();

    for (i = 0; i < MAX_IN_CHANNELS; i++) {
        ret = ipc_data_channel_create(ipchp_handle, MAX_PCM_DATA_SIZE, TEST_DATA_IN_CHANNEL0 + i);
        if (!ret) {
            handle->session_inbuf[i] = ipc_get_local_rb(ipchp_handle, TEST_DATA_IN_CHANNEL0 + i);
            printk("session in OK, %p\n", handle->session_inbuf[i]);
       } else {
           printk("session in Fail, ret:%d\n", ret);
       }
    }

    for (i = 0; i < MAX_OUT_CHANNELS; i++) {
        ret = ipc_data_channel_create(ipchp_handle, MAX_PCM_DATA_SIZE, TEST_DATA_OUT_CHANNEL0 + i);
        if (!ret) {
            handle->session_outbuf[i] = ipc_get_local_rb(ipchp_handle, TEST_DATA_OUT_CHANNEL0 + i);
            printk("session out OK, %p\n", handle->session_outbuf[i]);
       } else {
           printk("session out Fail, ret:%d\n", ret);
       }
    }
}

static int dsp_data_process_set_cmd(uint16_t id, uint16_t subcode, uint32_t param1, uint32_t param2)
{
    uint32_t cmd;

    cmd = (uint32_t)id + ((uint32_t)(subcode) << 16);
    printk("cmd: 0x%x\n", cmd);
    ipc_send_cmd(ipchp_handle, cmd, (void *)param1, param2);
    return 0;
}

// 设置输入通道配置
int mcu_set_input_config(dsp_input_config_param_t *param)
{
    struct data_process_input_params params;
    dsp_data_process_handle_t *handle = dsp_get_data_process_handle();

    memset(&params, 0, sizeof(struct data_process_input_params));

    params.format = param->format;
    params.sample_bits = param->sample_bits;
    params.channels = param->channels;
    params.stream_type = param->stream_type;
    params.sub_format = param->sub_format;
    params.frame_size = param->frame_size;
    params.sample_rate = param->sample_rate;
    params.input_buffer = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->session_inbuf[param->ch]));
    printk("input buffer %p %x\n", handle->session_inbuf[param->ch], params.input_buffer);
    return dsp_data_process_set_cmd(DSP_DATA_PROCESS_CONFIG_INPUT_PARAM, param->ch, (uint32_t)&params, \
        sizeof(struct data_process_input_params));
}

// 设置输出通道配置
int mcu_set_output_config(dsp_output_config_param_t *param)
{
    struct data_process_output_params params;
    dsp_data_process_handle_t *handle = dsp_get_data_process_handle();

    memset(&params, 0, sizeof(struct data_process_output_params));

    params.format = param->format;
    params.sample_bits = param->sample_bits;
    params.channels = param->channels;
    params.stream_type = param->stream_type;
    params.sub_format = param->sub_format;
    params.frame_size = param->frame_size;
    params.sample_rate = param->sample_rate;
    params.output_buffer = (RINGBUF_TYPE)mcu_to_dsp_data_address(POINTER_TO_UINT(handle->session_outbuf[param->ch]));

    printk("output buffer %p %x\n", handle->session_outbuf[param->ch], params.output_buffer);
    return dsp_data_process_set_cmd(DSP_DATA_PROCESS_CONFIG_OUTPUT_PARAM, param->ch, (uint32_t)&params, \
        sizeof(struct data_process_input_params));

}

int mcu_start_data_processing(void)
{
    return dsp_data_process_set_cmd(DSP_DATA_PROCESS_CONFIG_ENABLE, 0, 0, 0);
}

