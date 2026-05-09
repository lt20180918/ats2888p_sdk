/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief DIP-Switch driver for Actions SoC.
 * DIP-Switch also named as Slide-Switch, Dial-Switch, etc.
 */

#include <errno.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/logging/log.h>
#include <soc_pmu.h>
#include <soc.h>
#include <drivers/input/input_dev.h>
#include <zephyr/drivers/pinctrl.h>
#include <drivers/adc.h>
#include <drivers/dev_acts.h>

//#define DDDBUG

LOG_MODULE_REGISTER(dipswitch, LOG_LEVEL_INF);


#define PMUADCNODE		DT_NODELABEL(pmuadc)
#define PROP(prop)		DT_PROP(DIPSWITCHNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(DIPSWITCHNODE, prop)

/* The LRADC channel for DIPSWITCH */
#define LRADC_CHAN            PROP(lradc_chan)

/* The Pin used for Key LRADC Sample */
#define PIN_NUM               PROP(pin_num)
#define PIN_MFP               PROP(pin_mfp)

/* The time interval in millisecond to polling read the PMU ADC key. */
#define POLL_INTERVAL_MS      PROP(poll_interval)

/* The stable counter of sample filter. */
#define FILTER_DEP            PROP(filter_dep)

#define KEYMAPSIZE            PROP(keymapsize)
#define DIPSWITCH_ARRAY       PROP(dipswitch_array)
#define ADCVAL_ARRAY          PROP(adcval_array)

/* The total time in millisecond to polling read the PMU ADC key. */
#define CONFIG_ADCKEY_POLL_TOTAL_MS              (1000)

#if DT_NODE_HAS_STATUS(DIPSWITCHNODE, okay)
PINCTRL_DT_DEFINE(DIPSWITCHNODE);
#endif

uint32_t dipswitch_keyvalue_array[] = DIPSWITCH_ARRAY;
uint32_t dipswitc_adcval_array[] = ADCVAL_ARRAY;

struct acts_dipswitch_data {
	const struct device *adc_dev;
	const struct device *this_dev;

#ifdef CONFIG_ADCKEY_POLL_TIMER
	struct k_timer timer;
#else
	struct k_work_delayable timer;
#endif

	struct adc_sequence sequence;
	uint8_t   adc_buf[4];

	input_notify_t  notify;

	uint32_t  scan_count;
	uint16_t  keyvalue_prev;
	uint16_t  keyvalue_stable;

	uint32_t timestamp;
	uint8_t state; /* if 1 indicates the polling delay worker is runing */
};

struct acts_dipswitch_config {
	char *device_name; 
	char *adc_name;
	uint16_t adc_chan;

	uint16_t poll_interval_ms;
	uint32_t poll_total_ms;
	uint16_t sample_filter_dep;

	uint32_t key_cnt;
	const struct pinctrl_dev_config *pinctrl;
	const uint32_t *keyvalue_maps;
    const uint32_t *adcval_maps;
};

static void _dipswitch_enable(const struct device *dipsw_dev);

static uint16_t _get_keyvalue_by_adcval(const struct acts_dipswitch_config *dipsw_config, 
	const struct acts_dipswitch_data *dipsw_data, int adcval)
{
	const uint32_t *keyvalue_map = dipsw_config->keyvalue_maps;
	const uint32_t *adcval_map = dipsw_config->adcval_maps;
	int i;
	uint16_t keyvalue = KEY_RESERVED;

	if ((!keyvalue_map) || (!adcval_map)){
        printk("dipswitch map is null!\n");
		return keyvalue;
    }

	for (i = 0; i < dipsw_config->key_cnt; i++) 
	{
		if (adcval < *adcval_map)
		{
			keyvalue = *keyvalue_map;
			break;
	    }
	    adcval_map++;
		keyvalue_map++;
	}
	
	return keyvalue;
}

static void _dipswitch_key_report(struct acts_dipswitch_data *dipsw_data, uint16_t keyvalue)
{
	struct input_value  val;
	val.keypad.type  = EV_DIPSW;
	val.keypad.code  = KEY_DIPSWITCH;
	val.keypad.value = keyvalue;
	//val.keypad.value  = keycode;
	if(dipsw_data->notify)
		dipsw_data->notify(NULL, &val);
	else{
		LOG_ERR("dipsw no notify registered\n");
	}
}

static void _dipswitch_acts_disable(const struct device *dipsw_dev, int is_stop)
{
	struct acts_dipswitch_data *dipsw_data = dipsw_dev->data;
	const struct acts_dipswitch_config *dipsw_cfg = dipsw_dev->config;
	uint32_t key;
	int err;

	printk("disable dipswitch");

	key = irq_lock();
	if (!dipsw_data->state) {
		irq_unlock(key);
		return ;
	}
	dipsw_data->state = 0;
	irq_unlock(key);

	err = pinctrl_apply_state(dipsw_cfg->pinctrl, PINCTRL_STATE_SLEEP);
	if (err < 0) {
		printk("%s: pinctrl_sleep apply failed\n", __func__);
		return;
	}

	dipsw_data->timestamp = 0;
	if(is_stop){
#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_stop(&dipsw_data->timer);
#else
	k_work_cancel_delayable(&dipsw_data->timer);
#endif
	}
}


#ifdef CONFIG_ADCKEY_POLL_TIMER
static void _dipswitch_acts_poll(struct k_timer *timer)
#else
static void _dipswitch_acts_poll(struct k_work *work)
#endif
{
#ifdef CONFIG_ADCKEY_POLL_TIMER
	struct device *dipsw_dev = k_timer_user_data_get(timer);
	struct acts_dipswitch_data *dipsw_data = dipsw_dev->data;
#else
	struct acts_dipswitch_data *dipsw_data =
			CONTAINER_OF((struct k_work_delayable *)work, struct acts_dipswitch_data, timer);
	const struct device *dipsw_dev = dipsw_data->this_dev;
#endif
	const struct acts_dipswitch_config *dipsw_config = dipsw_dev->config;

	uint16_t keyvalue, adcval;
	int ret = -1;
	bool no_key_operation = false;

	/* get adc value */
	ret = adc_read(dipsw_data->adc_dev, &dipsw_data->sequence);
	if (ret) {
		LOG_ERR("ADC read error %d", ret);
		return ;
	}

	adcval = sys_get_le16(dipsw_data->sequence.buffer);

#ifdef DDDBUG
	static int count = 0;
	count = (count+1)%500; //10s
	if(count == 0)
		printk("dipsw adcval: 0x%x\n", adcval);
#endif
	
	keyvalue = _get_keyvalue_by_adcval(dipsw_config, dipsw_data, adcval);

	// printk("dipswitch_acts_poll: 0x%x_%d\n", adcval, keyvalue);
	if (keyvalue == dipsw_data->keyvalue_stable) {
		dipsw_data->keyvalue_prev = keyvalue;
		no_key_operation = true;
		goto out;
	}

	if (keyvalue == dipsw_data->keyvalue_prev) 
	{
		dipsw_data->scan_count += 1;
		if (dipsw_data->scan_count >= dipsw_config->sample_filter_dep) 
		{
			dipsw_data->keyvalue_stable = keyvalue;
			_dipswitch_key_report(dipsw_data, dipsw_data->keyvalue_stable);
		}
	} 
	else 
	{
		dipsw_data->keyvalue_prev = keyvalue;
		dipsw_data->scan_count = 0;
	}

out:
#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_start(&dipsw_data->timer, K_MSEC(dipsw_config->poll_interval_ms), K_NO_WAIT);
#else
	k_work_reschedule(&dipsw_data->timer, K_MSEC(dipsw_config->poll_interval_ms));
#endif
}

static void _dipswitch_acts_inquiry(const struct device *dipsw_dev, struct input_value *val)
{
   struct acts_dipswitch_data *dipsw_data = dipsw_dev->data;
   const struct acts_dipswitch_config *dipsw_config = dipsw_dev->config;
   uint16_t keyvalue, adcval;
   int ret = -1;

   /* get adc value */
   ret = adc_read(dipsw_data->adc_dev, &dipsw_data->sequence);
   if (ret) {
	   LOG_ERR("ADC read error %d", ret);
	   return ;
   }

   adcval = sys_get_le16(dipsw_data->sequence.buffer);

   LOG_DBG("adc value: %0x\n", adcval);
   /* get keyvalue */
   keyvalue = _get_keyvalue_by_adcval(dipsw_config, dipsw_data, adcval);

   LOG_DBG("adcval %d, keyvalue %d\n", adcval, keyvalue);

   if (keyvalue != KEY_RESERVED)
   {
	   val->keypad.type = EV_DIPSW;
	   val->keypad.code = KEY_DIPSWITCH;
   }
   val->keypad.value = keyvalue;

}


static void _dipswitch_enable(const struct device *dipsw_dev)
{
	struct acts_dipswitch_data *dipsw_data = dipsw_dev->data;
	const struct acts_dipswitch_config *dipsw_cfg = dipsw_dev->config;
	int err;
	uint32_t key;

	LOG_INF("enable dipswitch");

	key = irq_lock();
	if (dipsw_data->state) {
		irq_unlock(key);
		return ;
	}

	err = pinctrl_apply_state(dipsw_cfg->pinctrl, PINCTRL_STATE_DEFAULT);
	if (err < 0) {
		printk("%s: pinctrl_default apply failed\n", __func__);
		irq_unlock(key);
		return;
	}

	dipsw_data->timestamp = k_uptime_get_32();

#ifdef CONFIG_ADCKEY_POLL_TIMER
	const struct acts_dipswitch_config *cfg = dipsw_dev->config;
	k_timer_start(&dipsw_data->timer, K_MSEC(cfg->poll_interval_ms), K_NO_WAIT);
#else
	err = k_work_reschedule(&dipsw_data->timer, K_NO_WAIT);
	if(err < 0) {
		printk("dipswitch enable failed, work_reschedule err: %d\n", err);
		irq_unlock(key);
		return;
	}
	
#endif
	dipsw_data->state = 1;
	irq_unlock(key);
	
	LOG_INF("dipswitch enable finished");
}

static void _dipswitch_disable(const struct device *dipsw_dev)
{
	_dipswitch_acts_disable(dipsw_dev, 1);
}

static void _dipswitch_register_notify(const struct device *dipsw_dev, input_notify_t notify)
{
	struct acts_dipswitch_data *dipsw = dipsw_dev->data;
	dipsw->notify = notify;
}

static void _dipswitch_unregister_notify(const struct device *dipsw_dev, input_notify_t notify)
{
	struct acts_dipswitch_data *dipsw = dipsw_dev->data;
	dipsw->notify = NULL;
}

__unused static int _dipswitch_acts_init(const struct device *dipsw_dev)
{
	const struct acts_dipswitch_config *dipsw_config = dipsw_dev->config;
	struct acts_dipswitch_data   *dipsw = dipsw_dev->data;

	struct adc_channel_cfg channel_cfg = {0};
	
	dipsw->adc_dev = device_get_binding(dipsw_config->adc_name);
	//dipsw->adc_dev = DEVICE_DT_GET(DT_NODELABEL(cfg->adc_name));
	if (dipsw->adc_dev == NULL) {
		printk("dipswitch: no adcdev\n");
		return -ENODEV;
	}
	
	channel_cfg.channel_id = dipsw_config->adc_chan;
	dipsw->sequence.channels = BIT(dipsw_config->adc_chan);
	//dipsw->sequence.buffer = &(dipsw->adc_buf[0]);
	dipsw->sequence.buffer = dipsw->adc_buf;
	dipsw->sequence.buffer_size = sizeof(dipsw->adc_buf);
	dipsw->this_dev = dipsw_dev;

	if (adc_channel_setup(dipsw->adc_dev, &channel_cfg)) {
		LOG_ERR("setup channel_id %d error", channel_cfg.channel_id);
		return -EFAULT;
	}

#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_init(&dipsw->timer, _dipswitch_acts_poll, NULL);
	k_timer_user_data_set(&dipsw->timer, dipsw_dev);
#else
	k_work_init_delayable(&dipsw->timer, _dipswitch_acts_poll);
#endif

	dipsw->scan_count = 0;
	dipsw->keyvalue_stable = KEY_RESERVED;
	dipsw->keyvalue_prev   = KEY_RESERVED;

	printk("device_name: %s\n", dipsw_config->device_name);
	printk("dipswitch init finished.\n");
	return 0;
}

const struct input_dev_driver_api  dipswitch_driver_api = {
	.enable  = _dipswitch_enable,
	.disable = _dipswitch_disable,
	.inquiry = _dipswitch_acts_inquiry,
	.register_notify   = _dipswitch_register_notify,
	.unregister_notify = _dipswitch_unregister_notify,
};

#if DT_NODE_HAS_STATUS(DIPSWITCHNODE, okay)
struct acts_dipswitch_data    dipswitch_data;

struct acts_dipswitch_config  dipswitch_config = 
{
	.device_name = DEVICE_DT_NAME(DIPSWITCHNODE),
	.adc_name = DEVICE_DT_NAME(PMUADCNODE),	
	.adc_chan = LRADC_CHAN,  
	.poll_interval_ms = POLL_INTERVAL_MS,
	.poll_total_ms = CONFIG_ADCKEY_POLL_TOTAL_MS,
	.sample_filter_dep = FILTER_DEP,
	
	.key_cnt = KEYMAPSIZE,
	.keyvalue_maps = dipswitch_keyvalue_array,
    .adcval_maps = dipswitc_adcval_array,
    .pinctrl = PINCTRL_DT_DEV_CONFIG_GET(DIPSWITCHNODE),
};

DEVICE_DT_DEFINE(DIPSWITCHNODE,
			&_dipswitch_acts_init, NULL,
			&dipswitch_data, &dipswitch_config,
			PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
			&dipswitch_driver_api);
#endif

