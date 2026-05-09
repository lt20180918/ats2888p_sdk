/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ADC Keyboard driver for Actions SoC
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <drivers/adc.h>
#include <drivers/input/input_dev.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <soc_pmu.h>
#include <zephyr/logging/log.h>
#include <drivers/dev_acts.h>
#include <soc.h>


LOG_MODULE_REGISTER(keyadc, CONFIG_SYS_LOG_INPUT_DEV_LEVEL);

/***********************need modify to dts config****************************************/
#define CONFIG_ADCKEY                           1

#define PMUADCNODE	DT_NODELABEL(pmuadc)
#define PROP(prop)	DT_PROP(ADCKEYNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(ADCKEYNODE, prop)


/*
ADCKEY cfg
*/

/* The LRADC channel for ADC KEY */
#define LRADC_CHAN            PROP(lradc_chan)

/* The Pin used for Key LRADC Sample */
#define PIN_NUM               PROP(pin_num)
#define PIN_MFP               PROP(pin_mfp)

/* The time interval in millisecond to polling read the PMU ADC key. */
#define POLL_INTERVAL_MS      PROP(poll_interval)

/* The stable counter of sample filter. */
#define FILTER_CNT            PROP(filter_dep)

#define KEYMAPSIZE            PROP(keymapsize)
#define KEYCODE_ARRAY         PROP(keycode_array)
#define ADCVAL_ARRAY          PROP(adcval_array)


/* The total time in millisecond to polling read the PMU ADC key. */
#define CONFIG_ADCKEY_POLL_TOTAL_MS              (1000)


/****************************************************************/

struct acts_adckey_data {
	const struct device *adc_dev;
	const struct device *this_dev;
#ifdef CONFIG_ADCKEY_POLL_TIMER
	struct k_timer timer;
#else
	struct k_work_delayable timer;
#endif
	struct adc_sequence sequence;

	uint8_t adc_buf[4];

	int scan_count;
	uint16_t prev_keycode;
	uint16_t prev_stable_keycode;

	input_notify_t notify;
	uint32_t timestamp;
	uint8_t state; /* if 1 indicates the polling delay worker is runing */

};

struct acts_adckey_config {
	char *adc_name;
	uint16_t adc_chan;

	uint16_t poll_interval_ms;
	uint16_t sample_filter_dep;

	uint32_t poll_total_ms;
    uint32_t *keycode_array;
    uint32_t *adcval_array;
    uint32_t key_cnt;
    const uint32_t *keycode_maps;
    const uint32_t *adcval_maps;
};

static void adckey_pmu_notify(void *cb_data, int state);
static void __adckey_acts_disable(const struct device *dev, int is_stop);
static void adckey_acts_disable(const struct device *dev);

/* adc_val -> key_code */
static uint16_t adckey_acts_get_keycode(const struct acts_adckey_config *cfg,
				     struct acts_adckey_data *adckey,
				     int adc_val)
{

	const uint32_t *keycode_map = cfg->keycode_maps;
	const uint32_t *adcval_map = cfg->adcval_maps;

	int i;

	if ((!keycode_map) || (!adcval_map)){
        printk("key map is null!\n");
		goto out;
    }

	for (i = 0; i < cfg->key_cnt; i++) {
		if (adc_val < *adcval_map){
			return *keycode_map;
        }
 
        adcval_map++;
		keycode_map++;
	}

out:
	return KEY_RESERVED;
}

static void adckey_acts_report_key(struct acts_adckey_data *adckey,
				   int key_code, int value)
{
	struct input_value val;

	if (adckey->notify) {
		val.keypad.type = EV_KEY;
		val.keypad.code = key_code;
		val.keypad.value = value;

		LOG_DBG("report key_code %d value %d",
			key_code, value);

		adckey->notify(NULL, &val);
	}
}


void adckey_acts_inquiry(const struct device *dev, struct input_value *val)
{
   struct acts_adckey_data *adckey = dev->data;
   const struct device *adckeydev = adckey->this_dev;
   const struct acts_adckey_config *cfg = adckeydev->config;
   uint16_t keycode, adcval;
   int ret;

   /* get adc value */
   ret = adc_read(adckey->adc_dev, &adckey->sequence);
   if (ret) {
	   LOG_ERR("ADC read error %d", ret);
	   return ;
   }

   adcval = sys_get_le16(adckey->sequence.buffer);

   LOG_DBG("adc value: %d\n", adcval);
   /* get keycode */
   keycode = adckey_acts_get_keycode(cfg, adckey, adcval);

   LOG_DBG("adcval %d, keycode %d\n", adcval, keycode);

   if (keycode != KEY_RESERVED && val->keypad.code == keycode)
   {
	   val->keypad.type = EV_KEY;
	   val->keypad.value = 1;
   }

}

#ifdef CONFIG_ADCKEY_POLL_TIMER
static void adckey_acts_poll(struct k_timer *timer)
#else
static void adckey_acts_poll(struct k_work *work)
#endif
{
#ifdef CONFIG_ADCKEY_POLL_TIMER
	struct device *dev = k_timer_user_data_get(timer);
	struct acts_adckey_data *adckey = dev->data;
#else
	struct acts_adckey_data *adckey =
			CONTAINER_OF((struct k_work_delayable *)work, struct acts_adckey_data, timer);
	const struct device *dev = adckey->this_dev;
#endif
	const struct acts_adckey_config *cfg = dev->config;
	uint16_t keycode, adcval;
	int ret;
	bool key_release = false;

	struct detect_param_t detect_param =
			{PMU_DETECT_DEV_REMOTE, adckey_pmu_notify, (void *)dev};

	/* get adc value */
	ret = adc_read(adckey->adc_dev, &adckey->sequence);
	if (ret) {
		LOG_ERR("ADC read error %d", ret);
#ifdef CONFIG_ADCKEY_POLL_TIMER
		k_timer_start(&adckey->timer, K_MSEC(cfg->poll_interval_ms), K_NO_WAIT);
#else
		k_work_reschedule(&adckey->timer, K_MSEC(cfg->poll_interval_ms));
#endif
		return ;
	}

	adcval = sys_get_le16(adckey->sequence.buffer);

	/* get keycode */
	keycode = adckey_acts_get_keycode(cfg, adckey, adcval);

	//LOG_DBG("adcval 0x%x, keycode %d", adcval, keycode);
	//printk("adcval %d[0x%x], keycode %d, mv %d\n\n", adcval, adcval, keycode, adcval*3600/(16*1024));

	/* no key is pressed or releasing */
	if (keycode == KEY_RESERVED &&
	    adckey->prev_stable_keycode == KEY_RESERVED){
	    key_release = true;
		goto out;
    }

    key_release = false;
	if (keycode == adckey->prev_keycode) {
		adckey->scan_count++;
		if (adckey->scan_count == cfg->sample_filter_dep) {
			/* previous key is released? */
			if (adckey->prev_stable_keycode != KEY_RESERVED
				&& keycode != adckey->prev_stable_keycode)
				adckey_acts_report_key(adckey,
					adckey->prev_stable_keycode, 0);

			/* a new key press? */
			if (keycode != KEY_RESERVED)
				adckey_acts_report_key(adckey, keycode, 1);

			/* clear counter for new checking */
			adckey->prev_stable_keycode = keycode;
			adckey->scan_count = 0;
		}
	} else {
		/* new key pressed? */
		adckey->prev_keycode = keycode;
		adckey->scan_count = 0;
	}

out:
	/* Only LRADC1 can trigger PMU interrupt */
	if (cfg->adc_chan != PMUADC_ID_LRADC1) {
		//k_delayed_work_submit(&adckey->timer, K_MSEC(cfg->poll_interval_ms));
#ifndef CONFIG_ADCKEY_POLL_TIMER
		k_work_reschedule(&adckey->timer, K_MSEC(cfg->poll_interval_ms));
#endif
	} else {
		if (((k_uptime_get_32() - adckey->timestamp) > cfg->poll_total_ms) && key_release) {
			__adckey_acts_disable(dev, 0);
			if (soc_pmu_register_notify(&detect_param))
				LOG_ERR("failed to register pmu notify");
		} else {
#ifdef CONFIG_ADCKEY_POLL_TIMER
			k_timer_start(&adckey->timer, K_MSEC(cfg->poll_interval_ms), K_NO_WAIT);
#else
			//k_delayed_work_submit(&adckey->timer, K_MSEC(cfg->poll_interval_ms));
			k_work_reschedule(&adckey->timer, K_MSEC(cfg->poll_interval_ms));
#endif
		}
	}
}

static void adckey_acts_enable(const struct device *dev)
{
	struct acts_adckey_data *adckey = dev->data;
	uint32_t key;

	LOG_DBG("enable adckey");

	key = irq_lock();
	if (adckey->state) {
		irq_unlock(key);
		return ;
	}
	adckey->state = 1;
	irq_unlock(key);

	adckey->timestamp = k_uptime_get_32();

#ifdef CONFIG_ADCKEY_POLL_TIMER
	const struct acts_adckey_config *cfg = dev->config;
	k_timer_start(&adckey->timer, K_MSEC(cfg->poll_interval_ms), K_NO_WAIT);
#else
	//k_delayed_work_submit(&adckey->timer, K_NO_WAIT);
	k_work_reschedule(&adckey->timer, K_NO_WAIT);
#endif
}

static void __adckey_acts_disable(const struct device *dev, int is_stop)
{
	struct acts_adckey_data *adckey = dev->data;
	uint32_t key;

	LOG_DBG("disable adckey");

	key = irq_lock();
	if (!adckey->state) {
		irq_unlock(key);
		return ;
	}
	adckey->state = 0;
	irq_unlock(key);

	adckey->timestamp = 0;
	if(is_stop){
#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_stop(&adckey->timer);
#else
	//k_delayed_work_cancel(&adckey->timer);
	k_work_cancel_delayable(&adckey->timer);
#endif
	}
}

static void adckey_acts_disable(const struct device *dev)
{
	__adckey_acts_disable(dev, 1);
}

static void adckey_acts_register_notify(const struct device *dev, input_notify_t notify)
{
	struct acts_adckey_data *adckey = dev->data;

	LOG_DBG("register notify 0x%x", (uint32_t)notify);

	adckey->notify = notify;
}

static void adckey_acts_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct acts_adckey_data *adckey = dev->data;

	LOG_DBG("unregister notify 0x%x", (uint32_t)notify);

	adckey->notify = NULL;
}

const struct input_dev_driver_api adckey_acts_driver_api = {
	.enable = adckey_acts_enable,
	.disable = adckey_acts_disable,
	.inquiry = adckey_acts_inquiry,
	.register_notify = adckey_acts_register_notify,
	.unregister_notify = adckey_acts_unregister_notify,
};

static void adckey_pmu_notify(void *cb_data, int state)
{
	struct device *dev = (struct device *)cb_data;
	LOG_INF("PMU notify state:%d", state);
	adckey_acts_enable(dev);
}

/* init adckey driver */
int adckey_acts_init(const struct device *dev)
{
	const struct acts_adckey_config *cfg = dev->config;
	struct acts_adckey_data *adckey = dev->data;
	struct adc_channel_cfg channel_cfg = {0};
	//struct detect_param_t detect_param = {PMU_DETECT_DEV_REMOTE, adckey_pmu_notify, (void *)dev};

	adckey->adc_dev = device_get_binding(cfg->adc_name);
	if (!adckey->adc_dev) {
		LOG_ERR("cannot found adc dev %s\n", cfg->adc_name);
		return -ENODEV;
	}

	channel_cfg.channel_id = cfg->adc_chan;

	uint8_t key_io_num;
	uint32_t key_lradc_mfp;

	key_io_num = PIN_NUM; //CONFIG_ADCKEY_LRADC_GPIO_NUM;
	key_lradc_mfp = PIN_MFP; //CONFIG_ADCKEY_GPIO_MFP;
	if (key_io_num < GPIO_MAX_PIN_NUM) {
		sys_write32(key_lradc_mfp, GPIO_REG_BASE + key_io_num*4);
	} else if (key_io_num < (GPIO_MAX_PIN_NUM + 5)) {
		sys_write32(key_lradc_mfp, WIO0_CTL + (key_io_num - GPIO_MAX_PIN_NUM) * 4);	
	} else {
		; //empty
	}

	printk("adckey channel id: %d\n", channel_cfg.channel_id);
	if (adc_channel_setup(adckey->adc_dev, &channel_cfg)) {
		LOG_ERR("setup channel_id %d error", channel_cfg.channel_id);
		return -EFAULT;
	}

	adckey->sequence.channels = BIT(cfg->adc_chan);
	adckey->sequence.buffer = &adckey->adc_buf[0];
	adckey->sequence.buffer_size = sizeof(adckey->adc_buf);
	adckey->this_dev = dev;
    #if 0
	if (soc_pmu_register_notify(&detect_param)) {
		LOG_ERR("failed to register pmu notify");
		return -ENXIO;
	}
    #endif

#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_init(&adckey->timer, adckey_acts_poll, NULL);
	k_timer_user_data_set(&adckey->timer, (void *)dev);
#else
	//k_delayed_work_init(&adckey->timer, adckey_acts_poll);
	k_work_init_delayable(&adckey->timer, adckey_acts_poll);
#endif

	return 0;
}

static struct acts_adckey_data adckey_acts_ddata;

uint32_t adckey_keycode_array[] = KEYCODE_ARRAY;
uint32_t adckey_adcval_array[] = ADCVAL_ARRAY;

static const struct acts_adckey_config adckey_acts_cdata = {
	.adc_name = DEVICE_DT_NAME(PMUADCNODE),
	.adc_chan = LRADC_CHAN,

	.poll_interval_ms = POLL_INTERVAL_MS,
	.poll_total_ms = CONFIG_ADCKEY_POLL_TOTAL_MS,
	.sample_filter_dep = FILTER_CNT,

	.key_cnt = KEYMAPSIZE,
    .keycode_maps = adckey_keycode_array,
    .adcval_maps = adckey_adcval_array,

};

#if DT_NODE_HAS_STATUS(ADCKEYNODE, okay)
DEVICE_DT_DEFINE(ADCKEYNODE,
			&adckey_acts_init, NULL,
		    &adckey_acts_ddata, &adckey_acts_cdata,
		    PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
		    &adckey_acts_driver_api);
#endif
