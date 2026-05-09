/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions LEOPARD family PMUVDD and PMUSVCC Implementation
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include <soc_pmu.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/sys/byteorder.h>
#include <soc_atp.h>
#include <linker/section_tags_acts.h>
#include <drivers/dev_acts.h>
#include <drivers/pmu.h>
#include <drivers/clock_control.h>


LOG_MODULE_REGISTER(pmu0, CONFIG_LOG_DEFAULT_LEVEL);


/* @brief register the function will be called when the state of monitor device change */
int soc_pmu_register_notify(struct detect_param_t *param)
{
	int result;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	result = pmusvcc_register_notify(pmsvcc_dev, param);

	return result;
}

/* @brief unregister the notify function for specified monitor device */
void soc_pmu_unregister_notify(uint8_t detect_dev)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_unregister_notify(pmsvcc_dev, detect_dev);
}

/* @brief get the current DC5V status of plug in or out */
bool soc_pmu_get_dc5v_status(void)
{
	bool status;
	const struct device * pmvdd_dev= device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));

	status = pmuvdd_get_dc5v_status(pmvdd_dev);
	
	return status;
}


/* @brief return the wakeup setting by system startup */
uint32_t soc_pmu_get_wakeup_setting(void)
{
	uint32_t wk_setting;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	wk_setting = pmusvcc_get_wakeup_setting(pmsvcc_dev);
	return wk_setting;
}

/* @brief check if system wakeup by RTC alarm */
bool soc_pmu_is_alarm_wakeup(void)
{
	bool is_alarm;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	is_alarm = pmusvcc_check_alarm_wakeup(pmsvcc_dev);
	return is_alarm;
}

void soc_pmu_config_onoffkey_threshold(uint8_t val)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_config_onoff_volt_threshold(pmsvcc_dev, val);
}

/* @brief configure the long press on-off key time */
void soc_pmu_config_onoffkey_time(uint8_t val)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_config_onoff_time(pmsvcc_dev, val);
}

/* @brief configure the on-off key reset time */
void soc_pmu_config_onoffrst_time(uint8_t val)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_config_onoff_rst_time(pmsvcc_dev, val);
}


/* @brief configure the long press on-off key time */
void soc_pmu_config_onoffkey_function(uint8_t val, uint8_t low_high)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_config_onoff_function(pmsvcc_dev, val, low_high);
}

/* check onoff 0 reset function */
void soc_pmu_check_onoff_reset_func(void)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	if(0xff == pmusvcc_get_onoff_function(pmsvcc_dev, 0)) {
		//onoff0 function disable, then set onoff0 reset function
		soc_pmu_config_onoffkey_function(0,0);
	}
}


/* @brief check if the onoff key has been pressed or not */
bool soc_pmu_is_onoff_key_pressed(uint8_t low_high)
{
	bool status;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));
	
	status = pmusvcc_get_onoff_status(pmsvcc_dev, low_high);
	
	return status;
}

#ifdef CONFIG_PMU_COUNTER8HZ_SYNC_TIMEOUT_US
/* @brief counter 8hz clock enable */
void soc_pmu_counter8hz_enable(void)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_enable_counter8hz(pmsvcc_dev);
}

/* @brief get counter8hz and the retval is by cycles */
int soc_pmu_get_counter8hz_cycles(bool is_sync)
{
	int cycles;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	cycles = pmusvcc_get_counter8hz_cycle(pmsvcc_dev, is_sync);
	
	return cycles;
}

#if (CONFIG_RTC_CLK_SOURCE == 2) 
/*@brief 8hzchcle cal to ms by rc32k 
rc32k_sum = rc32k_old + rc32k_new 
*/
 uint32_t sys_pmu_8hzcycle_to_ms(uint32_t cycle, uint32_t rc32k_sum)
{
	uint64_t  cal = cycle;
	uint32_t ms;
	ms = cal*(32768*125*2)/rc32k_sum; // cal	interval ms 
	return ms;
}

#endif

/* @brief enable PMU alarm 8hz */
int soc_pmu_alarm8hz_enable(uint32_t alarm_msec)
{
	int result; 
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));
	
	result = pmusvcc_enable_alarm8hz(pmsvcc_dev, alarm_msec);
	
	return result;
}

/* @brief disable PMU alarm8hz */
void soc_pmu_alarm8hz_disable(void)
{
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	pmusvcc_disable_alarm8hz(pmsvcc_dev);
}

/* @brief get alarm8hz cycles */
int soc_pmu_get_alarm8hz(void)
{
	int result;
	const struct device * pmsvcc_dev= device_get_binding(DEVICE_DT_NAME(PMUSVCCNODE));

	result = pmusvcc_get_alarm8hz_cycle(pmsvcc_dev);
	
	return result;
}
#endif


static uint32_t g_rc32_mul;
static uint32_t g_rc32_freq;


uint32_t soc_rc32K_mutiple_hosc(void)
{
	int result;
	struct calibrate_param param;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));
	
	if(g_rc32_mul == 0) {
		result = clock_control_get_calibrate_rc32k(clock_control_dev, &param);
		if(result == 0) {
			g_rc32_mul = param.cal_multi;
			g_rc32_freq = param.cal_freq;
		}
	}
	if(g_rc32_mul == 0)
		g_rc32_mul = (CONFIG_SYS_CLOCK_HW_CYCLES_PER_SEC/32768);


	LOG_INF("rc32_mul: %d\n", g_rc32_mul);
	return g_rc32_mul;
}

/* rc32K freq, unit is Hz */
uint32_t soc_rc32K_freq(void)
{
	int result;
	struct calibrate_param param;
	const struct device * clock_control_dev= device_get_binding(DEVICE_DT_NAME(CMUNODE));

	if(g_rc32_freq == 0) {
		result = clock_control_get_calibrate_rc32k(clock_control_dev, &param);
		if(result == 0) {
			g_rc32_mul = param.cal_multi;
			g_rc32_freq = param.cal_freq;
		}
	}

	LOG_INF("g_rc32_freq: %d\n", g_rc32_freq);
	return g_rc32_freq;
}


uint32_t soc_pmu_get_vdd_voltage(enum pmu_vdd_detect_mode mode)
{
	uint32_t volt_mv;
	const struct device * pmvdd_dev= device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));

	volt_mv = pmuvdd_get_vdd(pmvdd_dev, mode);

	return volt_mv;
}

void soc_pmu_set_vdd_voltage(uint32_t volt_mv)
{
	const struct device * pmvdd_dev= device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));

	pmuvdd_set_vdd(pmvdd_dev, volt_mv);
}

void soc_pmu_set_vd12_voltage(uint32_t volt_mv)
{
	const struct device * pmvdd_dev= device_get_binding(DEVICE_DT_NAME(PMUVDDNODE));

	pmuvdd_set_vd12(pmvdd_dev, volt_mv);
}

static void insert_sort(int16_t array[], int size)
{
	for (int i = 1; i < size; i++) {
		if (array[i] < array[i - 1]) {
			int16_t temp = array[i];
			int16_t j = i;

			while(j >= 1 && temp < array[j - 1]){
				array[j] = array[j-1];
				j--;
			}

			array[j] = temp;
        }
    }
}

#define PMUADCNODE	DT_NODELABEL(pmuadc)
#define MAX_SENSOR_MEAS_TIMES 9

/* @brief get temperature degrees (multiply 10) in centigrade and if retval is negative will get error */
int soc_pmu_get_temperature(void)
{
	static uint8_t is_pmu_temperature_init = 0;
	const struct device* adc_dev = device_get_binding(DEVICE_DT_NAME(PMUADCNODE));
	struct adc_sequence adc_data = {0};
	uint8_t adc_buf[2];
	int16_t adc_temp;
	int16_t val[MAX_SENSOR_MEAS_TIMES];
	int ret;

	if (!is_pmu_temperature_init) {
		struct adc_channel_cfg adc_cfg = {0};
		adc_cfg.channel_id = PMUADC_ID_SENSOR;
		adc_channel_setup(adc_dev, &adc_cfg);
		is_pmu_temperature_init = 1;
	}

	adc_data.channels	 = BIT(PMUADC_ID_SENSOR);
	adc_data.buffer 	 = adc_buf;
	adc_data.buffer_size = sizeof(adc_buf);

	for (int i = 0; i < MAX_SENSOR_MEAS_TIMES; i++) {
		ret = adc_read(adc_dev, &adc_data);
		if (ret) {
			LOG_ERR("ADC read temperature error %d", ret);
			return -1;
		}

		/* adc_temp: temperature multiply 10;
		* precision: 0.1degree
		*/
		val[i] = (int16_t)sys_get_le16(adc_data.buffer);
#if 0
		if(val[i]>=0) {
			LOG_INF("Temperature: %d(%d.%d)", val[i], val[i]/10, val[i]%10);
		} else {
			LOG_INF("Temperature: %d(%d.%d)", val[i], val[i]/10, -val[i]%10);
		}
#endif
	}

	insert_sort(val, MAX_SENSOR_MEAS_TIMES);
	adc_temp = (val[MAX_SENSOR_MEAS_TIMES/2 - 1]
	           + val[MAX_SENSOR_MEAS_TIMES/2]
	           + val[MAX_SENSOR_MEAS_TIMES/2 + 1])/3;
#if 0
	if(adc_temp>=0) {
		LOG_INF("Optimal Temperature: %d(%d.%d)", adc_temp, adc_temp/10, adc_temp%10);
	} else {
		LOG_INF("Optimal Temperature: %d(%d.%d)", adc_temp, adc_temp/10, -adc_temp%10);
	}
#endif

	return adc_temp;
}

