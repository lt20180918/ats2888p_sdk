/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file temperature compensation driver
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <soc.h>
#include <temp_comp.h>
#include <string.h>
#include <stdlib.h>


#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(tempcomp, CONFIG_LOG_DEFAULT_LEVEL);

#define DT_DRV_COMPAT	actions_acts_tempcomp

extern struct k_work_q k_sys_low_prio_work_q;

static void _tempcomp_set_hosc_cap(uint8_t cap)
{
	int val;

	LOG_INF("Set hosc cap %d.%d pf\n", cap / 10, cap % 10);

	val = sys_read32(HOSC_CTL);
	val &= (~HOSC_CTL_HOSC_CAP_MASK);
	val |= HOSC_CTL_HOSC_CAP(cap);

	sys_write32(val, HOSC_CTL);

	LOG_INF("HOSC_CTL:0x%08x\n", sys_read32(HOSC_CTL));
}

#if ((CONFIG_RTC_CLK_SOURCE == 3) || (CONFIG_RTC_CLK_SOURCE == 1))
static int _calibrate_losc(void)
{
	int result=-1;
	struct calibrate_param param_info;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	if(clock_control_dev != NULL) {
		result = clock_control_calibrate_losc(clock_control_dev, &param_info);
		LOG_INF("LOSC cal freq: %d\n", param_info.cal_freq);
	}
	
	return result;	
}
#endif

#ifdef CONFIG_CALIB_RC32K
static int _calibrate_rc32k(void)
{
	int result=-1;
	struct calibrate_param param_info;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	if(clock_control_dev != NULL) {
		result = clock_control_calibrate_rc32k(clock_control_dev, &param_info);
		LOG_INF("RC32K cal freq: %d\n", param_info.cal_freq);
	}
	
	return result;	
}
#endif

static void temperature_comp_handle(struct k_work *work)
{
	struct tempcomp_drv_data *data =
			CONTAINER_OF((struct k_work_delayable *)work, struct tempcomp_drv_data, timer);
	const struct device *dev = data->tempcomp_dev;
	const struct tempcomp_config_data *cfg = dev->config;
	int value;

	value = soc_pmu_get_temperature();
	if(value > 0x7FF0) {
		LOG_INF("get temperature fail!\n");
		return;
	}

	/* the unit of value is 0.1 Celsius (Example: 25 Celsius corresponds to value=250) */
	for (int i = 0; i < TYPE_TEMPCOMP_NUM; i++) {
		if (data->tempcomp_param[i].notify) {
			data->tempcomp_param[i].notify(value);
		}
	}

#ifdef CONFIG_CALIB_HOSC
	int comp = 0;
	//change to 1 degrees
	value /= 10;
	data->current_temp = value;

	if (abs(data->current_temp - data->last_temp) <= 2) {
		//温度变化不超过2度，不处理
		//k_work_reschedule(&data->timer, K_MSEC(cfg->interval_ms));
		k_work_reschedule_for_queue(&k_sys_low_prio_work_q, &data->timer, K_MSEC(cfg->interval_ms));
		return;
	}

	data->last_temp = data->current_temp;

	if (data->current_temp <= (s8_t)tempcomp_temp_array[0]) {
		//低于最低温度，按照最低温度补偿电容值
		comp = (s16_t)tempcomp_comp_array[0];
	} else if (data->current_temp >= (s8_t)tempcomp_temp_array[TEMPCOMP_LEVEL_CNT-1]) {
		//高于最高温度，按照最高温度补偿电容值
		comp = (s16_t)tempcomp_comp_array[TEMPCOMP_LEVEL_CNT-1];
	} else {
		int  i;

		for (i=0; i<(TEMPCOMP_LEVEL_CNT - 1); i++) {
			if (data->current_temp >= (s8_t)tempcomp_temp_array[i] \
					&& data->current_temp <  (s8_t)tempcomp_temp_array[i+1]) {
				/* 在两个档位之间，按照线性计算 */
				comp = (data->current_temp - (s8_t)tempcomp_temp_array[i]) *
				((s16_t)tempcomp_comp_array[i+1] - (s16_t)tempcomp_comp_array[i]) /
				((s8_t)tempcomp_temp_array[i+1] - (s8_t)tempcomp_temp_array[i]) +
				(s16_t)tempcomp_comp_array[i];
				break;
			}
		}
	}

	LOG_INF("temp %d, cap base %d comp %s%d.%d", data->current_temp, data->normal_cap,
				((comp < 0) ? "-" : ""), abs(comp) / 10, abs(comp) % 10);

	data->current_cap = data->normal_cap + comp;

	_tempcomp_set_hosc_cap(data->current_cap);
#endif

#if (CONFIG_CALIB_LOSC && ((CONFIG_RTC_CLK_SOURCE == 3) || (CONFIG_RTC_CLK_SOURCE == 1)))
	_calibrate_losc();
#endif

#ifdef CONFIG_CALIB_RC32K
	_calibrate_rc32k();
#endif

	//k_work_reschedule(&data->timer, K_MSEC(cfg->interval_ms));
	k_work_reschedule_for_queue(&k_sys_low_prio_work_q, &data->timer, K_MSEC(cfg->interval_ms));
}

static void tempcomp_dump_tbl(const struct device *dev)
{
	const struct tempcomp_config_data *cfg = dev->config;
	const int8_t *p_temp = cfg->temperature_array;
	const int16_t *p_comp = cfg->compensation_array;
	int i;

	printk("idx    temperature    compensation\n");
	for (i = 0; i < cfg->level_cnt; i++) {
		printk("%-8d%-16d%-16d\n", i, *p_temp, *p_comp);
		p_temp++;
		p_comp++;
	}
}

int tempcomp_drv_start(const struct device *dev)
{
	struct tempcomp_drv_data *data = dev->data;
	uint32_t key;

	LOG_INF("Start temperature compensation!");

	key = irq_lock();
	if (data->state) {
		irq_unlock(key);
		return 0;
	}
	
	data->state = 1;
	irq_unlock(key);

	//k_work_reschedule(&data->timer, K_NO_WAIT);
	k_work_reschedule_for_queue(&k_sys_low_prio_work_q, &data->timer, K_NO_WAIT);

	return 0;
}

int tempcomp_drv_stop(const struct device *dev)
{
	struct tempcomp_drv_data *data = dev->data;
	uint32_t key;
	
	LOG_INF("Stop temperature compensation!");
	
	key = irq_lock();
	if (!data->state) {
		irq_unlock(key);
		return 0;
	}
	
	data->state = 0;
	irq_unlock(key);
	
	k_work_cancel_delayable(&data->timer);

	return 0;
}

int tempcomp_drv_register_notify(const struct device *dev, tempcomp_notify_t notify, enum tempcomp_type_t type)
{
	struct tempcomp_drv_data *data = dev->data;

	if ((type >= TYPE_TEMPCOMP_NUM) || (notify == NULL)) {
		LOG_ERR("tempcomp register notify param err");
		return -EINVAL;
	}

	LOG_DBG("tempcomp register notify 0x%x", (uint32_t)notify);

	data->tempcomp_param[type].tempcomp_type = type;
	data->tempcomp_param[type].notify     = notify;

	if (!data->state) {
		tempcomp_drv_start(dev);
	}

	return 0;
}

int tempcomp_drv_unregister_notify(const struct device *dev, tempcomp_notify_t notify, enum tempcomp_type_t type)
{
	struct tempcomp_drv_data *data = dev->data;

	if (type >= TYPE_TEMPCOMP_NUM) {
		LOG_ERR("tempcomp unregister notify param err");
		return -EINVAL;
	}

	LOG_DBG("tempcomp unregister notify 0x%x", (uint32_t)notify);

	data->tempcomp_param[type].tempcomp_type = -1;
	data->tempcomp_param[type].notify     = NULL;

	return 0;
}

/* tempcomp driver api */
static const struct tempcomp_driver_api tempcomp_driver_api = {
	.tempcomp_start = tempcomp_drv_start,
	.tempcomp_stop = tempcomp_drv_stop,
	.tempcomp_register_notify = tempcomp_drv_register_notify,
	.tempcomp_unregister_notify = tempcomp_drv_unregister_notify,
};

static int tempcomp_init(const struct device *dev)
{
	struct tempcomp_drv_data *data = dev->data;
	int value;
	
#ifdef CONFIG_COMPENSATION_ACTS
	uint32_t cap_value = 0xFF;
    int ret = 0;
#endif

	memset(data, 0, sizeof(struct tempcomp_drv_data));

#ifdef CONFIG_COMPENSATION_ACTS
	ret = freq_compensation_get_cap(&cap_value);
	if(ret == TRIM_CAP_READ_NO_ERROR){
		data->normal_cap = (uint8_t)(cap_value & 0xFF);
	} else {
		data->normal_cap = (uint8_t)CONFIG_COMPENSATION_DEFAULT_HOSC_CAP;
	}
#else
	data->normal_cap = 100;
#endif	

	LOG_INF("get hosc normal cap:%d\n",data->normal_cap);

	_tempcomp_set_hosc_cap(data->normal_cap);

	data->last_temp = CAP_TEMP_NA;
	data->tempcomp_dev = dev;

	value = soc_pmu_get_temperature();
	if(value > 0x7FF0) {
		LOG_INF("get first temperature fail!\n");
		return -1;
	}

	tempcomp_dump_tbl(dev);

	k_work_init_delayable(&data->timer, temperature_comp_handle);

#if (CONFIG_CALIB_HOSC || CONFIG_CALIB_LOSC || CONFIG_CALIB_RC32K)
	tempcomp_drv_start(dev);
#endif

	return 0;
}

#ifdef CONFIG_PM_DEVICE
int tempcomp_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		LOG_INF("tempcomp wakeup\n");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("tempcomp sleep\n");
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
		LOG_INF("tempcomp turn off\n");
		break;
	case PM_DEVICE_ACTION_TURN_ON:
		LOG_INF("tempcomp turn on\n");
		break;		

	default:
		ret = -EINVAL;
		break;
	}
	return 0;
}
#else
#define tempcomp_pm_control 	NULL
#endif

/* tempcomp driver data */
static struct tempcomp_drv_data tempcomp_drv_data0;

/* tempcomp config data */
int8_t tempcomp_temp_array[] = TEMPERATURE_ARRAY;
int16_t tempcomp_comp_array[] = COMPENSATION_ARRAY;

static const struct tempcomp_config_data tempcomp_config_data0 = {
	.interval_ms = HANDLE_INTERVAL_MS,
	.level_cnt = TEMPCOMP_LEVEL_CNT,
	.temperature_array = tempcomp_temp_array,
	.compensation_array = tempcomp_comp_array,
};

#if DT_NODE_HAS_STATUS(TEMPCOMPNODE, okay)
/* tempcomp pm device define */
PM_DEVICE_DT_DEFINE(TEMPCOMPNODE, tempcomp_pm_control);
/* tempcomp DT device define */
DEVICE_DT_DEFINE(TEMPCOMPNODE, &tempcomp_init, PM_DEVICE_DT_GET(TEMPCOMPNODE),
	    &tempcomp_drv_data0, &tempcomp_config_data0,
	    POST_KERNEL, CONFIG_APPLICATION_INIT_PRIORITY, &tempcomp_driver_api);
#endif

