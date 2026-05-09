/*
 * Copyright (c) 2024 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief gpio hotplug driver for Actions SoC
 */

#include "linein_acts.h"


LOG_MODULE_REGISTER(linein_det, LOG_LEVEL_INF);

#if DT_NODE_HAS_STATUS(LINEINDET_NODE, okay)

PINCTRL_DT_DEFINE(LINEINDET_NODE);

struct device *gpio_det_dev;

static int _linein_det_gpio_process(struct linein_det_data *linein_data, const struct linein_det_config *linein_cfg)
{
	int ret = -1;

	ret = linein_det_aux_state_check(NULL, GPIO_VALUE);
	if(-1 != ret) {
		linein_data->aux_state = ret ? AUX_PLUGIN : AUX_PLUGOUT;
	}

	ret = linein_det_earphone_state_check(NULL, GPIO_VALUE);
	if(-1 != ret) {
		linein_data->earphone_state = ret ? EARPHONE_PLUGIN : EARPHONE_PLUGOUT;
	}

	ret = linein_det_guitar_state_check(NULL, GPIO_VALUE);
	if(-1 != ret) {
		linein_data->guitar_state = ret ? GUITAR_PLUGIN : GUITAR_PLUGOUT;
	}

	ret = linein_det_mic_state_check(NULL, GPIO_VALUE);
	if(-1 != ret) {
		linein_data->mic_state = ret ? MIC_PLUGIN : MIC_PLUGOUT;
	}

	return 0;
}

static int _linein_det_lradc_process(struct linein_det_data *linein_data, const struct linein_det_config *linein_cfg)
{
	int ret = 1;
	static int count = 0;
	uint16_t adcval;
	//bool key_release = false;
	count++;
	/* get adc value */
	for (int i = 0; i < LRADC_NUM; i++)
	{
		ret = adc_read(linein_data->adc_dev, &linein_data->sequence[i]);
		if (ret)
		{
			LOG_ERR("ADC read error %d", ret);
			return -EIO;
		}

		adcval = sys_get_le16(linein_data->sequence[i].buffer);

		
		if(0 == (count % 500)){
			printk("lradc chan: %d, adcval: 0x%x\n", linein_cfg->adc_chan[i], adcval);
		}

		ret = linein_det_aux_state_check(&linein_data->sequence[i], adcval);
		if(-1 != ret) {
			linein_data->aux_state = ret ? AUX_PLUGIN : AUX_PLUGOUT;
		}

		ret = linein_det_earphone_state_check(&linein_data->sequence[i], adcval);
		if(-1 != ret) {
			linein_data->earphone_state = ret ? EARPHONE_PLUGIN : EARPHONE_PLUGOUT;
		}

		ret = linein_det_guitar_state_check(&linein_data->sequence[i], adcval);
		if(-1 != ret) {
			linein_data->guitar_state = ret ? GUITAR_PLUGIN : GUITAR_PLUGOUT;
		}
		
		ret = linein_det_mic_state_check(&linein_data->sequence[i], adcval);
		if(-1 != ret) {
			linein_data->mic_state = ret ? MIC_PLUGIN : MIC_PLUGOUT;
		}
	}

	return 0;
}

void linein_det_notify(const struct device *dev)
{
	if(!dev)
		return;

	struct linein_det_data *linein_data = dev->data;
	const struct linein_det_config *linein_cfg = dev->config;
	struct input_value val = {0};

	if(linein_data->notify)
	{
		_linein_det_lradc_process(linein_data, linein_cfg);
		_linein_det_gpio_process(linein_data, linein_cfg);

		val.linein.state = linein_data->aux_state | linein_data->earphone_state | linein_data->guitar_state | linein_data->mic_state;

		linein_data->notify((struct device *)dev, &val);
	}
}

#ifdef LINEIN_DET_LRADC_POLL_TIMER
static void _linein_det_poll(struct k_timer *timer)
#else
static void _linein_det_poll(struct k_work *work)
#endif
{
#ifdef LINEIN_DET_LRADC_POLL_TIMER
	struct device *dev = k_timer_user_data_get(timer);
	struct linein_det_data *linein_data = dev->data;
#else
	struct linein_det_data *linein_data =
		CONTAINER_OF((struct k_work_delayable *)work, struct linein_det_data, timer);
	const struct device *dev = linein_data->linein_dev;
#endif
	const struct linein_det_config *linein_cfg = dev->config;
	int ret = 0;
	//bool key_release = false;

	/*hotplug detection using LRADC*/
	ret |= _linein_det_lradc_process(linein_data, linein_cfg);
	/*hotplug detection using GPIO*/
	ret |= _linein_det_gpio_process(linein_data, linein_cfg);

	if(ret && linein_data->notify)
	{
		struct input_value val = {0};
		val.linein.state = linein_data->aux_state | linein_data->earphone_state | 
							linein_data->guitar_state | linein_data->mic_state;
		linein_data->notify((struct device *)dev, &val);
	}

#ifdef LINEIN_DET_LRADC_POLL_TIMER
	k_timer_start(&linein_det_data->timer, K_MSEC(linein_cfg->poll_interval_ms), K_NO_WAIT);
#else
	k_work_reschedule(&linein_data->timer, K_MSEC(linein_cfg->poll_interval_ms));
#endif

}

/*****************************************************************************
 * device API implemention
 *****************************************************************************/
static void _linein_det_dev_enable(const struct device *dev)
{
	struct linein_det_data *linein_data = dev->data;
	const struct linein_det_config *linein_cfg = dev->config;

	uint32_t key;
	int err;
	LOG_DBG("enable linein detection");

	key = irq_lock();
	if (linein_data->state)
	{
		irq_unlock(key);
		return;
	}
	err = pinctrl_apply_state(linein_cfg->pinctrl, PINCTRL_STATE_DEFAULT);
	if (err < 0)
	{
		printk("linein det, PINCTRL_STATE_DEFAULT apply failed\n");
		irq_unlock(key);
		return;
	}
	linein_data->state = 1;
	irq_unlock(key);

	linein_data->timestamp = k_uptime_get_32();

	linein_det_aux_enable();
	linein_det_earphone_enable();
	linein_det_guitar_enable();
	linein_det_mic_enable();

	/*仅lradc 使用k_timer进行轮询*/
#ifdef LINEIN_DET_LRADC_POLL_TIMER
	k_timer_start(&linein_det_data->timer, K_MSEC(linein_cfg->poll_interval_ms), K_NO_WAIT);
#endif
	/*lradc及gpio 使用delay_work进行轮询*/
#if defined(LINEIN_DET_LRADC_POLL_WORK) || defined(LINEIN_DET_GPIO_POLL)
	_linein_det_poll(&linein_data->timer.work);
	//k_work_reschedule(&linein_data->timer, K_NO_WAIT);
#endif
	/*仅gpio 使用中断而非轮询*/
#ifdef LINEIN_DET_GPIO_IRQ	
	_linein_det_irq_set_enabled(dev, true);
#endif
	printk("linein_det driver enabled\n");

}

static void __linein_det_dev_disable(const struct device *dev, bool is_stop)
{
	struct linein_det_data *linein_data = dev->data;
	const struct linein_det_config *linein_cfg = dev->config;
	uint32_t key;
	int err;
	LOG_DBG("disable linein detection");

	key = irq_lock();
	if (!linein_data->state)
	{
		irq_unlock(key);
		return;
	}
	err = pinctrl_apply_state(linein_cfg->pinctrl, PINCTRL_STATE_SLEEP);
	if (err < 0)
	{
		printk("linein det, PINCTRL_STATE_SLEEP apply failed\n");
		irq_unlock(key);
		return;
	}
	linein_data->state = 0;
	irq_unlock(key);

	linein_data->timestamp = 0;

	if (is_stop)
	{
		linein_det_aux_disable();
		linein_det_earphone_disable();
		linein_det_guitar_disable();
		linein_det_mic_disable();

		/*仅lradc 使用k_timer进行轮询*/
#ifdef LINEIN_DET_LRADC_POLL_TIMER
		k_timer_stop(&linein_data->timer);
#endif
		/*lradc及gpio 使用delay_work进行轮询*/
#if defined(LINEIN_DET_LRADC_POLL_WORK) || defined(LINEIN_DET_GPIO_POLL)
		k_work_cancel_delayable(&linein_data->timer);
#endif
		/*仅gpio 使用中断而非轮询*/
#ifdef LINEIN_DET_GPIO_IRQ
		_linein_det_irq_set_enabled(dev, false);
#endif
		printk("linein_det driver disabled\n");
	}
}

static void _linein_det_dev_disable(const struct device *dev)
{
	__linein_det_dev_disable(dev, true);
}

static void _linein_det_dev_inquiry(const struct device *dev, struct input_value *val)
{
	static int count = 0;
	struct linein_det_data *linein_data = dev->data;
	val->linein.state = linein_data->guitar_state | linein_data->mic_state | linein_data->aux_state | linein_data->earphone_state;
	if(0 == count%5000) {
		printk("linein_data->aux_state: 0x%x\n", linein_data->aux_state);
		printk("linein_data->earphone_state: 0x%x\n", linein_data->earphone_state);
		printk("linein_data->mic_state: 0x%x\n", linein_data->mic_state);
		printk("linein_data->guitar_state: 0x%x\n", linein_data->guitar_state);
		printk("gpio_det_dev_inquiry: 0x%x\n", val->linein.state);
	}
	count++;
}

static void _linein_det_dev_register_notify(const struct device *dev, input_notify_t notify)
{
	struct linein_det_data *linein_data = dev->data;
	linein_data->notify = notify;
}

static void _linein_det_dev_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct linein_det_data *linein_data = dev->data;
	linein_data->notify = NULL;
}

static int _linein_det_dev_init(const struct device *dev)
{
	const struct linein_det_config *linein_cfg = dev->config;
	struct linein_det_data *linein_data = dev->data;
	linein_data->linein_dev = dev;

	/*for lradc*/
	struct adc_channel_cfg channel_cfg = {0};

	linein_data->adc_dev = device_get_binding(linein_cfg->adc_name);
	if (!linein_data->adc_dev)
	{
		LOG_ERR("cannot found adc dev %s\n", linein_cfg->adc_name);
		return -ENODEV;
	}

	/*config lradc*/
	for (int i = 0; i < LRADC_NUM; i++)
	{
		channel_cfg.channel_id = linein_cfg->adc_chan[i];
		printk("lradc channel id: %d\n", channel_cfg.channel_id);

		if (adc_channel_setup(linein_data->adc_dev, &channel_cfg))
		{
			LOG_ERR("setup channel_id %d error", channel_cfg.channel_id);
			return -EFAULT;
		}

		linein_data->sequence[i].channels = BIT(linein_cfg->adc_chan[i]);
		linein_data->sequence[i].buffer = &linein_data->adc_buf[i * LRADC_BUF_SIZE];
		linein_data->sequence[i].buffer_size = LRADC_BUF_SIZE;
	}

	linein_data->aux_state = AUX_PLUGOUT;
	linein_data->earphone_state = EARPHONE_PLUGOUT;
	linein_data->guitar_state = GUITAR_PLUGOUT;
	linein_data->mic_state = MIC_PLUGOUT;

	linein_det_aux_init();
	linein_det_earphone_init();
	linein_det_guitar_init();
	linein_det_mic_init();

#ifdef LINEIN_DET_LRADC_POLL_TIMER
	k_timer_init(&linein_data->timer, _linein_det_poll, NULL);
	k_timer_user_data_set(&linein_data->timer, (void *)dev);
#else
	k_work_init_delayable(&linein_data->timer, _linein_det_poll);
#endif

	printk("linein_det driver init finished\n");
	return 0;
}

static struct linein_det_data linein_det_data;

static uint32_t lradc_channels[] = LRADC_CHAN;

static const struct linein_det_config linein_det_config = {
	/*for lradc*/
	.adc_name = DEVICE_DT_NAME(PMUADCNODE),
	.adc_chan = lradc_channels,
	.poll_interval_ms = POLL_INTERVAL_MS,
	.poll_total_ms = CONFIG_ADCKEY_POLL_TOTAL_MS,
	.sample_filter_dep = FILTER_DEP,

	//.key_cnt = KEYMAPSIZE,
	//.dev_state_maps = dipswitch_keyvalue_array,
	//.adc_value_maps = dipswitc_adcval_array,
	
	.pinctrl = PINCTRL_DT_DEV_CONFIG_GET(LINEINDET_NODE),
};

static const struct input_dev_driver_api linein_det_driver_api = {
	.enable = _linein_det_dev_enable,
	.disable = _linein_det_dev_disable,
	.inquiry = _linein_det_dev_inquiry,
	.register_notify = _linein_det_dev_register_notify,
	.unregister_notify = _linein_det_dev_unregister_notify,
};

DEVICE_DT_DEFINE(LINEINDET_NODE, _linein_det_dev_init,
				 NULL, &linein_det_data, &linein_det_config, POST_KERNEL,
				 CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &linein_det_driver_api);
#endif
