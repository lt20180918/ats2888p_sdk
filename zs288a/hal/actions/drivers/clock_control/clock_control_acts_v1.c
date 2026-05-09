/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions CMU Module implementation
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include <soc_dsp.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/pmu.h>
#include <drivers/dev_acts.h>
#include <drivers/clock_control.h>

#include <zephyr/logging/log.h>

#ifdef CONFIG_COMPENSATION_ACTS
#include <drivers/compensation.h>
#endif

LOG_MODULE_REGISTER(clock_control_acts, CONFIG_CMU_LOG_LEVEL);

#define DT_DRV_COMPAT	actions_acts_cmu_v1

#define AHBCLK_MARGIN   5
#define MAX_AHBCLK_MHZ  100

static int cmu_control_off(const struct device *dev,
				 clock_control_subsys_t sys);

int cmu_control_rc64m_calibrateconst(const struct device *dev, struct calibrate_param *cal_result);


const char* _get_clksrc_str(uint8_t id)
{
    static const char* const  str[] =
    {
    	"CPUCLK",
    	"CK32768",
		"RC32K",
        "RC4M",
        "HOSC",
        "RC64M",
        "COREPLL",
        NULL,
        NULL,
        "AUDIOPLL0",
        NULL,
        "SPLL",
        "SPLL48M",
    };

	if(id < sizeof(str)/sizeof(str[0])) {
    	return str[id];
	} else {
		return NULL;
	}
}

const char* _get_clkdev_str(uint8_t id)
{
    static const char* const  str1[] =
    {
        "DMA",
        NULL,
        NULL,
        NULL,
        "SD0",
        "SD1",
        "SPI0",
        NULL,
        "SPI2",
        "SPI3",
        NULL,
        NULL,
        "SPI0CACHE",
        NULL,
        "USB0",
        "USB0H",
        "USB1",
        "USB1H",
        "LCD",
        "SEGLED",
        NULL,
        NULL,        
        "SE",
    };

	static const char* const  str2[] =	
	{
		"PWM0",
		"PWM1",
		"PWM2",
		"PWM3",
		"PWM4",
		"PWM5",
		NULL,
		NULL,
		"TIMER0",
		"TIMER1",
		"TIMER2",
		"TIMER3",
		"TIMER4",
		"TIMER5",
		NULL,
		NULL,
		"UART0",
		"UART1",
		"UART2",
		NULL,
		"I2C0",
		"I2C1",
		NULL,
		"FM",
		"EFUSE",
		"LRADC",
		"LRADC2",
		"AVS",
		"IRC",
		"GPIO",
		"32MOUT",
		"32KOUT",
	};

	static const char* const  str3[] =
	{
		"DSP",
		"DSPDMA",
		"DSPT6",
		"DSPT7",
		"ASRC",
		"DAC",
		"ADC",
		"ANC",
		NULL,
		"I2STX0",
		"I2STX1",
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		"I2SRX0",
		"I2SRX1",
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		NULL,
		"SPDIFTX",
		"SPDIFRX",
		"SPDIFRXSRD",
		NULL,
		"CEC",
	};

	static const char* const  str4[] =
	{
		"SHARERAM",
		"CPU",
	};

	if(id <= CLOCK_ID_SE) {
    	return str1[id];
	} else if((id >= CLOCK_ID_PWM0) && (id <= CLOCK_ID_32KOUT)) {
		return str2[id-CLOCK_ID_PWM0];
	} else if((id >= CLOCK_ID_DSP) && (id <= CLOCK_ID_CEC)) {
		return str3[id-CLOCK_ID_DSP];
	} else if (id==MEMORY_ID_SHARERAM) {
		return str4[0];
	} 

	else if (id==CLOCK_ID_CPU) {
		return str4[1];
	} else {
		return NULL;
	}
}


struct clock_dev *_cmu_find_idle_node(const struct device *dev)
{
	struct cmu_drv_data *data = dev->data;
	uint32_t irq_flags;
	uint8_t loop;
	
	irq_flags = irq_lock();

	for(loop=0; loop<SUPPORT_CLOCK_DEV_NUM; loop++) {
		if(!data->cmu_clock_dev[loop].use_flag) {
			memset(&data->cmu_clock_dev[loop], 0, sizeof(struct clock_dev));
			break;
		}
	}

	if(loop >= SUPPORT_CLOCK_DEV_NUM) {
		LOG_ERR("clk dev node full!\n");
		irq_unlock(irq_flags);
		return NULL;
	} else {
		LOG_INF("new clk node: %d", loop);
		data->cmu_clock_dev[loop].use_flag = true;
		irq_unlock(irq_flags);
		return &data->cmu_clock_dev[loop];
	}
}

struct clock_dev *_match_by_devid(const struct device *dev, uint8_t dev_id)
{
	struct cmu_drv_data *data = dev->data;
	uint32_t irq_flags;
	uint8_t loop;
	
	irq_flags = irq_lock();
	
	for(loop=0; loop<SUPPORT_CLOCK_DEV_NUM; loop++) {
		if((data->cmu_clock_dev[loop].use_flag) && (data->cmu_clock_dev[loop].clock_dev_id == dev_id)) {
			break;
		}
	}

	irq_unlock(irq_flags);
	
	if(loop >= SUPPORT_CLOCK_DEV_NUM) {
		//LOG_INF("no match dev node!\n");
		return NULL;
	}

	return &data->cmu_clock_dev[loop];
}

int _cmu_check_clksrc(const struct device *dev)
{
	struct cmu_drv_data *data = dev->data;
	uint32_t irq_flags;
	uint8_t loop;
	//uint8_t clksrc_id;

	irq_flags = irq_lock();

	for(loop=0; loop<SUPPORT_CLOCK_DEV_NUM; loop++) {
		if((data->cmu_clock_dev[loop].use_flag == false) || (data->cmu_clock_dev[loop].clk_enable_flag == false)) {
			continue;
		}
	}	

	irq_unlock(irq_flags);
	
	return 0;
}


uint8_t _cmu_get_fixed_clksrc(uint8_t dev_id) 
{
	uint8_t result = 0;
	
	if((dev_id == CLOCK_ID_DMA) || \
		(dev_id==CLOCK_ID_SPI0CACHE)) {
		result = CLOCKSRC_ID_CPU;
	} else if((dev_id >= CLOCK_ID_UART0) && (dev_id <= CLOCK_ID_UART2)) {
		result = CLOCKSRC_ID_HOSC;
	} else {
		; //empty
	}

	return result;
}



int _cmu_add_clkdev_by_devid(const struct device *dev, uint8_t dev_id, uint8_t clksrc_id, struct clock_dev *dev_info)
{
	struct clock_dev *dev_dest;
	uint32_t irq_flags;

	irq_flags = irq_lock();

	dev_dest = _match_by_devid(dev, dev_id);
	if(NULL == dev_dest) {
		dev_dest = _cmu_find_idle_node(dev);
		if(NULL == dev_dest) {
			irq_unlock(irq_flags);
			return -1;
		}
	}

	if(dev_info != NULL) {
		//set clock rate
		dev_dest->clock_src_id = dev_info->clock_src_id;
		dev_dest->clock_dev_id = dev_info->clock_dev_id;
		dev_dest->device_max_freq_hz = dev_info->device_max_freq_hz;
		dev_dest->device_true_freq_hz = dev_info->device_true_freq_hz;
	} else {
		//clock open
		dev_dest->clk_enable_flag = true;
		dev_dest->clock_dev_id = dev_id;
		if((clksrc_id >= CLOCKSRC_ID_BASE) && (clksrc_id <= CLOCKSRC_ID_MAX_ID)) {
			dev_dest->clock_src_id = clksrc_id;
		}
	}
	
	irq_unlock(irq_flags);
	return 0;
}


int _cmu_remove_clkdev_by_devid(const struct device *dev, uint8_t dev_id)
{
	struct clock_dev *dev_dest;

	dev_dest = _match_by_devid(dev, dev_id);
	if(NULL == dev_dest) {
		return 0;
	}

	dev_dest->clk_enable_flag = false;

	_cmu_check_clksrc(dev);
	
	return 0;
}

/**********************************************************************
* @brief: delay us
* @param: dev--cmu device
* @param: us--us number to delay
* @return: 
* @note:
***********************************************************************
**/
__ramfunc int cmu_control_udelay(const struct device *dev, uint32_t us)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);	
	volatile uint32_t cycles_per_1us, wait_cycles;
	volatile uint32_t i;
	uint8_t cpuclk_src;
	uint8_t cpuclk_div;
	uint16_t div_x10;

	cpuclk_src = cmudig_reg->cmu_sysclk & CMU_SYSCLK_CORECLKSRC_MASK;
	cpuclk_div = (cmudig_reg->cmu_sysclk & CMU_SYSCLK_CPUCLKDIV_MASK) >> CMU_SYSCLK_CPUCLKDIV_SHIFT;

	if (cpuclk_div >= 14) {
		/* Do not use float. Each float operation will cost more than 47us. */
		div_x10 = 10 * cpuclk_div - 125;
	} else {
		div_x10 = 10 * (cpuclk_div + 1);
	}

	switch(cpuclk_src) {
		case SYS_CLKSRC_RC4M:
			cycles_per_1us = (uint32_t)(40 / div_x10);
			break;

		case SYS_CLKSRC_HOSC:
			cycles_per_1us = (uint32_t)(CONFIG_HOSC_CLK_MHZ * 10 / div_x10);
			break;

		case SYS_CLKSRC_COREPLL:
			cycles_per_1us = (uint32_t)(((cmualog_reg->corepll_ctl & COREPLL_CTL_COREPLLSCORE_MASK) * CONFIG_CMU_COREPLL_STEP * 10) / div_x10);
			break;

		default:
			cycles_per_1us = 0;
			break;
	}
	
	/* 20% udelay margin */
	wait_cycles = cycles_per_1us * us / 10 + 1;

	for (i = 0; i < wait_cycles; i++) { /* totally 12 instruction cycles */
		;
	}

	return 0;
}


/***********************************************************
* @brief: turn on device clock/memory clock/clksrc by id 
* @param: dev--cmu device
* @param: sys--subsys id
* @return: 0--success, others--fail
* @note:
************************************************************
**/
static int cmu_control_on(const struct device *dev,
				 clock_control_subsys_t sys)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	uint8_t id = *(uint8_t *)sys;
	unsigned int key;
	uint32_t reg_val;
	uint8_t clksrcid;

	if(id == CLOCK_ID_CPU) {
		//cpu dummy node
		_cmu_add_clkdev_by_devid(dev, id, 0, NULL);
		return 0;
	}

	if(id > CLOCKSRC_ID_MAX_ID) {
		LOG_ERR("clock open param error, id: %d", id);
		return -1;
	}

	if (id <= CLOCK_ID_MAX_ID) {
		LOG_DBG("clock on: %s", _get_clkdev_str(id));
		//device clock
		key = irq_lock();

		if (id < 32) {
			sys_set_bit(CMU_DEVCLKEN0, id);
		} else if(id < 64){
			sys_set_bit(CMU_DEVCLKEN1, id - 32);
		} else {
			sys_set_bit(CMU_DEVCLKEN2, id - 64);
		}

		clksrcid = _cmu_get_fixed_clksrc(id);
		_cmu_add_clkdev_by_devid(dev, id, clksrcid, NULL);

		irq_unlock(key);			
	} else if(id <= MEMORY_ID_MAX_ID) {
		LOG_INF("clock on: %s", _get_clkdev_str(id));
		//memory clock
		key = irq_lock();

		id -= MEMORY_ID_BASE;
		if (id < 32) {
			sys_set_bit(CMU_MEMCLKEN0, id);
		} else if(id < 64){
			sys_set_bit(CMU_MEMCLKEN1, id - 32);
		}

		if(id == 25) { //shareram
			_cmu_add_clkdev_by_devid(dev, MEMORY_ID_BASE + 25, 0, NULL);
		}
		
		irq_unlock(key);		
	} else {
		//clock source
		LOG_INF("enable clk source: %s\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));

		key = irq_lock();
		switch(id) {
			case CLOCKSRC_ID_RC4M:
				//enable RC4M in S1
				cmudig_reg->cmu_s1clkctl |= CMU_S1CLKCTL_RC4M_S1EN;
				cmudig_reg->cmu_s1btclkctl |=  CMU_S1BTCLKCTL_RC4M_S1BTEN;
				data->cmu_rc4m_ctx.clock_src_status = CLOCK_CONTROL_STATUS_ON;
				data->cmu_rc4m_ctx.clock_src_cnt++;
				break;

			case CLOCKSRC_ID_HOSC:
				//enable HOSC in S1
				cmudig_reg->cmu_s1clkctl |= CMU_S1CLKCTL_HOSC_S1EN;
				cmudig_reg->cmu_s1btclkctl |=  CMU_S1BTCLKCTL_HOSC_S1BTEN;
				data->cmu_hosc_ctx.clock_src_status = CLOCK_CONTROL_STATUS_ON;
				data->cmu_hosc_ctx.clock_src_cnt++;
				break;

			case CLOCKSRC_ID_COREPLL:
				//enable corepll
				reg_val = cmualog_reg->corepll_ctl & ~COREPLL_CTL_COREPLLSCORE_MASK;
				reg_val |= (data->cmu_corepll_ctx.clock_src_freq_hz / MHZ(1) / CONFIG_CMU_COREPLL_STEP) << COREPLL_CTL_COREPLLSCORE_SHIFT;
				reg_val |= COREPLL_CTL_COREPLLEN;
				cmualog_reg->corepll_ctl = reg_val;
				data->cmu_corepll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_ON;
				data->cmu_corepll_ctx.clock_src_cnt++;
				break;

			case CLOCKSRC_ID_SPLL:
				//enable spll
				cmualog_reg->spll_ctl |= SPLL_CTL_SPLL_EN;
				data->cmu_spll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_ON;
				data->cmu_spll_ctx.clock_src_cnt++;
				break;

			case CLOCKSRC_ID_SPLL48M:
				//enable spll48m
				cmualog_reg->spll_ctl |= SPLL_CTL_SPLL48M_EN;
				data->cmu_spll48m_ctx.clock_src_status = CLOCK_CONTROL_STATUS_ON;
				data->cmu_spll48m_ctx.clock_src_cnt++;
				break;

			default:
				LOG_ERR("no support now!");
				break;
		}

		irq_unlock(key);		
	}

	return 0;
}

/***********************************************************
* @brief: turn off device clock/memory clock/clk src by id 
* @param: dev--cmu device
* @param: sys--subsys id
* @return: 0--success; others--fail
* @note:
************************************************************
**/				 
static int cmu_control_off(const struct device *dev,
				 clock_control_subsys_t sys)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	uint8_t id = *(uint8_t *)sys;
	unsigned int key;

	if(id > CLOCKSRC_ID_MAX_ID) {
		LOG_ERR("clock close param error, id: %d", id);
		return -1;
	}	

	if (id <= CLOCK_ID_MAX_ID) {
		//device clock
		LOG_DBG("clock off: %s", _get_clkdev_str(id));
		key = irq_lock();
		if (id < 32) {
			sys_clear_bit(CMU_DEVCLKEN0, id);
		} else if(id < 64) {
			sys_clear_bit(CMU_DEVCLKEN1, id - 32);
		} else {
			sys_clear_bit(CMU_DEVCLKEN2, id - 64);
		}

		_cmu_remove_clkdev_by_devid(dev, id);
		
		irq_unlock(key);			
	} else if(id <= MEMORY_ID_MAX_ID) {
		//memory clock
		LOG_INF("clock off: %s", _get_clkdev_str(id));
		key = irq_lock();

		id -= MEMORY_ID_BASE;
		if (id < 32) {
			sys_clear_bit(CMU_MEMCLKEN0, id);
		} else if(id < 64){
			sys_clear_bit(CMU_MEMCLKEN1, id - 32);
		}

		if(id == 25) { //shareram
			_cmu_remove_clkdev_by_devid(dev, MEMORY_ID_BASE + 25);
		}

		irq_unlock(key);		
	} else {
		//clock source
		LOG_INF("disable clk source: %s\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));

		key = irq_lock();
		switch(id) {
			case CLOCKSRC_ID_RC4M:
				//disable RC4M in S1
				if (--data->cmu_rc4m_ctx.clock_src_cnt <= 0) {
					cmudig_reg->cmu_s1clkctl &= ~CMU_S1CLKCTL_RC4M_S1EN;
					cmudig_reg->cmu_s1btclkctl &= ~CMU_S1BTCLKCTL_RC4M_S1BTEN;
					data->cmu_rc4m_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
					LOG_INF("%s is closed\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));
					data->cmu_rc4m_ctx.clock_src_cnt = 0;
				}
				break;

			case CLOCKSRC_ID_HOSC:
				//disable HOSC in S1
				if (--data->cmu_hosc_ctx.clock_src_cnt <= 0) {
					cmudig_reg->cmu_s1clkctl &= ~CMU_S1CLKCTL_HOSC_S1EN;
					cmudig_reg->cmu_s1btclkctl &= ~CMU_S1BTCLKCTL_HOSC_S1BTEN;
					data->cmu_hosc_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
					LOG_INF("%s is closed\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));
					data->cmu_hosc_ctx.clock_src_cnt = 0;
				}
				break;

			case CLOCKSRC_ID_COREPLL:
				//disable corepll
				if (--data->cmu_corepll_ctx.clock_src_cnt <= 0) {
					cmualog_reg->corepll_ctl &= ~COREPLL_CTL_COREPLLEN;
					data->cmu_corepll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
					LOG_INF("%s is closed\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));
					data->cmu_corepll_ctx.clock_src_cnt = 0;
				}
				break;

			case CLOCKSRC_ID_SPLL:
				//disable spll
				if (--data->cmu_spll_ctx.clock_src_cnt <= 0) {
					/* if spll48m is on, we should not close spll src  */
					if (data->cmu_spll48m_ctx.clock_src_cnt <= 0) {
						cmualog_reg->spll_ctl &= ~(SPLL_CTL_SPLL_EN);
						data->cmu_spll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
						LOG_INF("%s is closed\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));
						data->cmu_spll_ctx.clock_src_cnt = 0;
					}
				}
				break;

			case CLOCKSRC_ID_SPLL48M:
				//disable spll48m
				if (--data->cmu_spll48m_ctx.clock_src_cnt <= 0) {
					cmualog_reg->spll_ctl &= ~(SPLL_CTL_SPLL48M_EN);
					data->cmu_spll48m_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
					LOG_INF("%s is closed\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));
					data->cmu_spll48m_ctx.clock_src_cnt = 0;
					/* spll counts to 0 but in open state, we should close spll src */
					if ((data->cmu_spll_ctx.clock_src_cnt <= 0)
					    && (cmualog_reg->spll_ctl & SPLL_CTL_SPLL_EN)) {
						cmualog_reg->spll_ctl &= ~(SPLL_CTL_SPLL_EN);
						data->cmu_spll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
						LOG_INF("%s is closed\n", _get_clksrc_str(id-CLOCKSRC_ID_BASE));
						data->cmu_spll_ctx.clock_src_cnt = 0;
					}
				}
				break;

			default:
				LOG_ERR("no support now!");
				break;
		}
		irq_unlock(key);		
	}

	return 0;
}


/***********************************************************
* @brief: get current corepll freq Hz 
* @param: dev--cmu device
* @return: -1--corepll is disable; others--corepll freq hz
* @note:
************************************************************
**/					 
static int cmu_control_get_corepll(const struct device *dev)
{
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	int result;

	if((cmualog_reg->corepll_ctl & COREPLL_CTL_COREPLLEN) == 0) {
		LOG_INF("corepll is closed!\n");
		return -1;
	}

	result = (cmualog_reg->corepll_ctl & COREPLL_CTL_COREPLLSCORE_MASK) * CONFIG_CMU_COREPLL_STEP;
	LOG_DBG("corepll now: %dMhz\n", result);

	result = MHZ(result);
	if(result != (data->cmu_corepll_ctx.clock_src_freq_hz)) {
		LOG_WRN("corepll freq not equal to fix value: %d--%d", result, \
			data->cmu_corepll_ctx.clock_src_freq_hz);
	}
	
	return result;
}

/***********************************************************
* @brief: get current devpll freq Hz 
* @param: dev--cmu device
* @return: -1--devpll is disable; others--devpll freq hz
* @note:
************************************************************
**/	
static int cmu_control_get_devpll(const struct device *dev)
{
	LOG_ERR("IC does not have devpll");

	return -1;
}

/* @brief: internal interface, get cpu clock rate, hz */
static uint32_t _cmu_get_cpu_clock_rate(const struct device *dev)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);
	uint32_t cpuclk_src;
	uint32_t cpuclk_div;
	uint32_t src_freq_hz;
	uint32_t cpu_clk_hz;

	cpuclk_src = (cmudig_reg->cmu_sysclk & CMU_SYSCLK_CORECLKSRC_MASK) >> CMU_SYSCLK_CORECLKSRC_SHIFT;
	cpuclk_div = (cmudig_reg->cmu_sysclk & CMU_SYSCLK_CPUCLKDIV_MASK) >> CMU_SYSCLK_CPUCLKDIV_SHIFT;
	
	switch(cpuclk_src) {
		case SYS_CLKSRC_RC4M:
			src_freq_hz = MHZ(4);
			break;

		case SYS_CLKSRC_HOSC:
			src_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ);
			break;

		case SYS_CLKSRC_COREPLL:
			src_freq_hz = (((cmualog_reg->corepll_ctl & COREPLL_CTL_COREPLLSCORE_MASK) * CONFIG_CMU_COREPLL_STEP * 1000000));
			break;

		case SYS_CLKSRC_RC32K:
			src_freq_hz = KHZ(32);
			break;

		default:
			src_freq_hz = 0;
			break;
	}	

	if(cpuclk_div == 14) {
		//div 1.5
		cpu_clk_hz = src_freq_hz * 2/3;
	} else if(cpuclk_div == 15) {
		//div 2.5
		cpu_clk_hz = src_freq_hz * 2/5;
	} else {
		cpu_clk_hz = src_freq_hz/(cpuclk_div+1);
	}

	LOG_INF("Current cpu clock: %dHz\n", cpu_clk_hz);
	
	return cpu_clk_hz;
}


/* @brief: internal interface, get dsp clock rate, hz */
static uint32_t _cmu_get_dsp_clock_rate(const struct device *dev)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);
	uint32_t dspclk_src;
	uint32_t dspclk_div;
	uint32_t src_freq_hz;
	uint32_t dsp_clk_hz;

	dspclk_src = (cmudig_reg->cmu_auddspclk & CMU_AUDDSPCLK_DSPCLKSRC_MASK) >> CMU_AUDDSPCLK_DSPCLKSRC_SHIFT;
	dspclk_div = (cmudig_reg->cmu_auddspclk & CMU_AUDDSPCLK_DSPCLKDIV_MASK) >> CMU_AUDDSPCLK_DSPCLKDIV_SHIFT;
	
	switch(dspclk_src) {
		case 1: //hosc
			src_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ);
			break;

		case 2: //corepll
			src_freq_hz = (((cmualog_reg->corepll_ctl & COREPLL_CTL_COREPLLSCORE_MASK) * CONFIG_CMU_COREPLL_STEP * 1000000));
			break;

		case 3: //RC64M
			src_freq_hz = MHZ(64);
			break;

		default:
			src_freq_hz = 0;
			break;
	}	

	if(dspclk_div == 14) {
		//div 1.5
		dsp_clk_hz = src_freq_hz * 2/3;
	} else if(dspclk_div == 15) {
		//div 2.5
		dsp_clk_hz = src_freq_hz * 2/5;
	} else {
		dsp_clk_hz = src_freq_hz/(dspclk_div+1);
	}

	LOG_INF("Current dsp clock: %dHz\n", dsp_clk_hz);
	
	return dsp_clk_hz;
}



/* @brief: internal interface, get share memory clock rate, hz */
static int _cmu_get_sharemem_clock_rate(const struct device *dev, uint32_t *rate)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	uint32_t clk_src;
	uint32_t freq_div;
	uint32_t src_freq_hz;
	int result = 0;

	clk_src = (cmudig_reg->cmu_memclksrc0 & (7<<25)) >> 25;
	freq_div = (cmudig_reg->cmu_memclksrc0 & (3<<28)) >> 28;
	freq_div = 1 << freq_div;
	switch(clk_src) {
		case 0: //RC4M
			src_freq_hz = MHZ(4);
			break;
		case 1: //HOSC
			src_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ);
			break;
		case 2: //Corepll
			src_freq_hz = cmu_control_get_corepll(dev);
			if(src_freq_hz < 0) {
				result = -1;
			}
			break;	
		default: 
			result = -1;
			break;
	}

	if(result != 0) {
		LOG_INF("get shareram clock err: %d\n", clk_src);
		*rate = 0;
		return result;
	}
	
	*rate = src_freq_hz/freq_div;
	LOG_INF("shareram freq: %dHz\n", *rate);
	
	return 0;
}


/***********************************************************
* @brief: get clock rate by clock id
* @param: dev--cmu device
* @param: sys--subsys clock id, 0xff means to get cpu freq
* @param: rate--clock rate value
* @return: 0--success; others--fail
* @note:
************************************************************
**/	
static int cmu_control_get_clock_rate(const struct device *dev,
				       clock_control_subsys_t sys,
				       uint32_t *rate)
{
	uint8_t id = *(uint8_t *)sys;
	int result = 0;

	switch(id) {
		case CLOCK_ID_CPU: //get mstar clock rate
			*rate = _cmu_get_cpu_clock_rate(dev);
			break;

		case CLOCK_ID_DSP: //get dsp clock rate
			*rate = _cmu_get_dsp_clock_rate(dev);
			break;

		case MEMORY_ID_SHARERAM: //get shareram clock rate
			result = _cmu_get_sharemem_clock_rate(dev, rate);
			break;

		default:
			LOG_INF("not support to get clock rate for id(%d)\n", id);
			break;
	}

	return result;
}


/***********************************************************
* @brief: get device clock/memory clock/clksrc status
* @param: dev--cmu device
* @param: sys--subsys id
* @return: status
* @note:
************************************************************
**/	
static enum clock_control_status
cmu_control_get_status(const struct device *dev,
			      clock_control_subsys_t sys)
{
	//struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	uint8_t id = *(uint8_t *)sys;
	uint32_t addr, testbit;
	enum clock_control_status status;

	if(id > CLOCKSRC_ID_MAX_ID) {
		LOG_ERR("CMU get status fail, id: %d", id);
		return CLOCK_CONTROL_STATUS_UNKNOWN;
	}
	
	if (id <= CLOCK_ID_MAX_ID) {
		//device clock
		if (id < 32) {
			addr = CMU_DEVCLKEN0;
			testbit = id;
		} else if(id < 64){
			addr = CMU_DEVCLKEN1;
			testbit = id-32;			
		} else {
			addr = CMU_DEVCLKEN2;
			testbit = id-64;						
		}	

		if(sys_test_bit(addr, testbit) != 0) {
			status = CLOCK_CONTROL_STATUS_ON;
		} else {
			status = CLOCK_CONTROL_STATUS_OFF;
		}
	} else if(id <= MEMORY_ID_MAX_ID) {
		//memory clock
		id -= MEMORY_ID_BASE;
		if(id < 32) {
			addr = CMU_MEMCLKEN0;
			testbit = id;
		} else {
			addr = CMU_MEMCLKEN1;
			testbit = id-32;
		} 

		if(sys_test_bit(addr, testbit) != 0) {
			status = CLOCK_CONTROL_STATUS_ON;
		} else {
			status = CLOCK_CONTROL_STATUS_OFF;
		}		
	}else {
		//clock source
		switch(id) {
			case CLOCKSRC_ID_RC4M:
				//check RC4M on/off status
				#if 0
				if(((cmudig_reg->cmu_s1clkctl & CMU_S1CLKCTL_RC4M_S1EN) != 0) ||\
					  ((cmudig_reg->cmu_s1btclkctl & CMU_S1BTCLKCTL_RC4M_S1BTEN) != 0)) {
					status = CLOCK_CONTROL_STATUS_ON;
				} else {
					status = CLOCK_CONTROL_STATUS_OFF;
				}
				#else
				status = data->cmu_rc4m_ctx.clock_src_status;
				#endif
				break;

			case CLOCKSRC_ID_HOSC:
				//check HOSC on/off status
				#if 0
				if(((cmudig_reg->cmu_s1clkctl & CMU_S1CLKCTL_HOSC_S1EN) != 0) ||\
					  ((cmudig_reg->cmu_s1btclkctl & CMU_S1BTCLKCTL_HOSC_S1BTEN) != 0)) {
					status = CLOCK_CONTROL_STATUS_ON;
				} else {
					status = CLOCK_CONTROL_STATUS_OFF;
				}
				#else
				status = data->cmu_hosc_ctx.clock_src_status;
				#endif
				break;				

			case CLOCKSRC_ID_COREPLL:
				//check COREPLL on/off status
				#if 0
				if((cmualog_reg->corepll_ctl & COREPLL_CTL_COREPLLEN) != 0) {
					status = CLOCK_CONTROL_STATUS_ON;
				} else {
					status = CLOCK_CONTROL_STATUS_OFF;
				}
				#else
				status = data->cmu_corepll_ctx.clock_src_status;
				#endif
				break;					

			default:
				LOG_INF("not support now: %d", id);
				status = CLOCK_CONTROL_STATUS_UNKNOWN;
				break;
		}
	}

	LOG_INF("cmu status(id=%d): %d", id, status);
	
	return status;
}


static uint32_t _cmu_calc_clk_div(unsigned int max_freq, unsigned int need_freq)
{
	uint32_t div;

	if (max_freq > need_freq && max_freq <= (need_freq * 3 / 2)) {
		/* /1.5 */
		div = 14;
	} else if ((max_freq > 2 * need_freq) && max_freq <= (need_freq * 5 / 2)) {
		/* /2.5 */
		div = 15;
	} else {
		/* /n */
		div = (max_freq + need_freq - 1) / need_freq - 1;
		if (div > 13) {
			div = 13;
		}
	}

	return div;
}

static uint32_t _cmu_get_real_freq(unsigned int max_freq, unsigned int div)
{
	uint32_t real_rate;
	
	if (div == 14) {  /* div 1.5 */
		real_rate = max_freq * 2 / 3;
	} else if (div == 15) {	/* div 2.5 */
		real_rate = max_freq * 2 / 5;
	} else {
		real_rate = max_freq / (div + 1);		
	}

	return real_rate;
}

static void _cmu_set_ahb_div(uint32_t cpu_rate_hz)
{
#if 0
	/* ahbclk should not over 100Mhz in principle */
	if (cpu_rate_hz < (MAX_AHBCLK_MHZ-AHBCLK_MARGIN)*1000000)
		clk_set_ahb_div(1);
	else if (cpu_rate_hz < 2*(MAX_AHBCLK_MHZ-AHBCLK_MARGIN)*1000000)
		clk_set_ahb_div(2);
	else if (cpu_rate_hz < 4*(MAX_AHBCLK_MHZ-AHBCLK_MARGIN)*1000000)
		clk_set_ahb_div(4);
	else
		LOG_ERR("unsupported ahb div, cpu_rate_hz=%d", cpu_rate_hz);
#else
	clk_set_ahb_div(4);
#endif
}

static void _cmu_set_dsp_ahb_div(uint32_t dsp_rate_hz)
{
	/* ahbclk should not over 100Mhz in principle */
	if (dsp_rate_hz < MAX_AHBCLK_MHZ*1000000)
		clk_set_dsp_ahb_div(1);
	else if (dsp_rate_hz < 2*MAX_AHBCLK_MHZ*1000000)
		clk_set_dsp_ahb_div(2);
	else
		clk_set_dsp_ahb_div(4);
}

/* @brief: internal interface, set cpu clock rate, hz */
static int _cmu_set_cpu_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;
	uint8_t clksrc_id;
	uint32_t flags;
	static uint32_t old_rate_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	unsigned int hosc_hz, core_pll, val, real_rate, div, reg_val;

	hosc_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	flags = irq_lock();

	//cpu clock select from HOSC/corepll
	if(rate_hz <= hosc_hz) {
		div = _cmu_calc_clk_div(hosc_hz, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(hosc_hz, div);
		val = (div<<CMU_SYSCLK_CPUCLKDIV_SHIFT) | (1<<CMU_SYSCLK_CORECLKSRC_SHIFT);
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz) {
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		div = _cmu_calc_clk_div(core_pll, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(core_pll, div);
		val = (div<<CMU_SYSCLK_CPUCLKDIV_SHIFT) | (2<<CMU_SYSCLK_CORECLKSRC_SHIFT);
		dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;		
	} else {
		LOG_ERR("cpu rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		irq_unlock(flags);
		return -1;
	}

	if (rate_hz > old_rate_hz) {
		LOG_DBG("cpuclk inc, first div ahb then set cpuclk, rate_hz=%d, old_rate_hz=%d",
		         rate_hz, old_rate_hz);
		_cmu_set_ahb_div(rate_hz);
	}

	reg_val = cmudig_reg->cmu_sysclk & ~CMU_SYSCLK_CPUCLKDIV_MASK;
	reg_val &= ~CMU_SYSCLK_CORECLKSRC_MASK;
	reg_val |= val;
	cmudig_reg->cmu_sysclk = reg_val;

	if (rate_hz <= old_rate_hz) {
		LOG_DBG("cpuclk dec, first set cpuclk then div ahb, rate_hz=%d, old_rate_hz=%d",
		         rate_hz, old_rate_hz);
		_cmu_set_ahb_div(rate_hz);
	}

	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);	

	irq_unlock(flags);

	LOG_DBG("CPU: set rate %d Hz, real rate %d Hz, reg: 0x%08x\n",
		rate_hz, real_rate, cmudig_reg->cmu_sysclk);

	return 0;
}

static int _cmu_set_dsp_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;
	uint8_t clksrc_id;
	uint32_t flags;
	static uint32_t old_rate_hz = MHZ(COREPLL_FREQ);

	unsigned int hosc_hz, core_pll, val, real_rate, div, reg_val;

	hosc_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	flags = irq_lock();

	//dsp clock select from HOSC/corepll
	if(rate_hz <= hosc_hz) {
		div = _cmu_calc_clk_div(hosc_hz, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(hosc_hz, div);
		val = (div<<CMU_AUDDSPCLK_DSPCLKDIV_SHIFT) | (1<<CMU_AUDDSPCLK_DSPCLKSRC_SHIFT);
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz) {
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		div = _cmu_calc_clk_div(core_pll, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(core_pll, div);
		val = (div<<CMU_AUDDSPCLK_DSPCLKDIV_SHIFT) | (2<<CMU_AUDDSPCLK_DSPCLKSRC_SHIFT);
		dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;		
	} else {
		LOG_ERR("dsp rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		irq_unlock(flags);
		return -1;
	}

	if (rate_hz > old_rate_hz) {
		LOG_DBG("dspclk inc, first div ahb then set dspclk, rate_hz=%d, old_rate_hz=%d",
		         rate_hz, old_rate_hz);
		_cmu_set_dsp_ahb_div(rate_hz);
	}

	reg_val = cmudig_reg->cmu_auddspclk & ~CMU_AUDDSPCLK_DSPCLKDIV_MASK;
	reg_val &= ~CMU_AUDDSPCLK_DSPCLKSRC_MASK;
	reg_val |= (val | (1<<CMU_AUDDSPCLK_DSPTIMERCLKEN));
	cmudig_reg->cmu_auddspclk = reg_val;

	if (rate_hz <= old_rate_hz) {
		LOG_DBG("dspclk dec, first set dspclk then div ahb, rate_hz=%d, old_rate_hz=%d",
		         rate_hz, old_rate_hz);
		_cmu_set_dsp_ahb_div(rate_hz);
	}

	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);	

	irq_unlock(flags);

	LOG_DBG("DSP: set rate %d Hz, real rate %d Hz, reg: 0x%08x\n",
		rate_hz, real_rate, cmudig_reg->cmu_auddspclk);

	return 0;
}


/* @brief: internal interface, set sdcard clock rate, hz */
static int _cmu_set_sd_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;
	uint8_t clksrc_id;
	uint32_t flags;

	int core_pll, spll;
	unsigned int hosc_hz, val, real_rate, div;
	
	hosc_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	flags = irq_lock();

	/*
	* Set the RDELAY and WDELAY based on the sd clk.
	*/
	if (rate_hz < hosc_hz/16) {
		/* clock source: HOSC, 1/128, real freq: 250KHz */
		div = (hosc_hz+(128*rate_hz)-1)/(128*rate_hz);
		val = 0x40 + div-1 ;
		real_rate = hosc_hz/(128*div);
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= hosc_hz) {
		/* clock source: HOSC, real freq: 2M~32M */
		div = (hosc_hz+rate_hz-1)/rate_hz;
		val = div - 1;
		real_rate = hosc_hz/div;
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= data->cmu_spll_ctx.clock_src_freq_hz){
		/* clock source: spll, real freq: 6M~96M */
		if(data->cmu_spll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_SPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		spll = data->cmu_spll_ctx.clock_src_freq_hz;
		div = (spll+rate_hz-1)/rate_hz;
		real_rate = spll/div;
		val = (div-1)|(2<<8);
		dev_info.clock_src_id = CLOCKSRC_ID_SPLL;
	} else if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz){
		/* clock source: core_pll, real freq: corepll/16 ~ corepll */
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		div = (core_pll+rate_hz-1)/rate_hz;
		real_rate = core_pll/div;
		val = (div-1)|(1<<8);
		dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;
	} else {
		LOG_ERR("sd rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		irq_unlock(flags);
		return -1;
	}

	if(id == CLOCK_ID_SD0) {
		cmudig_reg->cmu_sd0clk = val;
	} else {
		cmudig_reg->cmu_sd1clk = val;
	}

	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);

	irq_unlock(flags);

	LOG_DBG("mmc(%d): set rate %d Hz, real rate %d Hz, reg: 0x%08x\n",
		id, rate_hz, real_rate, val);

	return 0;
}

/* @brief: internal interface, set spi clock rate, hz */
static int _cmu_set_spi_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;
	uint8_t clksrc_id;
	unsigned int hosc_hz, core_pll, val, real_rate, div;
	uint32_t flags;

	hosc_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	flags = irq_lock();

	//SPI clock use hosc/corepll/devpll
	if(rate_hz <= hosc_hz) {
		div = _cmu_calc_clk_div(hosc_hz, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(hosc_hz, div);
		val = div;
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz) {
		/* clock source: core_pll, real freq: corepll/14 ~ corepll */
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		div = _cmu_calc_clk_div(core_pll, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(core_pll, div);
		val = div|(1<<8);
		dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;		
	} else {
		LOG_ERR("spi rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		irq_unlock(flags);
		return -1;
	}

	sys_write32(val, CMU_SPI0CLK + ((id - CLOCK_ID_SPI0) * 4));

	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);	

	irq_unlock(flags);

	LOG_INF("SPI%d: set rate %d Hz, real rate %d Hz, reg: 0x%08x\n",
		id - CLOCK_ID_SPI0, rate_hz, real_rate, val);

	return 0;
}


#ifdef CONFIG_DISPLAY_LCDC

/***********************************************************
* @brief: set lcd controller clock rate
* @param: dev--cmu device
* @param: id--lcd subsys id
* @param: rate_hz--lcd controller freq(hz) expected
* @return: 0--success; else--fail
* @note:
************************************************************
**/	
static int _cmu_set_lcd_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;
	uint8_t clksrc_id;
	uint32_t real_rate, div;
	uint32_t hosc_hz, val, core_pll;
	uint32_t flags;

	hosc_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	flags = irq_lock();
	
	if (rate_hz < hosc_hz/12) {
		/* clock source: HOSC, pre div: 6 */
		div = (hosc_hz+(6*rate_hz)-1)/(6*rate_hz);
		val = (1<<4) + div-1 ;
		real_rate = hosc_hz/(6*div);
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= hosc_hz) {
		/* clock source: HOSC */
		div = (hosc_hz+rate_hz-1)/rate_hz;
		val = div - 1;
		real_rate = hosc_hz/div;
		dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	} else if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz){
		/* clock source: core_pll, real freq: corepll/12 ~ corepll */
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		div = (core_pll+rate_hz-1)/rate_hz;
		real_rate = core_pll/div;
		val = (div-1)|(1<<8);
		dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;
	} else {
		LOG_ERR("lcd rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		irq_unlock(flags);
		return -1;
	}

	cmudig_reg->cmu_lcdclk = val;

	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);	

	irq_unlock(flags);

	LOG_INF("LCD: set rate %d Hz, real rate %d Hz, lcdclk: 0x%08x\n", rate_hz, real_rate, cmudig_reg->cmu_lcdclk);

	return 0;
}
#endif /* CONFIG_DISPLAY_LCDC */


#ifdef CONFIG_DISPLAY_ENGINE

/***********************************************************
* @brief: set de controller clock rate
* @param: dev--cmu device
* @param: id--de subsys id
* @param: rate_hz--de controller freq(hz) expected
* @return: 0--success; else--fail
* @note:
************************************************************
**/	
static int _cmu_set_de_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;

	uint8_t clksrc_id;
	uint32_t real_rate, div;
	uint32_t val, core_pll;
	uint32_t flags;

	flags = irq_lock();

	if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz) {
		//use corepll as clock source
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		div = _cmu_calc_clk_div(core_pll, rate_hz) & 0xf;
		real_rate = _cmu_get_real_freq(core_pll, div);
		val = div|(1<<8);
		dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;		
	} else {
		LOG_ERR("de rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		irq_unlock(flags);
		return -1;
	}

	cmudig_reg->cmu_declk = val;
	
	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);	

	irq_unlock(flags);

	LOG_INF("DE: set rate %d Hz, real rate %d Hz, declk: 0x%08x\n", rate_hz, real_rate, cmudig_reg->cmu_declk);	

	return 0;
}
#endif /* CONFIG_DISPLAY_ENGINE */


/***********************************************************
* @brief: set timer clock rate
* @param: dev--cmu device
* @param: id--timer subsys id
* @param: idx-- timer freq idx expected, refs to spec
* 000: HOSC; 001:HOSC/24; 010: CK32K768
* 011: HOSC/24000; 100: RC32K;  101: EXT(only timer2/3)
* @return: 0--success; else--fail
* @note:
************************************************************
**/	
static int _cmu_set_timer_clock_rate(const struct device *dev, uint8_t id, uint32_t idx)
{
	struct clock_dev dev_info;

	uint32_t val, reg_addr;
	uint32_t flags;

	flags = irq_lock();

	if(id < CLOCK_ID_DSP_TIMER7) {
		reg_addr = CMU_TIMER0CLK + ((id - CLOCK_ID_TIMER0) * 4);
	} else if (id == CLOCK_ID_DSP_TIMER7){
		reg_addr = CMU_DSPTIMER7CLK;
	} else {
		reg_addr = CMU_DSPTIMER6CLK;
	}

	val = sys_read32(reg_addr) & ~(0x7);
	val |= idx;
	sys_write32(val, reg_addr);

	switch(idx) {
		case 0:
		case 1:
		case 3:
			dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
			if(0 == idx) {
				dev_info.device_true_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ);
			} else if(1==idx) {
				dev_info.device_true_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ)/32;
			} else {
				dev_info.device_true_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ)/32000;
			}
			break;

		case 2:
			dev_info.clock_src_id = CLOCKSRC_ID_CK32K768;
			dev_info.device_true_freq_hz = KHZ(32768);
			break;

		case 4:
			dev_info.clock_src_id = CLOCKSRC_ID_RC32K;
			dev_info.device_true_freq_hz = KHZ(32768);
			break;

		default:
			dev_info.clock_src_id = 0;
			dev_info.device_true_freq_hz = 0;			
			break;
	}
	
	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = dev_info.device_true_freq_hz ;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);		

	irq_unlock(flags);

	return 0;
}


/***********************************************************
* @brief: set share memory clock rate
* @param: dev--cmu device
* @param: id--share memory subsys id
* @param: rate_hz--share memory freq(hz) expected
* @return: 0--success; else--fail
* @note:
************************************************************
**/	
static int _cmu_set_sharemem_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct cmu_drv_data *data = dev->data;
	struct clock_dev dev_info;

	uint8_t clksrc_id;
	int core_pll;
	unsigned int hosc_hz, val, real_rate, div;
	uint32_t flags;
	int result = 0;
	
	hosc_hz = MHZ(CONFIG_HOSC_CLK_MHZ);

	flags = irq_lock();

	if(rate_hz <= hosc_hz) {
		/* clock source select HOSC */
		for(div=0; div<4; div++) {
			if(rate_hz >= (hosc_hz / (1<<div))) {
				break;
			}
		}

		if(div >= 4) {
			LOG_INF("sharemem clock too low: %d\n", rate_hz);
			result = -1;
		}

		if(result == 0) {
			val = (div << 28) + (1<<25);
			real_rate = hosc_hz/(1<<div);
			dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
		}
	} else if (rate_hz <= data->cmu_corepll_ctx.clock_src_freq_hz) {
		if(data->cmu_corepll_ctx.clock_src_status != CLOCK_CONTROL_STATUS_ON) {
			clksrc_id = CLOCKSRC_ID_COREPLL;
			cmu_control_on(dev, (void*)&clksrc_id);
		}
		core_pll = cmu_control_get_corepll(dev);
		for(div=0; div<4; div++) {
			if(rate_hz >= (core_pll / (1<<div))) {
				break;
			}
		}

		if(div >= 4) {
			LOG_INF("sharemem clock too low: %d\n", rate_hz);
			result = -1;
		}

		if(result == 0) {
			val = (div << 28) + (2<<25);
			real_rate = core_pll/(1<<div);
			dev_info.clock_src_id = CLOCKSRC_ID_COREPLL;
		}
	} else {
		LOG_ERR("sharemem rate_hz=%d over corepll=%d", rate_hz, data->cmu_corepll_ctx.clock_src_freq_hz);
		result = -1;
	}

	if(result == 0) {
		cmudig_reg->cmu_memclksrc0 = (cmudig_reg->cmu_memclksrc0 & ~(0x1F << 25)) | (val);

		LOG_DBG("sharemem: set rate %d Hz, real rate %d Hz, reg: 0x%08x\n",
			rate_hz, real_rate, cmudig_reg->cmu_memclksrc0);	

		dev_info.use_flag = true;
		dev_info.clock_dev_id = id;
		dev_info.device_max_freq_hz = rate_hz;
		dev_info.device_true_freq_hz = real_rate;

		_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);
	}

	irq_unlock(flags);
	
	return result;
}

static int _cmu_set_i2c_clock_rate(const struct device *dev, uint8_t id, uint32_t rate_hz)
{
	struct clock_dev dev_info;
	uint32_t flags;
	uint32_t reg_addr;
	unsigned int real_rate, div, reg_div, clock_src_hz;

	if (rate_hz == 0) {
		LOG_ERR("i2c clock para err");
		return -1;
	}

	flags = irq_lock();

	clock_src_hz = MHZ(CONFIG_HOSC_CLK_MHZ);
	div = clock_src_hz / rate_hz;
	/* i2cxclkdiv: 1,2,4,8 */
	if (div > 4) {
		reg_div = 3;
		real_rate = clock_src_hz / 8;
	} else if (div > 2) {
		reg_div = 2;
		real_rate = clock_src_hz / 4;
	} else if (div > 1) {
		reg_div = 1;
		real_rate = clock_src_hz / 2;
	} else {
		reg_div = 0;
		real_rate = clock_src_hz;
	}

	//set div
	reg_addr = CMU_I2C0CLK + ((id - CLOCK_ID_I2C0) * 4);
	sys_write32(reg_div, reg_addr);

	dev_info.clock_src_id = CLOCKSRC_ID_HOSC;
	dev_info.use_flag = true;
	dev_info.clock_dev_id = id;
	dev_info.device_max_freq_hz = rate_hz;
	dev_info.device_true_freq_hz = real_rate;

	_cmu_add_clkdev_by_devid(dev, id, 0, &dev_info);

	irq_unlock(flags);

	LOG_INF("I2C(%d): set src rate %d Hz, real src rate %d Hz, reg: 0x%08x\n",
		(id - CLOCK_ID_I2C0), rate_hz, real_rate, sys_read32(reg_addr));

	return 0;
}

/***********************************************************
* @brief: set clock rate by clock id
* @param: dev--cmu device
* @param: sys--subsys clock id, 0xff means to set cpu freq
* @param: rate--clock rate to set
* @return: 0--success; others--fail
* @note:
************************************************************
**/	
static int cmu_control_set_clock_rate(const struct device *dev,
				       clock_control_subsys_t sys,
				       clock_control_subsys_rate_t rate)
{
	uint8_t id = *(uint8_t *)sys;
	uint32_t set_freq = *(uint32_t *)rate;
	int result = 0;

	switch(id) {
		case CLOCK_ID_CPU:
			result = _cmu_set_cpu_clock_rate(dev, id, set_freq);
			break;
		case CLOCK_ID_DSP:
			result = _cmu_set_dsp_clock_rate(dev, id, set_freq);
			break;		

		case CLOCK_ID_SD0:
		case CLOCK_ID_SD1:
			result = _cmu_set_sd_clock_rate(dev, id, set_freq);
			break;

		case CLOCK_ID_SPI0:
		case CLOCK_ID_SPI2:
		case CLOCK_ID_SPI3:
			result = _cmu_set_spi_clock_rate(dev, id, set_freq);
			break;		

#ifdef CONFIG_DISPLAY_LCDC
		case CLOCK_ID_LCD:
			result = _cmu_set_lcd_clock_rate(dev, id, set_freq);
			break;
#endif		

#ifdef CONFIG_DISPLAY_ENGINE
		case CLOCK_ID_DE:
			result = _cmu_set_de_clock_rate(dev, id, set_freq);
			break;
#endif

		case CLOCK_ID_TIMER0:
		case CLOCK_ID_TIMER1:
		case CLOCK_ID_TIMER2:
		case CLOCK_ID_TIMER3:
		case CLOCK_ID_TIMER4:	
		case CLOCK_ID_TIMER5:	
		case CLOCK_ID_DSP_TIMER7:
		case CLOCK_ID_DSP_TIMER6:
			result = _cmu_set_timer_clock_rate(dev, id, set_freq);
			break;

		case MEMORY_ID_SHARERAM:
			result = _cmu_set_sharemem_clock_rate(dev, id, set_freq);
			break;

		case CLOCK_ID_I2C0:
		case CLOCK_ID_I2C1:
			result = _cmu_set_i2c_clock_rate(dev, id, set_freq);
			break;

		default: 
			LOG_INF("not support to set clock rate for id(%d)\n", id);
			result = 0;
			break;
	}

	return result;
}


uint32_t cmu_control_rc32k_set_cal_cyc(const struct device *dev, uint32_t cal_cyc)
{
	uint32_t cnt;
	uint64_t tmp = CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC;
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);	

	cmualog_reg->rc32k_cal = 0;
	cmu_control_udelay(dev, 300);

	cmualog_reg->rc32k_cal = (cal_cyc << RC32K_CAL_CALCYCLE_SHIFT) | RC32K_CAL_CALEN;
	cmu_control_udelay(dev, 300);

    /* wait calibration done */
    while (!(cmualog_reg->rc32k_cal & RC32K_CAL_CALDONE)) {
		; //empty
	}

	cnt = cmualog_reg->rc32k_count;
	if(cnt){
		cnt = tmp*cal_cyc/cnt;
	}
	
	LOG_INF("rc32k cal freq=%d, ctl=0x%x\n", cnt, \
		(cmualog_reg->rc32k_ctl & RC32K_CTL_RC32K_FRQSET_MASK)>>RC32K_CTL_RC32K_FRQSET_SHIFT);
	
	return cnt;
}


/*************************************************
* @brief: Calibrate RC32K clock
* @param: dev--cmu device
* @param: cal_result--calibration result
* @return:
* @note:
**************************************************
**/
int cmu_control_rc32k_calibrateconst(const struct device *dev, struct calibrate_param *cal_result)
{
	uint32_t freq;
	//uint32_t freqs, freqe, setf;
	//uint32_t wait_cnt;
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);		

	freq = cmu_control_rc32k_set_cal_cyc(dev, 100);
	LOG_INF("cur freq=%d\n", freq);
	#if 0
	if(freq < 32768){
		freqs = 44; 
		freqe = 63;
	}else{
		freqs = 10; 
		freqe = 44;
	}
	while(freqs < (freqe-1)){
 		setf = (freqs + freqe)/2;
		cmualog_reg->rc32k_ctl = ((cmualog_reg->rc32k_ctl & ~RC32K_CTL_RC32K_FRQSET_MASK) |\
													(setf << RC32K_CTL_RC32K_FRQSET_SHIFT));

		for(wait_cnt=0; wait_cnt<0x4000; wait_cnt++);
		
		freq = cmu_control_rc32k_set_cal_cyc(dev, 100);
		if(freq < 32768){
			freqs = setf;
		}else{
			freqe = setf;
		}
	}
	#endif

	if(cal_result != NULL) {
		if(freq) {
			cal_result->cal_freq = freq;
		} else {
			cal_result->cal_freq = 32768;
		}

		cal_result->cal_multi = (CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC/(cal_result->cal_freq));
	}

	LOG_INF("calibrate freq=%d, mul=%d, ctl=0x%x\n", cal_result->cal_freq, cal_result->cal_multi, \
		(cmualog_reg->rc32k_ctl & RC32K_CTL_RC32K_FRQSET_MASK) >> RC32K_CTL_RC32K_FRQSET_SHIFT);

	return 0;
}

/*************************************************
* @brief: Calibrate RC64M clock
* @param: dev--cmu device
* @param: cal_result--calibration result
* @return:
* @note:
**************************************************
**/
int cmu_control_rc64m_calibrateconst(const struct device *dev, struct calibrate_param *cal_result)
{
	ARG_UNUSED(cal_result);

	LOG_ERR("IC does not have rc64m");

	return 0;
}


int cmu_control_get_rc32k_calibrateconst(const struct device *dev, struct calibrate_param *cal_result)
{
	struct cmu_drv_data *data = dev->data;

	if(!cal_result) {
		return -1;
	}

	if(data->cmu_rc32k_cal.cal_freq == 0) {
		LOG_INF("RC32K cal info error!\n");
		return -1;
	}

	memcpy(cal_result, &data->cmu_rc32k_cal, sizeof(struct calibrate_param));
	return 0;
}

#define HOSC_CTL_HOSC_CAP(x)	 ((x) << HOSC_CTL_HOSC_CAP_SHIFT)

int cmu_control_set_hosc_cap(const struct device *dev, uint8_t hosc_cap)
{
	int val;

	LOG_INF("Set hosc cap %d.%d pf\n", hosc_cap / 10, hosc_cap % 10);

	val = sys_read32(HOSC_CTL);
	val &= (~HOSC_CTL_HOSC_CAP_MASK);
	val |= HOSC_CTL_HOSC_CAP(hosc_cap);

	sys_write32(val, HOSC_CTL);

	LOG_INF("HOSC_CTL:0x%08x\n", sys_read32(HOSC_CTL));

	return 0;
}

/* clock control driver api */
static struct clock_control_driver_api cmu_driver_api = {
	.udelay = cmu_control_udelay,
	.on = cmu_control_on,
	.off = cmu_control_off,
	.get_corepll = cmu_control_get_corepll,
	.get_devpll = cmu_control_get_devpll,
	.get_rate = cmu_control_get_clock_rate,
	.get_status = cmu_control_get_status,
	.set_rate = cmu_control_set_clock_rate,
	.set_rc32k_calcyc = cmu_control_rc32k_set_cal_cyc,
	.calibrate_rc32k = cmu_control_rc32k_calibrateconst,
	.calibrate_rc64m = cmu_control_rc64m_calibrateconst,
	.get_calibrate_rc32k = cmu_control_get_rc32k_calibrateconst,
	.set_hosc_cap = cmu_control_set_hosc_cap,
};


/***********************************************************
* @brief: CMU Driver initialization 
* @param: dev--cmu device
* @return: 0--success, others--fail
* @note:
************************************************************
**/
static int cmu_init(const struct device *dev)
{
	struct cmu_drv_data *data = dev->data;
	struct acts_cmu_digital *cmudig_reg = get_cmudig_reg_base(dev);
	struct acts_cmu_analog *cmualog_reg = get_cmualog_reg_base(dev);
	uint8_t clksrc_id;
	uint32_t clk_hz;

	memset(data, 0, sizeof(struct cmu_drv_data));

	//init cmu driver data
	data->cmu_rc4m_ctx.clock_src_id = CLOCKSRC_ID_RC4M;
	data->cmu_rc4m_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
	data->cmu_rc4m_ctx.clock_src_freq_hz = MHZ(4);
	data->cmu_rc4m_ctx.clock_src_cnt = 0;

	data->cmu_hosc_ctx.clock_src_id = CLOCKSRC_ID_HOSC;
	data->cmu_hosc_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
	data->cmu_hosc_ctx.clock_src_freq_hz = MHZ(CONFIG_HOSC_CLK_MHZ);
	data->cmu_hosc_ctx.clock_src_cnt = 0;

	data->cmu_corepll_ctx.clock_src_id = CLOCKSRC_ID_COREPLL;
	data->cmu_corepll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
	data->cmu_corepll_ctx.clock_src_freq_hz = MHZ(COREPLL_FREQ);
	data->cmu_corepll_ctx.clock_src_cnt = 0;

	LOG_INF("corepll fix: %dMHz", data->cmu_corepll_ctx.clock_src_freq_hz/MHZ(1));

	data->cmu_spll_ctx.clock_src_id = CLOCKSRC_ID_SPLL;
	data->cmu_spll_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
	data->cmu_spll_ctx.clock_src_freq_hz = MHZ(96);
	data->cmu_spll_ctx.clock_src_cnt = 0;

	data->cmu_spll48m_ctx.clock_src_id = CLOCKSRC_ID_SPLL48M;
	data->cmu_spll48m_ctx.clock_src_status = CLOCK_CONTROL_STATUS_OFF;
	data->cmu_spll48m_ctx.clock_src_freq_hz = MHZ(48);
	data->cmu_spll48m_ctx.clock_src_cnt = 0;

	//Enable SPLL clock
	clksrc_id = CLOCKSRC_ID_SPLL;
	cmu_control_on(dev, (void*)&clksrc_id);
	//Enable SPLL48M clock
	clksrc_id = CLOCKSRC_ID_SPLL48M;
	cmu_control_on(dev, (void*)&clksrc_id);

	//Enable HOSC and RC4M clock
	clksrc_id = CLOCKSRC_ID_RC4M;
	cmu_control_on(dev, (void*)&clksrc_id);	
	clksrc_id = CLOCKSRC_ID_HOSC;
	cmu_control_on(dev, (void*)&clksrc_id);	

	//S3 close hosc, enable S3SRAM clock and RC4M
	cmudig_reg->cmu_s3clkctl = CMU_S3CLKCTL_S3SRAMCLKON | CMU_S3CLKCTL_RC4M_S3EN;

	//select wk clk RC32K, if sel RC4M/4 ,must enable RC4M IN sleep
	cmudig_reg->cmu_pmuwkupclk = 0;

	//select gpio clk RC4M
	cmudig_reg->cmu_gpioclk = CMU_GPIOCLK_GPIOCLKSRC_RC4M;

	//rc4m_ctl set to default
	cmualog_reg->rc4m_ctl = (cmualog_reg->rc4m_ctl & ~RC4M_CTL_RC4M_FRQSET_MASK) | \
												(0x28<<RC4M_CTL_RC4M_FRQSET_SHIFT);

	//choose RC32K IBIAS max
	cmualog_reg->rc32k_ctl |= (0x3 << RC32K_CTL_RC32K_IBIAS_SHIFT);

	//calibration RC32K
	cmu_control_rc32k_calibrateconst(dev, &data->cmu_rc32k_cal);


	//set init cpu clock
	clksrc_id = CLOCK_ID_CPU;
	if(CMU_HAS_PROP(core_clock)) {
		clk_hz = MHZ(CORE_CLK_DEFAULT);
	} else {
		clk_hz = CORE_CLOCK_DEFAULT_NOT_IN_DTS;
	}
	cmu_control_set_clock_rate(dev, (void*)&clksrc_id, (void*)&clk_hz);
	cmu_control_on(dev, (void*)&clksrc_id);

	//set init spi0 clock, spi0 use corepll in boot
	clksrc_id = CLOCK_ID_SPI0;
	if(CMU_HAS_PROP(nor_clock)) {
		clk_hz = MHZ(SPINOR_CLK_DEFAULT);
	} else {
		clk_hz = SPINOR_CLOCK_DEFAULT_NOT_IN_DTS;
	}
	cmu_control_set_clock_rate(dev, (void*)&clksrc_id, (void*)&clk_hz);
	cmu_control_on(dev, (void*)&clksrc_id); 	

	//set shareram clock
	clksrc_id = MEMORY_ID_SHARERAM;

	if(CMU_HAS_PROP(shareram_clock)) {
		clk_hz = MHZ(SHARERAM_CLK_DEFAULT);
	} else {
		clk_hz = SHARERAM_CLOCK_DEFAULT_NOT_IN_DTS;
	}
	cmu_control_set_clock_rate(dev, (void*)&clksrc_id, (void*)&clk_hz);
	//enable shareram clock
	cmu_control_on(dev, (void*)&clksrc_id); 			

	clksrc_id = CLOCK_ID_DSP;
	clk_hz    = MHZ(COREPLL_FREQ);
	cmu_control_set_clock_rate(dev, (void*)&clksrc_id, (void*)&clk_hz);

	/* Initialize SDMA */
	//acts_reset_peripheral_assert(RESET_ID_SDMA);
	//clksrc_id = CLOCK_ID_SDMA;
	//cmu_control_on(dev, (void*)&clksrc_id);		
	//acts_reset_peripheral_deassert(RESET_ID_SDMA);

	/* Enable SDMA, DE access SPI0 NOR and SPI1 PSRAM */
	//sys_write32(sys_read32(SPICACHE_CTL) | BIT(10) | BIT(11), SPICACHE_CTL);
	//sys_write32(sys_read32(SPI1_CACHE_CTL) | BIT(10) | BIT(11), SPI1_CACHE_CTL);

	return 0;
}


#ifdef CONFIG_PM_DEVICE
int cmu_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		LOG_INF("cmu wakeup\n");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("cmu sleep\n");
		break;
	default:
		ret = -EINVAL;
		break;
	}
	return 0;
}
#else
#define cmu_pm_control 	NULL
#endif


/* cmu driver data */
static struct cmu_drv_data cmu_drv_data0;

/* cmu config data */
static const struct cmu_config_data cmu_config_data0 = {
	.cmua_reg_base = CMUANA_REG_BASE,
	.cmud_reg_base = CMUDIG_REG_BASE,
};


/* Clock control device define */
PM_DEVICE_DT_DEFINE(CMUNODE, cmu_pm_control);
/* Clock control DT device define */
DEVICE_DT_DEFINE(CMUNODE, &cmu_init, PM_DEVICE_DT_GET(CMUNODE),
	    &cmu_drv_data0, &cmu_config_data0,
	    PRE_KERNEL_1, 2, &cmu_driver_api);

int cmu_init_hosc(void)
{
	uint8_t hosc_cap_init;
#ifdef CONFIG_COMPENSATION_ACTS
	int result=-1;
	uint32_t cap_value = 0xFF;
#endif

#ifdef CONFIG_COMPENSATION_ACTS
	result = freq_compensation_get_cap(&cap_value);
	if(result == TRIM_CAP_READ_NO_ERROR){
		hosc_cap_init = (uint8_t)(cap_value & 0xFF);
	} else {
		hosc_cap_init = (uint8_t)CONFIG_COMPENSATION_DEFAULT_HOSC_CAP;
	}
#else
	hosc_cap_init = 100;
#endif

	cmu_control_set_hosc_cap(NULL, hosc_cap_init);

	return 0;
}

SYS_INIT(cmu_init_hosc, POST_KERNEL, 50);

