/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>

/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio Driver Shell implementation
 */
#include <zephyr/shell/shell.h>
#include <string.h>
#include <stdlib.h>
#include <audio_hal.h>
#include <drivers/asrc.h>
#include <lib_k1_asrc_drv.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/logging/log.h>
#include <soc_asrc.h>
#include <soc_irq.h>
#include <soc_dsp.h>
#include <soc_regs.h>
#include <acts_ringbuf.h>

#define  CONFIG_ASRC_NAME                  "ASRC"
#define ASRC_MODULE_MAX_CHANNELS  (2)
#define FRAME_LEN_MS (1)
#define USE_ASRC (1)

#ifndef BIT
#define BIT(n)  (1UL << (n))
#endif

static volatile int asrc_test_type = 0;

typedef struct  {
    uint16_t cnt;
    uint16_t pcm_buff_size;
	uint8_t *pcm_buff;

	/** audio hal handle*/
	void *audio_handle;
    struct acts_ringbuf *pcm_ringbuf;
}audio_record_t;

typedef struct  {
    uint16_t cnt;
    uint16_t pcm_frame_size;
	uint8_t *pcm_frame_buff;

	/** audio hal handle*/
	void *audio_handle;
    struct acts_ringbuf *pcm_ringbuf;
}audio_track_t;

typedef struct {
    void *asrc_handle;

    int16_t aps_level; //ppm
    //相位调节时有效，帧长，单位0.1毫秒，因此帧长必须为0.1毫秒的倍数，比如帧长1毫秒，则填10
    uint32_t frame_ms;
} asrc_module_context_t;

static asrc_module_context_t g_asrc_context_table[ASRC_MODULE_MAX_CHANNELS];

static audio_record_t audio_record[2];
static audio_track_t audio_track[2];
static struct acts_ringbuf *pcm_ringbuf[2] = {NULL};

int _audio_record_request_more_data(void *priv_data, uint32_t reason)
{
    //printk("sssssss line=%d, func=%s\n", __LINE__, __func__);
    audio_record_t *handle = (audio_record_t *)priv_data;
    int num = handle->pcm_buff_size / 2;
	uint8_t *buf = NULL;

	if (reason == AOUT_DMA_IRQ_HF) {
		buf = handle->pcm_buff;
	} else if (reason == AOUT_DMA_IRQ_TC) {
		buf = handle->pcm_buff + num;
	}

    acts_ringbuf_put(handle->pcm_ringbuf, buf, num);

    if((handle->cnt % 500) == 0) {
        printk("rx data: %d, 0x%08x\n", acts_ringbuf_length(handle->pcm_ringbuf), *(int*)buf);
    }
    handle->cnt++;
    return 0;
}

void audio_record_create(audio_record_t *handle, uint8_t sample_rate_khz, uint8_t data_width, uint16_t channel_type, struct acts_ringbuf *pcm_ringbuf)
{
    audio_in_init_param_t ain_param = {0};

	memset(&ain_param, 0, sizeof(audio_in_init_param_t));
    handle->pcm_buff_size = sample_rate_khz * FRAME_LEN_MS * 8 * 2;
    handle->pcm_buff = mem_malloc(handle->pcm_buff_size);
    handle->pcm_ringbuf = pcm_ringbuf;
    if(NULL == handle->pcm_buff) {
        SYS_LOG_ERR("malloc %d fail\n", handle->pcm_buff_size);
        return;
    }

	ain_param.sample_rate = sample_rate_khz;
	//ain_param.data_mode = AUDIO_MODE_STEREO;
	ain_param.data_width = (data_width == 16)? (16): (24);
	ain_param.audio_device = 0; //use by adc
	ain_param.channel_type = channel_type;
    ain_param.output_to = 1; //FIFO_SEL_DMA;

	ain_param.dma_reload = 1;
	ain_param.reload_addr = handle->pcm_buff;
	ain_param.reload_len = handle->pcm_buff_size;
	ain_param.callback = _audio_record_request_more_data;
	ain_param.callback_data = handle;

    handle->audio_handle = hal_ain_channel_open(&ain_param);
}

void audio_record_start(audio_record_t *handle)
{
#if (USE_ASRC == 0)
    if (handle->audio_handle)
        hal_ain_channel_start(handle->audio_handle);
#endif
}

void audio_record_stop(audio_record_t *handle)
{
    if (handle->audio_handle)
		hal_ain_channel_stop(handle->audio_handle);
}

void audio_record_destroy(audio_record_t *handle)
{
    if (handle->audio_handle) {
		hal_ain_channel_close(handle->audio_handle);
        handle->audio_handle = NULL;
    }
    if (handle->pcm_buff) {
        mem_free(handle->pcm_buff);
        handle->pcm_buff = NULL;
    }
}

int _audio_track_request_more_data(void *priv_data, uint32_t reason)
{
    //printk("sssssss line=%d, func=%s\n", __LINE__, __func__);
    audio_track_t *handle = (audio_track_t *)priv_data;
    int read_len = handle->pcm_frame_size / 2;
	uint8_t *buf = NULL;

	if (reason == AOUT_DMA_IRQ_HF) {
		buf = handle->pcm_frame_buff;
	} else if (reason == AOUT_DMA_IRQ_TC) {
		buf = handle->pcm_frame_buff + read_len;
	}

    if((handle->cnt % 500) == 0) {
        printk("tx data: %d, 0x%08x\n", acts_ringbuf_length(handle->pcm_ringbuf), *(int*)buf);
    }
    handle->cnt++;

    acts_ringbuf_get(handle->pcm_ringbuf, buf, read_len);
    return 0;
}

void audio_track_create(audio_track_t *handle, uint8_t sample_rate_khz, uint8_t data_width, uint16_t channel_type, struct acts_ringbuf *pcm_ringbuf)
{
    audio_out_init_param_t aout_param = {0};

    memset(&aout_param, 0, sizeof(audio_out_init_param_t));
    handle->pcm_frame_size = sample_rate_khz * FRAME_LEN_MS * 8 * 2;
    handle->pcm_frame_buff = mem_malloc(handle->pcm_frame_size);
    handle->pcm_ringbuf = pcm_ringbuf;
    if(NULL == handle->pcm_frame_buff) {
        SYS_LOG_ERR("malloc %d fail\n", handle->pcm_frame_size);
        return;
    }

	aout_param.sample_rate =  sample_rate_khz;
	aout_param.channel_type = channel_type;
	aout_param.data_width =  (data_width == 16)? (16): (32);
	aout_param.channel_mode = STEREO_MODE;
	aout_param.fifo_in_sel = 1;
	aout_param.sample_cnt_enable = 1;
	aout_param.dma_reload = 1;
	aout_param.reload_len = handle->pcm_frame_size;
	aout_param.reload_addr = handle->pcm_frame_buff;

    aout_param.callback = _audio_track_request_more_data;
	aout_param.callback_data = handle;

    if(channel_type & AUDIO_CHANNEL_I2STX) {
        aout_param.channel_id = AOUT_FIFO_I2STX0;
    } else if(channel_type & AUDIO_CHANNEL_I2STX1) {
        aout_param.channel_id = AOUT_FIFO_I2STX1;
    } else if(channel_type & AUDIO_CHANNEL_SPDIFTX) {
        aout_param.channel_id = AOUT_FIFO_SPDIFTX0;
    }

	handle->audio_handle = hal_aout_channel_open(&aout_param);
}

void audio_track_start(audio_track_t *handle)
{
#if (USE_ASRC == 0)
    if (handle->audio_handle)
        hal_aout_channel_start(handle->audio_handle);
#endif
}

void audio_track_stop(audio_track_t *handle)
{
    if (handle->audio_handle)
		hal_aout_channel_stop(handle->audio_handle);
}

void audio_track_destroy(audio_track_t *handle)
{
    if (handle->audio_handle) {
		hal_aout_channel_close(handle->audio_handle);
        handle->audio_handle = NULL;
    }
    if (handle->pcm_frame_buff) {
        mem_free(handle->pcm_frame_buff);
        handle->pcm_frame_buff = NULL;
    }
}

#if 1
void phy_asrc_isr(const void *arg)
{
    asrc_module_context_t *context;
	uint32_t val;
	uint32_t addr;
	uint32_t idx;

	for (idx = 0; idx < ASRC_MODULE_MAX_CHANNELS; idx++) {	
		addr = ASRC0_INTERRUPT + (0x100 * idx);
		val = sys_read32(addr);	
        printk("asrc irq: 0x%x\n", val);

        //clear all irq pending
        sys_write32(val, addr);

		context = &g_asrc_context_table[idx];
        if(!context->asrc_handle) {
            break;
        }

#if 1
	    //infifo_empty
		if (val & BIT(ASRC_INTERRUPT_INFIFO_EMPTY)) {
			printk("asrc in fifo empty\n");
		}

		//outfifo_full
		if (val & BIT(ASRC_INTERRUPT_OUTFIFO_FULL)) {
			printk("asrc out fifo full\n");
		}

	    //fade end
		if (val & BIT(ASRC_INTERRUPT_FADE_END)) {
			printk("asrc fade end\n");
		}

		//phase 
		if (val & BIT(ASRC_INTERRUPT_PHASE_PD)) {
			printk("asrc phase\n");
		}

	    //phase_all overflow
		if (val & BIT(ASRC_INTERRUPT_PHASE_OV)) {
			printk("asrc phase overflow\n");
		}

        //frame_end
		if (val & BIT(ASRC_INTERRUPT_FRAME_END)) {
            uint32_t out_samples = 0;
        	asrc_cmd_ops(context->asrc_handle, ASRC_CMD_QUERY_OUTSAMPS, (uint32_t)&out_samples);
			printk("asrc frame end, samples:%d\n", out_samples);
		}
#endif
	}
}

void asrc_module_init(void)
{
    struct device *asrc_dev;
    int ret;

    asrc_dev = (struct device *)device_get_binding(CONFIG_ASRC_NAME);
    asrc_poweron(asrc_dev);

    ret = asrc_cmd_ops(0, ASRC_CMD_OPEN, 0);
    if(ASRC_RET_OK != ret) {
        SYS_LOG_ERR("open fail, ret: %d\n", ret);
        return;
    }

    memset(g_asrc_context_table, 0, sizeof(g_asrc_context_table));
    IRQ_CONNECT(IRQ_ID_ASRC, 1, phy_asrc_isr, NULL, 0);
    irq_enable(IRQ_ID_ASRC);
}

int asrc_module_open(int device_id, int type, int mode,
    int sr_in, int inconnect, int clk_in,
    int sr_out, int outconnect, int clk_out)
{
    asrc_module_context_t *context = &g_asrc_context_table[device_id];
    asasrc_init_t asrc_init_param;
    int32_t tmp_value;

    memset(context, 0, sizeof(asrc_module_context_t));
    context->frame_ms = FRAME_LEN_MS * 10;

    memset(&asrc_init_param,0, sizeof(asrc_init_param));
    asrc_init_param.device_idx = device_id;
    asrc_init_param.type = type;
    asrc_init_param.mode = mode;
    asrc_init_param.inrate = sr_in;
    asrc_init_param.outrate = sr_out;
    asrc_init_param.chs = ASRC_CHS_STEREO;
    asrc_init_param.inconnect = inconnect;
    asrc_init_param.outconnect = outconnect;
    asrc_init_param.sclkin = clk_in;
    asrc_init_param.sclkout = clk_out;

    // ASRC_CMD_INIT
    asrc_cmd_ops(&(context->asrc_handle), ASRC_CMD_INIT, (uint32_t)&asrc_init_param);
    if(!context->asrc_handle) {
        SYS_LOG_ERR("ASRC_CMD_INIT fail");
        return -2;
    }

    // ASRC_CMD_SET_KERNEL
    tmp_value = ASRC_RUN_CPU;
	asrc_cmd_ops(context->asrc_handle, ASRC_CMD_SET_KERNEL, (uint32_t)&tmp_value);

    // asrc dma out use single mode
	tmp_value = ASRC_DMAOUT_MODE_CIRCLE;
	asrc_cmd_ops(context->asrc_handle, ASRC_CMD_SET_DMAOUT_MODE, (uint32_t)&tmp_value);

#if 0
    // ASRC_CMD_SET_TDM
    if (asrc_param->tdm_mode > 0) {
        asrc_cmd_ops(context->asrc_handle, ASRC_CMD_SET_TDM, (uint32_t)&(asrc_param->tdm_mode));
    }

    // ASRC_CMD_SET_MULTILINE
    if (asrc_param->multiline_mode > 0) {
        asrc_cmd_ops(context->asrc_handle, ASRC_CMD_SET_MULTILINE, (uint32_t)&(asrc_param->multiline_mode));
    }

    // ASRC_CMD_SET_INSAMPS
    asrc_cmd_ops(context->asrc_handle, ASRC_CMD_SET_INSAMPS, (uint32_t)&asrc_param->input_samples);
#endif

    // ASRC_CMD_APS_SET_LEVEL
	if (mode == ASRC_SAMPS) {
        tmp_value = 12;
		asrc_cmd_ops(context->asrc_handle, ASRC_CMD_APS_SET_GRADIENT_STEP, (uint32_t)&tmp_value);

        tmp_value = (int64_t)context->aps_level * (1<<25)/1000000;
		asrc_cmd_ops(context->asrc_handle, ASRC_CMD_APS_SET_LEVEL, (uint32_t)&tmp_value);
	}

    if (mode == ASRC_PHASE) {
	    asrc_cmd_ops(context->asrc_handle, ASRC_CMD_PHASE_SET_FRAMELEN, (uint32_t)&context->frame_ms);
	}

    if(type == ASRC_TYPE_BITSTREAM) {
        asrc_cmd_ops(context->asrc_handle, ASRC_CMD_START, 0);
    }

    //asrc_dma_config(DMA_CHAN_ASRC0_IN + device_id * 2, device_id, 0);
    //asrc_dma_config(DMA_CHAN_ASRC0_OUT + device_id * 2, device_id, 1);

    SYS_LOG_INF("asrc %d open success\n", device_id);
    return 0;
}

void asrc_module_close(uint32_t device_id)
{
    asrc_module_context_t *context = &g_asrc_context_table[device_id];

    if(!context->asrc_handle) {
        return;
    }

    asrc_cmd_ops(context->asrc_handle, ASRC_CMD_STOP, 0);
    context->asrc_handle = NULL;
    //dsp_dma_stop(DMA_CHAN_ASRC0_IN + device_id * 2);
    //dsp_dma_stop(DMA_CHAN_ASRC0_OUT + device_id * 2);
}
#endif

void asrc_module_dump_reg(void)
{
    uint32_t gpio_base = 0xc0068000;

    printk("MRCR2: 0x%x\n", sys_read32(MRCR2));
    printk("CMU_DEVCLKEN2: 0x%x\n", sys_read32(CMU_DEVCLKEN2));
    printk("CMU_MEMCLKSRC1: 0x%x\n", sys_read32(CMU_MEMCLKSRC1));
    printk("CMU_ASRCCLK: 0x%x\n", sys_read32(CMU_ASRCCLK));

    printk("gpio:\n");
    printk("16: 0x%08x\n", sys_read32(gpio_base + 16 * 4));
    printk("19: 0x%08x\n", sys_read32(gpio_base + 19 * 4));
    printk("20: 0x%08x\n", sys_read32(gpio_base + 20 * 4));
    printk("34: 0x%08x\n", sys_read32(gpio_base + 34 * 4));
    printk("35: 0x%08x\n", sys_read32(gpio_base + 35 * 4));
    printk("45: 0x%08x\n", sys_read32(gpio_base + 45 * 4));
    printk("48: 0x%08x\n", sys_read32(gpio_base + 48 * 4));
    printk("52: 0x%08x\n", sys_read32(gpio_base + 52 * 4));

    printk("ASRC_SEL(0x%08x): 0x%08x\n", ASRC_SEL, sys_read32(ASRC_SEL));
    printk("ASRC_AUDIO_SCLK_SEL(0x%08x): 0x%08x\n", ASRC_AUDIO_SCLK_SEL, sys_read32(ASRC_AUDIO_SCLK_SEL));
    printk("ASRC_IO_SEL(0x%08x): 0x%08x\n", ASRC_IO_SEL, sys_read32(ASRC_IO_SEL));
    printk("\n");
    os_sleep(5);

    for(int i=0; i<ASRC_MODULE_MAX_CHANNELS; i++) {
        printk("ASRC_CTL(0x%08x): 0x%08x\n", ASRC0_CTL + i * 0x100, sys_read32(ASRC0_CTL + i * 0x100));
        printk("ASRC_FIFO(0x%08x): 0x%08x\n", ASRC0_FIFO + i * 0x100, sys_read32(ASRC0_FIFO + i * 0x100));
        printk("ASRC_FIFO_LEVEL(0x%08x): 0x%08x\n", ASRC0_FIFO_LEVEL + i * 0x100, sys_read32(ASRC0_FIFO_LEVEL + i * 0x100));
        printk("ASRC_INTERRUPT(0x%08x): 0x%08x\n", ASRC0_INTERRUPT + i * 0x100, sys_read32(ASRC0_INTERRUPT + i * 0x100));
        printk("ASRC_FILTER(0x%08x): 0x%08x\n", ASRC0_FILTER + i * 0x100, sys_read32(ASRC0_FILTER + i * 0x100));
        printk("ASRC_DECIMATIONRATIO_L(0x%08x): 0x%08x\n", ASRC0_DECIMATIONRATIO_L + i * 0x100, sys_read32(ASRC0_DECIMATIONRATIO_L + i * 0x100));
        printk("ASRC_DECIMATIONRATIO_H(0x%08x): 0x%08x\n", ASRC0_DECIMATIONRATIO_H + i * 0x100, sys_read32(ASRC0_DECIMATIONRATIO_H + i * 0x100));
        printk("ASRC_FADE(0x%08x): 0x%08x\n", ASRC0_FADE + i * 0x100, sys_read32(ASRC0_FADE + i * 0x100));
        printk("ASRC_FRAMESIZE(0x%08x): 0x%08x\n", ASRC0_FRAMESIZE + i * 0x100, sys_read32(ASRC0_FRAMESIZE + i * 0x100));
        printk("ASRC_SHIFT_TABLEBIT(0x%08x): 0x%08x\n", ASRC0_SHIFT_TABLEBIT + i * 0x100, sys_read32(ASRC0_SHIFT_TABLEBIT + i * 0x100));
        printk("ASRC_TABLEADDR(0x%08x): 0x%08x\n", ASRC0_TABLEADDR + i * 0x100, sys_read32(ASRC0_TABLEADDR + i * 0x100));
        //printk("ASRC_FIFO_IN_DATA(0x%08x): 0x%08x\n", ASRC0_FIFO_IN_DATA + i * 0x100, sys_read32(ASRC0_FIFO_IN_DATA + i * 0x100));
        //printk("ASRC_FIFO_OUT_DATA(0x%08x): 0x%08x\n", ASRC0_FIFO_OUT_DATA + i * 0x100, sys_read32(ASRC0_FIFO_OUT_DATA + i * 0x100));
        printk("ASRC_COEF_STEP_INIT(0x%08x): 0x%08x\n", ASRC0_COEF_STEP_INIT + i * 0x100, sys_read32(ASRC0_COEF_STEP_INIT + i * 0x100));
        printk("ASRC_FADE_GAIN(0x%08x): 0x%08x\n", ASRC0_FADE_GAIN + i * 0x100, sys_read32(ASRC0_FADE_GAIN + i * 0x100));

        printk("\n");
        os_sleep(5);
    }

#if 0
    DSP_PRINTHEX(ASRC0_PHASE_DELTA + (0x100 * device_id));
    DSP_PRINTHEX(io_read32(ASRC0_PHASE_DELTA + (0x100 * device_id)));
    DSP_PUTLN();

    DSP_PRINTHEX(ASRC0_PHASE_ACC_L + (0x100 * device_id));
    DSP_PRINTHEX(io_read32(ASRC0_PHASE_ACC_L + (0x100 * device_id)));
    DSP_PUTLN();

    DSP_PRINTHEX(ASRC0_PHASE_ACC_H + (0x100 * device_id));
    DSP_PRINTHEX(io_read32(ASRC0_PHASE_ACC_H + (0x100 * device_id)));
    DSP_PUTLN();

    DSP_PRINTHEX(ASRC0_PHASE_DIFF_L + (0x100 * device_id));
    DSP_PRINTHEX(io_read32(ASRC0_PHASE_DIFF_L + (0x100 * device_id)));
    DSP_PUTLN();

    DSP_PRINTHEX(ASRC0_PHASE_DIFF_H + (0x100 * device_id));
    DSP_PRINTHEX(io_read32(ASRC0_PHASE_DIFF_H + (0x100 * device_id)));
    DSP_PUTLN();

    DSP_PRINTHEX(ASRC0_PHASE_SHIFTBIT + (0x100 * device_id));
    DSP_PRINTHEX(io_read32(ASRC0_PHASE_SHIFTBIT + (0x100 * device_id)));
    DSP_PUTLN();
#endif
}

void _spdifrx_to_i2stx()
{
    audio_record_create(&audio_record[0], 48, 32, AUDIO_CHANNEL_SPDIFRX, pcm_ringbuf[0]);
    audio_track_create(&audio_track[0], 48, 32, AUDIO_CHANNEL_I2STX1, pcm_ringbuf[0]);
#if (USE_ASRC == 1)
    asrc_module_open(0, ASRC_TYPE_BITSTREAM, ASRC_PHASE,
        48000, ASRC_CONNECT_AUDIO, ASRC_SPDIFRX_BCLK,
        48000, ASRC_CONNECT_AUDIO, ASRC_IISTX1_BCLK);
#endif

    audio_track_start(&audio_track[0]); //only start dma
    audio_record_start(&audio_record[0]); //only start dma
}

void _i2srx_to_spdiftx()
{
    audio_record_create(&audio_record[1], 48, 32, AUDIO_CHANNEL_I2SRX, pcm_ringbuf[1]);
    audio_track_create(&audio_track[1], 48, 32, AUDIO_CHANNEL_SPDIFTX, pcm_ringbuf[1]);
#if (USE_ASRC == 1)
    asrc_module_open(1, ASRC_TYPE_BITSTREAM, ASRC_PHASE,
        48000, ASRC_CONNECT_AUDIO, ASRC_IISRX0_BCLK,
        48000, ASRC_CONNECT_AUDIO, ASRC_SPDIFTX_BCLK);
#endif

    audio_track_start(&audio_track[1]); //only start dma
    audio_record_start(&audio_record[1]); //only start dma
}

int main(void)
{
    printk("Hello ASRC! %s\n", CONFIG_BOARD);

    hal_audio_out_init();
    hal_audio_in_init();
    asrc_module_init();

    memset(&audio_record[0], 0, sizeof(audio_record[0]));
    memset(&audio_record[1], 0, sizeof(audio_record[1]));
    memset(&audio_track[0], 0, sizeof(audio_track[0]));
    memset(&audio_track[1], 0, sizeof(audio_track[1]));

    pcm_ringbuf[0] = acts_ringbuf_alloc(48 * 4 * 8);
    pcm_ringbuf[1] = acts_ringbuf_alloc(48 * 4 * 8);

    while(1) {
        if(0 == asrc_test_type) {
            os_sleep(5);
            continue;
        }

        audio_track_stop(&audio_track[0]);
        audio_track_destroy(&audio_track[0]);
        audio_track_stop(&audio_track[1]);
        audio_track_destroy(&audio_track[1]);
    
        audio_record_stop(&audio_record[0]);
        audio_record_destroy(&audio_record[0]);
        audio_record_stop(&audio_record[1]);
        audio_record_destroy(&audio_record[1]);
    
        asrc_module_close(0);
        asrc_module_close(1);

        switch(asrc_test_type) {
        case 1:
            {
                //spdif rx(slave)到i2s tx1(slave或master)
                //printk("spdif rx to i2s tx1\n");
                _spdifrx_to_i2stx();
            }
            break;
        case 2:
            {
                //i2s rx0(slave或master)到spdif tx(master)
                //printk("i2s rx0 to spdif tx\n");
                _i2srx_to_spdiftx();
            }
            break;
        case 3:
            {
                //i2s rx0(slave或master)到spdif tx(master)
                //printk("i2s rx0 to spdif tx\n");
                _spdifrx_to_i2stx();
                _i2srx_to_spdiftx();
            }
            break;
        default:
            break;
        }

        asrc_test_type = 0;
    }

    return 0;
}


/* @brief command to dump the audio controller registers */
static int cmd_asrc_test(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "spdif2iis")) {
        asrc_test_type = 1;
    } else if (!strcmp(argv[1], "iis2spdif")) {
        asrc_test_type = 2;
    } else if (!strcmp(argv[1], "all")) {
        asrc_test_type = 3;
    } else if (!strcmp(argv[1], "dump_reg")) {
        asrc_module_dump_reg();
    }
	return 0;
}

SHELL_CMD_REGISTER(asrc_test, NULL, "Actions asrc commands", cmd_asrc_test);
