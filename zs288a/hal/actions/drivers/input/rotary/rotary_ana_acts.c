/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Analog-Rotary driver for Actions SoC.
 */

#include "rotary_ana_acts.h"

__unused static struct adc_map adc0_map[] = INTERESTED_ADC0_MAP;
__unused static struct adc_map adc1_map[] = INTERESTED_ADC1_MAP;
__unused static struct adc_map adc2_map[] = INTERESTED_ADC2_MAP;
__unused static struct adc_map adc3_map[] = INTERESTED_ADC3_MAP;
__unused static struct adc_map adc4_map[] = INTERESTED_ADC4_MAP;
__unused static struct adc_map adc5_map[] = INTERESTED_ADC5_MAP;
__unused static struct adc_map adc6_map[] = INTERESTED_ADC6_MAP;

static uint32_t anarotary_code_array[] = ANAROTARY_CODE_ARRAY;

//#define DDDBUG

static void _rotary_ana_enable(const struct device *anarotary_dev);

static uint16_t _get_keyvalue_by_adcval(const struct interested_adc_config adc_config, int adcval)
{
	uint16_t rotary_val = INVALID_ROTARY_VAL;

	if (!adc_config.map){
        printk("rotary map is null!\n");
		return rotary_val;
    }

	for (int i = 0; i < adc_config.map_size; i++) 
	{
		if (adcval < adc_config.map[i].adc_val)
		{
			rotary_val = adc_config.map[i].rotary_val;
			break;
	    }
	}
	
	return rotary_val;
}

/*array report*/
/*use msg.ptr to send message*/
static void _rotary_ana_report(struct acts_anarotary_data *anarotary_data)
{
	if(anarotary_data->notify)
		anarotary_data->notify(NULL, anarotary_data->report_rotary_val);
	else{
		LOG_ERR("analog rotary no notify registered\n");
	}
}

static void _rotary_ana_acts_disable(const struct device *anarotary_dev, int is_stop)
{
	struct acts_anarotary_data *anarotary_data = anarotary_dev->data;
	const struct acts_anarotary_config *anarotary_cfg = anarotary_dev->config;
	uint32_t key;
	int err;

	LOG_DBG("disable analog rotary");

	key = irq_lock();
	if (!anarotary_data->state) {
		irq_unlock(key);
		return ;
	}
	anarotary_data->state = 0;
	irq_unlock(key);

	if(is_stop)
	{
#ifdef CONFIG_ADCKEY_POLL_TIMER
		k_timer_stop(&anarotary_data->timer);
#else
		k_work_cancel_delayable(&anarotary_data->timer);
#endif
		err = pinctrl_apply_state(anarotary_cfg->pinctrl, PINCTRL_STATE_SLEEP);
		if (err < 0) {
			printk("%s: pinctrl_default apply failed\n", __func__);
		}
	}
}


#ifdef CONFIG_ADCKEY_POLL_TIMER
static void _rotary_ana_acts_poll(struct k_timer *timer)
#else
static void _rotary_ana_acts_poll(struct k_work *work)
#endif
{
#ifdef CONFIG_ADCKEY_POLL_TIMER
	struct device *anarotary_dev = k_timer_user_data_get(timer);
	struct acts_anarotary_data *anarotary_data = anarotary_dev->data;
#else
	struct acts_anarotary_data *anarotary_data =
			CONTAINER_OF((struct k_work_delayable *)work, struct acts_anarotary_data, timer);
	const struct device *anarotary_dev = anarotary_data->this_dev;
#endif

	const struct acts_anarotary_config *anarotary_config = anarotary_dev->config;

	uint16_t keyval, adcval;
	int ret = -1;
	bool need_report = false;
	
#ifdef DDDBUG
	static int count = 0;
	count = (count+1)%10; //10s
#endif

	/*read adc value*/
	for(int i=0; i<anarotary_config->rotary_num; i++)
	{
		anarotary_data->sequence.channels = BIT(anarotary_data->adc_config[i].lradc_chan);
		/* get adc value */
		ret = adc_read(anarotary_data->adc_dev, &anarotary_data->sequence);
		if (ret){
			//LOG_ERR("channel%d, ADC read error %d\n", anarotary_data->adc_config[i].lradc_chan, ret);
			continue;
		}
		adcval = sys_get_le16(anarotary_data->sequence.buffer);
		LOG_DBG("channel%d adc value: %0x\n", anarotary_data->adc_config[i].lradc_chan, adcval);

		/* get key value */
		keyval = _get_keyvalue_by_adcval(anarotary_data->adc_config[i], adcval);
		LOG_DBG("channel%d, adcval: %d, keyval: %d\n", anarotary_data->adc_config[i].lradc_chan, adcval, keyval);

#ifdef DDDBUG
		if(i == 0 && count == 0){
			printk("analog rotary(%d) adcval: 0x%x\n", i, adcval);
		}
#endif

		if(INVALID_ROTARY_VAL == keyval){
			LOG_ERR("channel%d, INVALID_ROTARY_VAL\n", anarotary_data->adc_config[i].lradc_chan);
			continue;
		}

		if(anarotary_config->sample_filter_dep > 1)
		{
			if (keyval == anarotary_data->adc_config[i].keyval_stable) {
				anarotary_data->adc_config[i].keyval_prev = keyval;

				continue;
			}

			if(keyval == anarotary_data->adc_config[i].keyval_prev) 
			{
				anarotary_data->adc_config[i].scan_count += 1;
				if (anarotary_data->adc_config[i].scan_count >= anarotary_config->sample_filter_dep) 
				{
					anarotary_data->adc_config[i].keyval_stable = keyval;
					
					anarotary_data->report_rotary_val[i].keypad.value = keyval;
					
					need_report =true;
				}
			} 
			else 
			{
				anarotary_data->adc_config[i].keyval_prev = keyval;
				anarotary_data->adc_config[i].scan_count = 0;
			}
		}
		else if(anarotary_config->sample_filter_dep == 1)
		{
			anarotary_data->adc_config[i].keyval_stable = keyval;
			anarotary_data->report_rotary_val[i].keypad.value = keyval;
			need_report =true;
			
		}
	}

	if(need_report)
	{
		_rotary_ana_report(anarotary_data);
	}

#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_start(&anarotary_data->timer, K_MSEC(anarotary_config->poll_interval_ms), K_NO_WAIT);
#else 
	k_work_reschedule(&anarotary_data->timer, K_MSEC(anarotary_config->poll_interval_ms));
#endif
}

/*this API return raw lradc sampled value*/
/*application must do rotary value map itself if it invoke this API*/
static void _rotary_ana_acts_inquiry(const struct device *anarotary_dev, struct input_value *val)
{
	struct acts_anarotary_data *anarotary_data = anarotary_dev->data;
	const struct acts_anarotary_config *anarotary_config = anarotary_dev->config;
	uint16_t keyval, adcval;
	int ret = -1;

	for(int i=0; i<anarotary_config->rotary_num; i++)
	{
		anarotary_data->sequence.channels = BIT(anarotary_data->adc_config[i].lradc_chan);
		/* get adc value */
		ret = adc_read(anarotary_data->adc_dev, &anarotary_data->sequence);
		if (ret){
			LOG_ERR("channel%d, ADC read error %d", anarotary_data->adc_config[i].lradc_chan, ret);
			continue;
		}
		adcval = sys_get_le16(anarotary_data->sequence.buffer);
		LOG_DBG("channel%d adc value: %0x\n", anarotary_data->adc_config[i].lradc_chan, adcval);

		/* get keycode */
		keyval = _get_keyvalue_by_adcval(anarotary_data->adc_config[i], adcval);
		LOG_DBG("channel%d, adcval: %d, keyval: %d\n", anarotary_data->adc_config[i].lradc_chan, adcval, keyval);

		
		if (keyval != INVALID_ROTARY_VAL)
		{
			anarotary_data->report_rotary_val[i].keypad.value = keyval;
		}
	}
	val = anarotary_data->report_rotary_val;
	
}

static void _rotary_ana_enable(const struct device *anarotary_dev)
{
	struct acts_anarotary_data *anarotary_data = anarotary_dev->data;
	const struct acts_anarotary_config *anarotary_cfg = anarotary_dev->config;
	uint32_t key;
	int err;

	LOG_INF("enable analog rotary");

	err = pinctrl_apply_state(anarotary_cfg->pinctrl, PINCTRL_STATE_DEFAULT);
	if (err < 0) {
		printk("%s: pinctrl_default apply failed\n", __func__);
		return;
	}

	key = irq_lock();
	if (anarotary_data->state) {
		irq_unlock(key);
		return ;
	}
	anarotary_data->state = 1;
	irq_unlock(key);

#ifdef CONFIG_ADCKEY_POLL_TIMER
	const struct acts_anarotary_config *anarotary_config = anarotary_dev->config;
	k_timer_start(&anarotary_data->timer, K_MSEC(acts_anarotary_config->poll_interval_ms), K_NO_WAIT);
#else
	k_work_reschedule(&anarotary_data->timer, K_NO_WAIT);
#endif
}

static void _rotary_ana_disable(const struct device *anarotary_dev)
{
	_rotary_ana_acts_disable(anarotary_dev, 1);
}

static void _rotary_ana_register_notify(const struct device *anarotary_dev, input_notify_t notify)
{
	struct acts_anarotary_data *anarotary_data = anarotary_dev->data;
	anarotary_data->notify = notify;
}

static void _rotary_ana_unregister_notify(const struct device *anarotary_dev, input_notify_t notify)
{
	struct acts_anarotary_data *anarotary_data = anarotary_dev->data;
	anarotary_data->notify = NULL;
}

__unused static int _rotary_ana_acts_init(const struct device *anarotary_dev)
{
	const struct acts_anarotary_config *anarotary_config = anarotary_dev->config;
	struct acts_anarotary_data   *anarotary_data = anarotary_dev->data;

	struct adc_channel_cfg channel_cfg = {0};
	
	anarotary_data->adc_dev = device_get_binding(anarotary_config->adc_name);
	//dipsw->adc_dev = DEVICE_DT_GET(DT_NODELABEL(cfg->adc_name));
	if (anarotary_data->adc_dev == NULL) {
		printk("anarotary: no adcdev\n");
		return -ENODEV;
	}

	//anarotary_data.adc_config = mem_malloc(anarotary_config.rotary_num * sizeof(struct interested_adc_config));
	for(int i=0; i<anarotary_config->rotary_num;i++)
	{
		anarotary_data->adc_config[i].lradc_chan = anarotary_config->lradc_chan_array[i];
		anarotary_data->adc_config[i].pin_num = anarotary_config->pin_num_array[i];
		anarotary_data->adc_config[i].pin_mfp = anarotary_config->pin_mfp_array[i];
		anarotary_data->adc_config[i].map_size = ADC_MAP_SIZE;

		anarotary_data->adc_config[i].map = adc0_map;

		anarotary_data->adc_config[i].scan_count = 0;
		anarotary_data->adc_config[i].keyval_stable = INVALID_ROTARY_VAL;
		anarotary_data->adc_config[i].keyval_prev   = INVALID_ROTARY_VAL;
		anarotary_data->report_rotary_val[i].keypad.type = EV_ANA_ROTARY;
		anarotary_data->report_rotary_val[i].keypad.code = anarotary_code_array[i];
		
		channel_cfg.channel_id = anarotary_data->adc_config[i].lradc_chan;
		printk("config LRADC channel: %d\n", channel_cfg.channel_id);

		if (adc_channel_setup(anarotary_data->adc_dev, &channel_cfg)) 
		{
			LOG_ERR("setup channel_id %d error", channel_cfg.channel_id);
			return -EFAULT;
		}
#if 0
		if (anarotary_data->adc_config[i].pin_num < GPIO_MAX_PIN_NUM) {
			printk("reg write, PIN: %d, MFP: 0x%x\n", anarotary_data->adc_config[i].pin_num, anarotary_data->adc_config[i].pin_mfp);
			printk("write reg aadress: 0x%x\n", GPIO_REG_BASE + anarotary_data->adc_config[i].pin_num*4);
			sys_write32(anarotary_data->adc_config[i].pin_mfp, GPIO_REG_BASE + anarotary_data->adc_config[i].pin_num*4);
		} 
		else if (anarotary_data->adc_config[i].pin_num < (GPIO_MAX_PIN_NUM + 5)) {
			sys_write32(anarotary_data->adc_config[i].pin_mfp, WIO0_CTL + (anarotary_data->adc_config[i].pin_num - GPIO_MAX_PIN_NUM) * 4);
		}
#endif
	}
	
	anarotary_data->sequence.buffer = anarotary_data->adc_buf;
	anarotary_data->sequence.buffer_size = sizeof(anarotary_data->adc_buf);
	anarotary_data->this_dev = anarotary_dev;

#ifdef CONFIG_ADCKEY_POLL_TIMER
	k_timer_init(&anarotary_data->timer, _rotary_ana_acts_poll, NULL);
	k_timer_user_data_set(&anarotary_data->timer, anarotary_dev);
#else
	k_work_init_delayable(&anarotary_data->timer, _rotary_ana_acts_poll);
#endif

	printk("analog rotary driver init finished.\n");
	return 0;
}

const struct input_dev_driver_api  rotary_ana_driver_api = {
	.enable  = _rotary_ana_enable,
	.disable = _rotary_ana_disable,
	.inquiry = _rotary_ana_acts_inquiry,
	.register_notify   = _rotary_ana_register_notify,
	.unregister_notify = _rotary_ana_unregister_notify,
};


#if DT_NODE_HAS_STATUS(ANAROTARYNODE, okay)
static uint32_t anarotary_lradc_chan_array[] = LRADC_CHAN_ARRAY;
static uint32_t anarotary_pin_num_array[] = PIN_NUM_ARRAY;
static uint32_t anarotary_pin_mfp_array[] = PIN_MFP_ARRAY;

struct acts_anarotary_data    anarotary_data;

struct acts_anarotary_config  anarotary_config = 
{
	.adc_name = DEVICE_DT_NAME(PMUADCNODE),	
	
	.poll_interval_ms = POLL_INTERVAL_MS,
	.sample_filter_dep = FILTER_DEP,

	.rotary_num = ROTARY_NUM,
	.lradc_chan_array = anarotary_lradc_chan_array,
	.pin_mfp_array = anarotary_pin_mfp_array,
	.pin_num_array = anarotary_pin_num_array,
	.pinctrl = PINCTRL_DT_DEV_CONFIG_GET(ANAROTARYNODE),
};

DEVICE_DT_DEFINE(ANAROTARYNODE,
			&_rotary_ana_acts_init, NULL,
			&anarotary_data, &anarotary_config,
			PRE_KERNEL_2, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
			&rotary_ana_driver_api);
#endif


