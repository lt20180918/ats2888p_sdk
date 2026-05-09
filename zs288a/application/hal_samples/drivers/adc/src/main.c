/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/logging/log.h>

#include <stdbool.h>
#include <errno.h>
#include <drivers/adc.h>
#include <soc_regs.h>
#include <drivers/dev_acts.h>

LOG_MODULE_REGISTER(adc_sample_code, LOG_LEVEL_INF);

#define PMUADCNODE	DT_NODELABEL(pmuadc)

#define SAMPLE_CNT (3)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

struct acts_adcsample_info {
	struct device *adc_dev;
	struct adc_sequence bat_sequence;
#if defined CONFIG_SOC_FALCON
	struct adc_sequence sysi_sequence;
#endif
	struct adc_sequence dc5v_sequence;
	struct adc_sequence sensor_sequence;
	struct adc_sequence lradc1_sequence;

	uint8_t bat_adcval[2];
#if defined CONFIG_SOC_FALCON
	uint8_t sysi_adcval[2];
#endif
	uint8_t dc5v_adcval[2];
	uint8_t sensor_adcval[2];
	uint8_t lradc1_adcval[2];

	uint32_t timestamp;
};

static struct acts_adcsample_info adc_sample_context;


static void sample_system_reboot(void)
{
	int err;
	int wdt_channel_id;
	const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));

	if (!device_is_ready(wdt)) {
		printk("%s: device not ready.\n", wdt->name);
		return;
	}

	struct wdt_timeout_cfg wdt_config = {
		/* Reset SoC when watchdog timer expires. */
		.flags = WDT_FLAG_RESET_SOC,

		/* Expire watchdog after max window */
		.window.min = 0,
		.window.max = WDT_MAX_WINDOW,
	};

	/* Set up watchdog callback. */
	wdt_config.callback = NULL;

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id == -ENOTSUP) {
		printk("Watchdog flag error!\n");
		return;
	}
	if (wdt_channel_id < 0) {
		printk("Watchdog install error\n");
		return;
	}

	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup error\n");
		return;
	}	
	
	/* Waiting for the SoC reset. */
	printk("Waiting for reset...\n");
	while(1) {
		k_sleep(K_MSEC(100));
	};
}


/* get battery mv */
static uint32_t bat_adc_get_voltage_mv(void)
{
	int adc_val;
    uint32_t mv;

	adc_val = adc_read(adc_sample_context.adc_dev, &adc_sample_context.bat_sequence);
	if (adc_val) {
		LOG_ERR("battery ADC read error %d", adc_val);
		return 0;
	}

	adc_val = sys_get_le16(adc_sample_context.bat_sequence.buffer);

    if (!adc_val) {
        return 0;
    }
	
    mv = adc_val*4800/(4096*4);
	LOG_INF("BATADC: 0x%04x(%dmv)", adc_val, mv);
	
    return mv;
}

#if defined CONFIG_SOC_FALCON
/* get sysi mA */
static uint32_t sysi_adc_get_current_ma(void)
{
	int adc_val;
    uint32_t mA;

	adc_val = adc_read(adc_sample_context.adc_dev, &adc_sample_context.sysi_sequence);
	if (adc_val) {
		LOG_ERR("sysi ADC read error %d", adc_val);
		return 0;
	}

	adc_val = sys_get_le16(adc_sample_context.sysi_sequence.buffer);	

    if (adc_val <= 0) {
        return 0;
    }

    mA = (adc_val + 1) * 512 / (4096*4);
	LOG_INF("SYSIADC: 0x%04x(%dma)", adc_val, mA);

    return mA;
}
#endif

#ifndef CONFIG_SOC_FALCON2
/* get dc5v mv */
static uint32_t dc5v_adc_get_voltage_mv(void)
{
	int adc_val;
    uint32_t mv;

	adc_val = adc_read(adc_sample_context.adc_dev, &adc_sample_context.dc5v_sequence);
	if (adc_val) {
		LOG_ERR("DC5V ADC read error %d", adc_val);
		return 0;
	}

	adc_val = sys_get_le16(adc_sample_context.dc5v_sequence.buffer);
    if (!adc_val) {
        return 0;
    }
	  
    mv = (adc_val + 1) * 6000 / (4096*4);
	LOG_INF("DC5VADC: 0x%04x(%dmv)", adc_val, mv);

    return mv;
}
#endif

/* get temperature */
static int16_t sensor_adc_get_temperature(void)
{
	int adc_val;
	int16_t temperature;

	adc_val = adc_read(adc_sample_context.adc_dev, &adc_sample_context.sensor_sequence);
	if (adc_val) {
		LOG_ERR("Sensor ADC read error %d", adc_val);
		return 0;
	}

	temperature = (int16_t)sys_get_le16(adc_sample_context.sensor_sequence.buffer);

	if(temperature>=0) {
		LOG_INF("Temperature: %d(%d.%d)", temperature, temperature/10, temperature%10);
	} else {
		LOG_INF("Temperature: %d(%d.%d)", temperature, temperature/10, -temperature%10);
	}
	
    return temperature;
}


/* get lradc1 val */
static uint32_t lradc1_get_val(void)
{
	int adc_val;

	adc_val = adc_read(adc_sample_context.adc_dev, &adc_sample_context.lradc1_sequence);
	if (adc_val) {
		LOG_ERR("LRADC1 ADC read error %d", adc_val);
		return 0;
	}

	adc_val = sys_get_le16(adc_sample_context.lradc1_sequence.buffer);

	LOG_INF("LRADC1: 0x%04x", adc_val);
	
    return adc_val;
}

int main(void)
{
	uint8_t test_cnt;
	struct adc_channel_cfg channel_cfg = {0};

	LOG_INF("ADC Sample Run Start!");
	
	adc_sample_context.adc_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(PMUADCNODE));
	if (!adc_sample_context.adc_dev) {
		LOG_ERR("cannot found PMUADC Device!\n");
		return -ENODEV;
	}

	LOG_INF("setup batadc channel!");
	channel_cfg.channel_id = PMUADC_ID_BATV;
	if (adc_channel_setup(adc_sample_context.adc_dev, &channel_cfg)) {
		LOG_ERR("setup batadc chan(%d) error", channel_cfg.channel_id);
		return -EFAULT;
	}

	adc_sample_context.bat_sequence.channels = BIT(PMUADC_ID_BATV);
	adc_sample_context.bat_sequence.buffer = &adc_sample_context.bat_adcval;
	adc_sample_context.bat_sequence.buffer_size = sizeof(adc_sample_context.bat_adcval);			
#if defined CONFIG_SOC_FALCON
	LOG_INF("setup sysi channel!");
	channel_cfg.channel_id = PMUADC_ID_SYSI;
	if (adc_channel_setup(adc_sample_context.adc_dev, &channel_cfg)) {
		LOG_ERR("setup sysiadc(%d) error", channel_cfg.channel_id);
		return -EFAULT;
	}
	
	adc_sample_context.sysi_sequence.channels = BIT(PMUADC_ID_SYSI);
	adc_sample_context.sysi_sequence.buffer = &adc_sample_context.sysi_adcval;
	adc_sample_context.sysi_sequence.buffer_size = sizeof(adc_sample_context.sysi_adcval);		
#endif

#ifndef CONFIG_SOC_FALCON2
	LOG_INF("setup dc5v channel!");
	channel_cfg.channel_id = PMUADC_ID_DC5V;
	if (adc_channel_setup(adc_sample_context.adc_dev, &channel_cfg)) {
		LOG_ERR("setup dc5vadc(%d) error", channel_cfg.channel_id);
		return -EFAULT;
	}	
	adc_sample_context.dc5v_sequence.channels = BIT(PMUADC_ID_DC5V);
	adc_sample_context.dc5v_sequence.buffer = &adc_sample_context.dc5v_adcval;
	adc_sample_context.dc5v_sequence.buffer_size = sizeof(adc_sample_context.dc5v_adcval);
#endif

	LOG_INF("setup sensor channel!");
	channel_cfg.channel_id = PMUADC_ID_SENSOR;
	if (adc_channel_setup(adc_sample_context.adc_dev, &channel_cfg)) {
		LOG_ERR("setup sensor chan(%d) error", channel_cfg.channel_id);
		return -EFAULT;
	}

	adc_sample_context.sensor_sequence.channels = BIT(PMUADC_ID_SENSOR);
	adc_sample_context.sensor_sequence.buffer = &adc_sample_context.sensor_adcval;
	adc_sample_context.sensor_sequence.buffer_size = sizeof(adc_sample_context.sensor_adcval);		

	LOG_INF("setup lradc1 channel!");
	channel_cfg.channel_id = PMUADC_ID_LRADC1;
	if (adc_channel_setup(adc_sample_context.adc_dev, &channel_cfg)) {
		LOG_ERR("setup lradc1(%d) error", channel_cfg.channel_id);
		return -EFAULT;
	}
	
	adc_sample_context.lradc1_sequence.channels = BIT(PMUADC_ID_LRADC1);
	adc_sample_context.lradc1_sequence.buffer = &adc_sample_context.lradc1_adcval;
	adc_sample_context.lradc1_sequence.buffer_size = sizeof(adc_sample_context.lradc1_adcval);		

#if defined CONFIG_SOC_FALCON
	//config lradc1 mfp, use wio1, the same as dvb adckey
	sys_write32(3, WIO1_CTL);
#elif defined CONFIG_SOC_EAGLE
	sys_write32(4, WIO0_CTL);
#elif defined CONFIG_SOC_FALCON2
	sys_write32(3, WIO1_CTL);
#endif

	//show adc sample out
	for(test_cnt=0; test_cnt<SAMPLE_CNT; test_cnt++) {
		bat_adc_get_voltage_mv();
		k_sleep(K_MSEC(1000));
	#if defined CONFIG_SOC_FALCON
		sysi_adc_get_current_ma();
		k_sleep(K_MSEC(1000));
	#endif
	#ifndef CONFIG_SOC_FALCON2
		dc5v_adc_get_voltage_mv();
		k_sleep(K_MSEC(1000));
	#endif
		sensor_adc_get_temperature();
		k_sleep(K_MSEC(1000));
		lradc1_get_val();
		k_sleep(K_MSEC(1000));
	}

	LOG_INF("ADC Sample Run Finish!");

	//wait reboot
	sample_system_reboot();

	return 0;
}

