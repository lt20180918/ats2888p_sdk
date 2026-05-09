/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions PMU Module implementation
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include <soc_atp.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/pmu.h>
#include <drivers/dev_acts.h>
#include <drivers/pmu.h>

#include <zephyr/logging/log.h>


LOG_MODULE_REGISTER(pmusvcc, CONFIG_PMU_LOG_LEVEL);

#if 0
/* @brief dump pmu svcc controller register */
static void dump_register(const struct device *dev)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	LOG_INF("** pmusvcc contoller register **");
	LOG_INF("         BASE: %08x", (uint32_t)pmusvcc_reg);
	LOG_INF("     BDG_SVCC: %08x", pmusvcc_reg->bdg_svcc_iadc);
	LOG_INF("    SYSTEMSET: %08x", pmusvcc_reg->system_set);
	LOG_INF("     POWERCTL: %08x", pmusvcc_reg->power_ctl);
	LOG_INF("     WAKE_CTL: %08x", pmusvcc_reg->wake_ctl);
	LOG_INF("      WAKE_PD: %08x", pmusvcc_reg->wake_pd);
	LOG_INF("   COUNTER8HZ: %08x", pmusvcc_reg->counter8hz);
	LOG_INF("     ALARM8HZ: %08x", pmusvcc_reg->alarm8hz);
}
#endif


/********************************************************
*@brief: find PMUSVCC detect device 
*@param: dev--pmusvcc device
*@param: detect_dev--detect device index
*@return: detect_param_t* or null
*@note:
*********************************************************
**/
static struct detect_param_t *pmusvcc_find_detect_dev(struct device *dev, uint8_t detect_dev)
{
	uint8_t i;
	struct pmusvcc_drv_data *ctx = dev->data;

	for (i = 0; i < PMU_DETECT_MAX_DEV; i++) {
		if (ctx->detect_devs[i].detect_dev == detect_dev) {
			return &ctx->detect_devs[i];
		}
		LOG_DBG("dev slot[%d]:%d", i, ctx->detect_devs[i].detect_dev);
	}

	return NULL;
}

/********************************************************
*@brief: driver API function: pmusvcc_get_wakeup_source 
*@param: dev--pmusvcc device
*@return: pmu wakeup pending
*@note:
*********************************************************
**/
static uint32_t get_wakeup_source(const struct device *dev)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	static uint32_t pmu_wakeup_pending;

	if (!pmu_wakeup_pending) {
		pmu_wakeup_pending = pmusvcc_reg->wake_pd;
		LOG_INF("pmu wakeup pending:0x%x", pmu_wakeup_pending);
	}

	return pmu_wakeup_pending;	
}

/* @brief return the wakeup setting by system startup */
static uint32_t get_wakeup_setting(const struct device *dev)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	static uint32_t pmu_wakeup_ctl;

	if (!pmu_wakeup_ctl) {
		pmu_wakeup_ctl = pmusvcc_reg->wake_ctl;
		LOG_INF("pmu wakeup setting:0x%x", pmu_wakeup_ctl);
	}

	return pmu_wakeup_ctl;
}

static int set_wakeup_source_s4(const struct device *dev, uint32_t wksrc_bitmap)
{
	uint32_t key, val;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *ctx = dev->data;

	key = irq_lock();

	val = pmusvcc_reg->wake_ctl & (~0x1fff);
	if(pmuvdd_get_dc5v_status(ctx->pmuvdd_dev) == true) {
		if((wksrc_bitmap & PMU_WKSRC_S4_DC5VIN) != 0) {
			wksrc_bitmap &= ~PMU_WKSRC_S4_DC5VIN;
		}

#ifdef CONFIG_WAKEUP_DC5VLV_ENABLE
		if((wksrc_bitmap & PMU_WKSRC_S4_DC5VCMP) != 0) {
			val = (val & ~(0x3<<16)) | (CONFIG_WAKEUP_DC5VLV_LEVEL << 16);

		}
#endif		
	}

	if(pmuvdd_get_dc5v_status(ctx->pmuvdd_dev) == false) {
		if((wksrc_bitmap & PMU_WKSRC_S4_DC5VCMP) != 0) {
			wksrc_bitmap &= ~PMU_WKSRC_S4_DC5VCMP;
		}
	}	

	pmusvcc_reg->wake_ctl = val | wksrc_bitmap;

	k_busy_wait(500);

	irq_unlock(key);

	LOG_INF("set S4 wksrc: 0x%08x\n", pmusvcc_reg->wake_ctl);

	return 0;
}

/* @brief check if system wakeup by RTC alarm */
static bool check_alarm_wakeup(const struct device *dev)
{
	uint32_t wk_pd;

	wk_pd = get_wakeup_source(dev);

	if (wk_pd & WAKE_PD_ALARM8HZ_PD) {
		return true;
	}
	
	return false;
}

static int config_onoff_volt_threshold(const struct device *dev, uint8_t th_lev)
{
	unsigned int val_reg;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	if (th_lev > 3) {
		return -1;
	}

	//onoff voltage threshold
	val_reg = pmusvcc_reg->wake_ctl & (~WAKE_CTL_WIO0LV_VOL_MASK);
	pmusvcc_reg->wake_ctl = val_reg | (th_lev << WAKE_CTL_WIO0LV_VOL_SHIFT);

	k_busy_wait(300);

	return 0;
}

/* @brief config onoff key press time */
static int config_onoff_time(const struct device *dev, uint8_t val)
{
	unsigned int val_reg;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	if (val > 7) {
		return -1;
	}

	//onoff1 press time
	val_reg = pmusvcc_reg->system_set & (~SYSTEM_SET_ONOFF_PRESS_TIME_MASK);
	pmusvcc_reg->system_set = val_reg | (val << SYSTEM_SET_ONOFF_PRESS_TIME_SHIFT);

	k_busy_wait(300);

	return 0;
}

/* @brief config onoff key press reset time */
static int config_onoff_rst_time(const struct device *dev, uint8_t val)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	if (val) {
		pmusvcc_reg->system_set |= SYSTEM_SET_ONOFF_RST_TIME; /* 12s */
	} else {
		pmusvcc_reg->system_set &= ~SYSTEM_SET_ONOFF_RST_TIME; /* 8s */
	}

	k_busy_wait(300);

	return 0;
}


/* @brief configure the long press on-off key function */
static int config_onoff_function(const struct device *dev, uint8_t val, uint8_t low_high)
{
	unsigned int val_reg;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	/**
	 * ONOFF long pressed function
	 * 0: no function
	 * 1: reset
	 * 2: restart (S1 => S4 => S1)
	 * 3: reset + restart
	 */
	if (val > 3)
		return -1;

	val_reg = pmusvcc_reg->system_set &(~SYSTEM_SET_ONOFF_RST_EN_MASK);
	pmusvcc_reg->system_set = val_reg | SYSTEM_SET_ONOFF_RST_EN(val);	

	k_busy_wait(300);

	return 0;
}


/* @brief get the long press on-off key function */
static uint8_t get_onoff_function(const struct device *dev, uint8_t low_high)
{
	uint8_t key_func;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	key_func = (pmusvcc_reg->system_set & SYSTEM_SET_ONOFF_RST_EN_MASK) \
	            >> SYSTEM_SET_ONOFF_RST_EN_SHIFT;

	return key_func;
}

/* @brief get the on-off key status */
static bool get_onoff_status(const struct device *dev, uint8_t low_high)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	/* if 1 indicates that onoff key has been pressed */
	if (pmusvcc_reg->system_set & SYSTEM_SET_ONOFF_PRES)
		return true;

	return false;
}

/* @brief register notify for detect device */
static int register_notify(const struct device *dev, struct detect_param_t *param)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *ctx = dev->data;
	uint8_t i;

	if (!param) {
		return -EINVAL;
	}

	LOG_INF("reg notify: %d\n", param->detect_dev);
	
	if (param->detect_dev > PMU_DETECT_MAX_DEV) {
		LOG_ERR("Invalid monitor dev:%d", param->detect_dev);
		return -EINVAL;
	}

	for (i = 0; i < PMU_DETECT_MAX_DEV; i++) {
		/* new or update a monitor device into PMU context */
		if ((!(ctx->detect_devs[i].detect_dev))
			|| (ctx->detect_devs[i].detect_dev == param->detect_dev)) {
			ctx->detect_devs[i].detect_dev = param->detect_dev;
			ctx->detect_devs[i].cb_data = param->cb_data;
			ctx->detect_devs[i].notify = param->notify;
			break;
		} else {
			LOG_DBG("Busy slot[%d]:%d", i, ctx->detect_devs[i].detect_dev);
		}
	}

	if (i == PMU_DETECT_MAX_DEV) {
		LOG_ERR("no space for dev:0x%x", param->detect_dev);
		return -ENOMEM;
	}

	/* enable detect device interrupt and DC5V is already enabled at the stage of initialization */
	if (PMU_DETECT_DEV_ONOFF == param->detect_dev) {
#ifdef CONFIG_PMU_ONOFF_SHORT_DETECT
		pmusvcc_reg->wake_ctl |= (WAKE_CTL_SHORT_WKEN | WAKE_CTL_LONG_WKEN);
		pmuvdd_set_intmask(ctx->pmuvdd_dev, 0x3, 0x3); //onoff short/long press irq 
#else 
		pmusvcc_reg->wake_ctl |= WAKE_CTL_LONG_WKEN;
		pmuvdd_set_intmask(ctx->pmuvdd_dev, 0x3, 0x1); //onoff long press irq 
#endif
	} else if (PMU_DETECT_DEV_REMOTE == param->detect_dev) {
		pmusvcc_reg->wake_ctl |= WAKE_CTL_REMOTE_WKEN;
		pmuvdd_set_intmask(ctx->pmuvdd_dev, WAKE_CTL_REMOTE_WKEN, WAKE_CTL_REMOTE_WKEN); //remote irq
	} else if (PMU_DETECT_DEV_COUNTER8HZ == param->detect_dev) {
		pmuvdd_set_intmask(ctx->pmuvdd_dev, 1<<13, 1<<13); //counter8hz irq
	}

	LOG_INF("pmu register dev ok:%d", param->detect_dev);

	return 0;
}

/* @brief unregister notify for detect device */
static int unregister_notify(const struct device *dev, uint8_t detect_dev)
{
	//struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *ctx = dev->data;

	uint8_t i;
	uint32_t key;

	for (i = 0; i < PMU_DETECT_MAX_DEV; i++) {
		if (ctx->detect_devs[i].detect_dev == detect_dev) {
			key = irq_lock();
			ctx->detect_devs[i].detect_dev = 0;
			ctx->detect_devs[i].notify = 0;
			ctx->detect_devs[i].cb_data = NULL;
			irq_unlock(key);
		}
	}

	return 0;
}

/* @brief enable counter8hz */
static int enable_counter8hz(const struct device *dev)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	/* clock source select LOSC */
	if (!(pmusvcc_reg->counter8hz & COUNTER8HZ_COUNTER_EN)) {
#if ((CONFIG_RTC_CLK_SOURCE == 3) || (CONFIG_RTC_CLK_SOURCE == 1))
		//clock select LOSC
		pmusvcc_reg->counter8hz |= \
			(COUNTER8HZ_CLK_SEL | COUNTER8HZ_COUNTER_EN);
#else
		//clock select RC32K
		pmusvcc_reg->counter8hz &= ~COUNTER8HZ_CLK_SEL;
		pmusvcc_reg->counter8hz |= COUNTER8HZ_COUNTER_EN;
#endif
		k_busy_wait(300);
	}

	return 0;
}

/* @brief get counter8hz cycles */
static int get_counter8hz_cycle(const struct device *dev, bool is_sync)
{
#ifdef CONFIG_PMU_COUNTER8HZ_SYNC_TIMEOUT_US
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *data = dev->data;
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(data->pmuvdd_dev);

	if((pmusvcc_reg->counter8hz & COUNTER8HZ_COUNTER_EN) == 0) {
		LOG_ERR("Counter8hz not enabled!\n");
		return -1;
	}
	if (is_sync) {
		/* clear counter8hz pending */
		pmuvdd_reg->pmu_dc5v_det |= PMU_DC5V_DET_COUNTER8HZ_PD;
		/* wait a new counter8hz pending */
		uint32_t cur_time = k_cycle_get_32();
		while (!(pmuvdd_reg->pmu_dc5v_det & PMU_DC5V_DET_COUNTER8HZ_PD)) {
			if (k_cyc_to_us_floor32(k_cycle_get_32() - cur_time) >=
				CONFIG_PMU_COUNTER8HZ_SYNC_TIMEOUT_US) {
				LOG_ERR("wait counter8hz pending timeout");
				return -ETIMEDOUT;
			}
			//k_sleep(K_MSEC(1));
			k_busy_wait(1000);
		}
	}

	return (pmusvcc_reg->counter8hz & COUNTER8HZ_COUNTER_VAL_MASK);	
#else
	ARG_UNUSED(dev);
	ARG_UNUSED(is_sync);
	return 0;
#endif
}

/* @brief Enable alarm8hz */
static int enable_alarm8hz(const struct device *dev, uint32_t alarm_msec)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *data = dev->data;
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(data->pmuvdd_dev);
	uint32_t alarm8hz_cycles, new_alarm8hz_cycles, reg;
	int ret;

	/* clear alarm 8Hz pending */
	if (pmusvcc_reg->wake_pd & WAKE_PD_ALARM8HZ_PD) {
		pmusvcc_reg->wake_pd |= WAKE_PD_ALARM8HZ_PD;
		k_busy_wait(300);
	}

	alarm8hz_cycles = (alarm_msec + 124) / 125;
#if (CONFIG_RTC_CLK_SOURCE == 2) // rc32k inaccurate, need calibration 
	uint32_t rc32k_freq;
	rc32k_freq = soc_rc32K_freq();
	LOG_INF("rc32k_freq=%d set 8hz=%d,", rc32k_freq, alarm8hz_cycles);
	alarm8hz_cycles = (uint64_t)alarm8hz_cycles*rc32k_freq/32768;
	LOG_INF("cal alarm8hz=%d  cur_8hz=%d\n", alarm8hz_cycles, pmusvcc_get_counter8hz_cycle(dev, false));
#endif	

	if (alarm8hz_cycles < 3) {
		LOG_ERR("invalid alarm8hz msec:%d", alarm_msec);
		return -EINVAL;
	}

	ret = get_counter8hz_cycle(dev, true);
	if (ret < 0) {
		LOG_ERR("failed to get counter8hz");
		return ret;
	}

	new_alarm8hz_cycles = ret + alarm8hz_cycles;

	/* 8Hz counter overflow */
	if (new_alarm8hz_cycles > ALARM8HZ_VAL_MAX) {
		new_alarm8hz_cycles = new_alarm8hz_cycles - ALARM8HZ_VAL_MAX;
	}
	
	reg = pmusvcc_reg->alarm8hz;

	reg &= ~ALARM8HZ_ALARM_VAL_MASK;
	reg |= (new_alarm8hz_cycles & ALARM8HZ_ALARM_VAL_MASK);

	pmusvcc_reg->alarm8hz = reg;

	pmusvcc_reg->wake_ctl |= WAKE_CTL_ALARM8HZ_WKEN;

	pmuvdd_reg->pmu_intmask |= PMU_INTMASK_ALARM8HZ_INTEN;

	k_busy_wait(300);

	return 0;
}

/* @brief disable alarm8hz */
static int disable_alarm8hz(const struct device *dev)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *data = dev->data;
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(data->pmuvdd_dev);

	/* clear alarm 8Hz pending */
	if (pmusvcc_reg->wake_pd & WAKE_PD_ALARM8HZ_PD) {
		pmusvcc_reg->wake_pd |= WAKE_PD_ALARM8HZ_PD;
		k_busy_wait(300);
	}

	pmuvdd_reg->pmu_intmask &= ~PMU_INTMASK_ALARM8HZ_INTEN;

	pmusvcc_reg->wake_ctl &= ~WAKE_CTL_ALARM8HZ_WKEN;

	pmusvcc_reg->alarm8hz &= ~ALARM8HZ_ALARM_VAL_MASK;

	k_busy_wait(300);

	return 0;
}

/* @brief get alarm8hz cycles */
static int get_alarm8hz_cycle(const struct device *dev)
{
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);

	return pmusvcc_reg->alarm8hz & ALARM8HZ_ALARM_VAL_MASK;
}

/* pmusvcc driver api */
static const struct pmusvcc_driver_api pmusvcc_driver_api = {
	.get_wk_source           = get_wakeup_source,
	.get_wk_setting          = get_wakeup_setting,
	.set_wk_source_s4        = set_wakeup_source_s4,
	.check_alarm_wakeup      = check_alarm_wakeup,
	.config_onoff_volt_threshold = config_onoff_volt_threshold,
	.config_onoff_time       = config_onoff_time,
	.config_onoff_rst_time   = config_onoff_rst_time,
	.config_onoff_function   = config_onoff_function,
	.get_onoff_function      = get_onoff_function,
	.get_onoff_status        = get_onoff_status,
	.register_notify         = register_notify,
	.unregister_notify       = unregister_notify,
	.enable_counter8hz       = enable_counter8hz,
	.get_counter8hz_cycle    = get_counter8hz_cycle,
	.enable_alarm8hz         = enable_alarm8hz,
	.disable_alarm8hz        = disable_alarm8hz,
	.get_alarm8hz_cycle      = get_alarm8hz_cycle,
};


/********************************************************
*@brief: PMUSVCC ISR 
*@param: arg--point to pmusvcc device
*@return:
*@note:
*********************************************************
**/
static void pmusvcc_isr(void *arg)
{
	struct device *dev = (struct device *)arg;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	struct pmusvcc_drv_data *data = dev->data;
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(data->pmuvdd_dev);	
	struct pmuvdd_drv_data *pmuvdd_data = data->pmuvdd_dev->data;
	struct detect_param_t *detect_param = NULL;
	uint32_t pending = pmusvcc_reg->wake_pd;

	LOG_DBG("pmu pending:0x%08x", pending);

	if (pending & WAKE_PD_REMOTE_PD) {
		/* Both REMOTE and ONOFF key are connected with WIO0.
		  * Once the ONOFF key are pressed, the REMOTE key pending will also trigger.
		  */
		if (pending & WAKE_PD_WIO0LV_PD) {
		#ifdef CONFIG_PMU_ONOFF_USE_WIO0
			detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_ONOFF);
			if (detect_param) {
				detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_PRESSED);
			}
			/* ONOFF and REMOTE key use the same WIO pin, ignore the REMOTE key pending when WIO low voltage. */
			goto out;
		#endif
		}
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_REMOTE);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_PRESSED);
		}
	} else if (pending & WAKE_PD_ONOFF_L_PD) {
		//onoff long pending
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_ONOFF);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_LONG_PRESSED);
		}
	} else if (pending & WAKE_PD_ONOFF_S_PD) {
		//onoff short pending
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_ONOFF);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_PRESSED);
		}
	} else if (pending & WAKE_PD_WIO0LV_PD) {
	#ifdef CONFIG_PMU_ONOFF_USE_WIO0
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_ONOFF);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_PRESSED);
		}
	#endif
	}

	if (pending & WAKE_PD_DC5VOUT_PD) {
		//dc5v out pending
		LOG_INF("DC5VOut PD!");
		pmuvdd_data->dc5v_status = false;
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_DC5V);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_OUT);
		}
	}

	if (pending & WAKE_PD_DC5VIN_PD) {
		//dc5v in pending
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_DC5V);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_IN);
		}
	}

#if 0
	if (pending & WAKE_PD_DC5VLV_PD) {
		LOG_INF("DC5VLV PD!");
		pmuvdd_data->dc5v_status = false;
	}
#endif

	/* check whether counter8hz pending */
	if (pmuvdd_reg->pmu_dc5v_det & PMU_DC5V_DET_COUNTER8HZ_PD) {
		/* clear counter8hz pending */
		pmuvdd_reg->pmu_dc5v_det |= PMU_DC5V_DET_COUNTER8HZ_PD;
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_COUNTER8HZ);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_TIME_ON);
		}
	}

	/* check whether alarm8hz pending */
	if (pmusvcc_reg->alarm8hz & ALARM8HZ_ALARM8HZ_PD) {
		/* clear alarm8hz pending */
		pmusvcc_reg->wake_pd |= WAKE_PD_ALARM8HZ_PD;
		detect_param = pmusvcc_find_detect_dev(dev, PMU_DETECT_DEV_ALARM8HZ);
		if (detect_param) {
			detect_param->notify(detect_param->cb_data, PMU_NOTIFY_STATE_TIME_ON);
		}
	}

out:
	if (pending) {
		pmusvcc_reg->wake_pd = pending;
	}
}


/********************************************************
*@brief: PMUSVCC initialization 
*@param: dev--pmusvcc device
*@return: 0 -- success
*@note:
*********************************************************
**/
static int pmusvcc_init(const struct device *dev)
{
	const struct pmusvcc_config_data *cfg = dev->config;
	struct pmusvcc_drv_data *data = dev->data;
	struct acts_pmu_svcc *pmusvcc_reg = get_pmusvcc_reg_base(dev);
	uint32_t reg_bdg_ctl  = pmusvcc_reg->bdg_ctl;
	uint32_t reg_wake_ctl = pmusvcc_reg->wake_ctl;

	get_wakeup_source(dev);

#ifdef CONFIG_PMU_DC5V_OUT_DETECT
	reg_wake_ctl |= WAKE_CTL_DC5VOUT_WKEN;
#endif

#ifdef CONFIG_PMU_DC5V_IN_DETECT
	reg_wake_ctl |= WAKE_CTL_DC5VIN_WKEN;
#endif

#ifdef CONFIG_PMU_ONOFF_SHORT_DETECT
	reg_wake_ctl |= WAKE_CTL_SHORT_WKEN;
#endif

#ifdef CONFIG_PMU_ONOFF_USE_WIO0
	reg_wake_ctl |= WAKE_CTL_WIO0LV_WKEN;
#endif

#if 0
	//dc5vlv set to 2.0v
	reg_wake_ctl = (reg_wake_ctl & (~WAKE_CTL_DC5VLV_VOL_MASK)) | (4<<WAKE_CTL_DC5VLV_VOL_SHIFT);
	reg_wake_ctl |= WAKE_CTL_DC5VLV_WKEN;
#endif

	pmusvcc_reg->wake_ctl = reg_wake_ctl;

	reg_bdg_ctl &= ~(BDG_CTL_TEMP_SET_MASK | BDG_CTL_TEMP_RFBGR_MASK);
	reg_bdg_ctl |= ((0x1 << BDG_CTL_TEMP_SET_SHIFT) | (0x1 << BDG_CTL_TEMP_RFBGR_SHIFT));
	pmusvcc_reg->bdg_ctl = reg_bdg_ctl;

	//clear pending
	pmusvcc_reg->wake_pd = pmusvcc_reg->wake_pd;

	soc_udelay(300);

	//note: pmuvdd device need init before pmusvcc
	data->pmuvdd_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(pmuvdd)));
	if(data->pmuvdd_dev == NULL) {
		LOG_ERR("binding pmuvdd device fail!");
		return -1;
	}

	if (cfg->irq_config) {
		cfg->irq_config();
	}

	return 0;
}


#ifdef CONFIG_PM_DEVICE
int pmusvcc_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;
	//const struct pmusvcc_config_data *cfg = device->config;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		LOG_INF("pmusvcc wakeup\n");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("pmusvcc sleep\n");
		break;
	default:
		ret = -EINVAL;
		break;
	}
	return 0;
}
#else
#define pmusvcc_pm_control 	NULL
#endif


static void pmusvcc_irq_config(void);

/* pmusvcc driver data */
static struct pmusvcc_drv_data pmusvcc_drv_data0;

/* pmusvcc config data */
static const struct pmusvcc_config_data pmusvcc_config_data0 = {
	.reg_base = PMUSVCC_REG_BASE,
	.irq_config = pmusvcc_irq_config,
};

#if DT_NODE_HAS_STATUS(PMUSVCCNODE, okay)

/* PMUSVCC pm device define */
PM_DEVICE_DT_DEFINE(PMUSVCCNODE, pmusvcc_pm_control);
/* PMUSVCC DT device define */
DEVICE_DT_DEFINE(PMUSVCCNODE, &pmusvcc_init, PM_DEVICE_DT_GET(PMUSVCCNODE),
	    &pmusvcc_drv_data0, &pmusvcc_config_data0,
	    PRE_KERNEL_1, 21, &pmusvcc_driver_api);

#endif

static void pmusvcc_irq_config(void)
{
	IRQ_CONNECT(IRQ_ID_PMU, CONFIG_PMU_IRQ_PRI,
			pmusvcc_isr,
			DEVICE_DT_GET(PMUSVCCNODE), 0);
	irq_enable(IRQ_ID_PMU);
}

