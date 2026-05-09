/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions SoC On/Off Key driver
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <string.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <soc.h>
#include <drivers/input/input_dev.h>
#include <zephyr/sys/util.h>
#include <zephyr/logging/log.h>


LOG_MODULE_REGISTER(onoffkey, CONFIG_SYS_LOG_INPUT_DEV_LEVEL);


/***********************need modify to dts config****************************************/

#define CONFIG_ONOFFKEY                         1

#define PROP(prop)	              DT_PROP(ONOFFKEYNODE, prop)
#define HAS_PROP(prop)	          DT_NODE_HAS_PROP(ONOFFKEYNODE, prop)

/*
ONOFFKEY cfg
*/
/*
 * The time threshold in millisecond to estimate the on-off key press is a long time pressed.
 *   - 0: 50ms < t < 0.125s is a short pressed key press; t >= 0.125s is a long pressed key.
 *   - 1: 50ms < t < 0.25s is a short pressed key; t >= 0.25s is a long pressed key.
 *   - 2: 50ms < t < 0.5s is a short pressed key press; t >= 0.5s is a long pressed key.
 *   - 3: 50ms < t < 1s is a short pressed key press; t >= 1s is a long pressed key.
 *   - 4: 50ms < t < 1.5s is a short pressed key press; t >= 1.5s is a long pressed key.
 *   - 5: 50ms < t < 2s is a short pressed key press; t >= 2s is a long pressed key.
 *   - 6: 50ms < t < 3s is a short pressed key press; t >= 3s is a long pressed key.
 *   - 7: 50ms < t < 4s is a short pressed key press; t >= 4s is a long pressed key.
 */
#define LONGPRESS_TIME            PROP(longpress_time)

/*
 * ON-OFF key function selection.
 *   - 0: reset
 *   - 1: restart
 * - 0xff: no function
 */
#define ONOFF1KEY_FUNCTION         PROP(onoff1key_function)
#define ONOFF0KEY_FUNCTION         PROP(onoff0key_function)
#define ONOFFKEY_FUNCTION          PROP(onoffkey_function)
//#define CONFIG_ONOFF0_FUNCTION                       (0)

/*
 * ONOFF1 key reset/restart time.
 * - 0: 8S
 * - 1: 16S
 */
#define ONOFF1RST_TIME         PROP(onoff1rst_time)
#define ONOFFRST_TIME          PROP(onoffrst_time)

#define ONOFFRST_LIFT           PROP(onoffrst_lift)

/* The time interval in millisecond to polling read the PMU ADC key. */
#define POLL_INTERVAL_MS          PROP(poll_interval)

/* The stable counter for ONOFF KEY sample filter */
#define FILTER_CNT                PROP(filter_dep)

#define ONOFFKEY_VOLT_TH          PROP(volt_threshold)

/* The total time in millisecond to polling onoff ADC key */
#define CONFIG_ONOFFKEY_POLL_TOTAL_MS                  (6000)

/****************************************************************/

#define ONOFF_KEY_RESERVED (3)
#define ONOFF_KEY_CODE_INVALID (0xFF)

struct onoff_key_info {
	uint32_t poll_interval_ms;
	uint32_t poll_total_ms;
	uint32_t timestamp;
#ifdef CONFIG_ONOFF_KEY_POLL_TIMER
	struct k_timer timer;
#else
	struct k_work_delayable timer;
#endif
	input_notify_t notify;

	uint8_t sample_filter_cnt;
	uint8_t scan_count;

	uint8_t user_key_code;

	uint8_t status_check_on : 1; /* if 1 stands for the onoff key status check worker is on */
	uint8_t prev_key_stable_status : 2; /* previous onoff key stable status */
};

#if DT_NODE_HAS_STATUS(ONOFFKEYNODE, okay)

static void onoff_key_acts_report_key(struct onoff_key_info *onoff, int value)
{
	struct input_value val = {0};

	if (onoff->notify) {
		val.keypad.code = onoff->user_key_code;

		val.keypad.type = EV_KEY;

		val.keypad.value = value;
		LOG_DBG("report onoff key code:%d value:%d", val.keypad.code, value);
		onoff->notify(NULL, &val);
	}
}

static void onoff_key_acts_enable(const struct device *dev)
{
	ARG_UNUSED(dev);
}

static void onoff_key_acts_disable(const struct device *dev)
{
	ARG_UNUSED(dev);
}

void onoff_key_acts_inquiry(const struct device *dev, struct input_value *val)
{
	int value;
	struct onoff_key_info *onoff = dev->data;

	if (!soc_pmu_is_onoff_key_pressed(1)) {
		value = 0;
	} else {
		value = 1;
	}

	val->keypad.code = onoff->user_key_code;

	val->keypad.type = EV_KEY;

	val->keypad.value = value;
}

static void onoff_key_acts_register_notify(const struct device *dev, input_notify_t notify)
{
	struct onoff_key_info *onoff = dev->data;

	LOG_DBG("register notify 0x%x", (uint32_t)notify);

	onoff->notify = notify;
}

static void onoff_key_acts_unregister_notify(const struct device *dev, input_notify_t notify)
{
	struct onoff_key_info *onoff = dev->data;

	LOG_DBG("unregister notify 0x%x", (uint32_t)notify);

	onoff->notify = NULL;
}

static const struct input_dev_driver_api onoff_key_acts_driver_api = {
	.enable = onoff_key_acts_enable,
	.disable = onoff_key_acts_disable,
	.inquiry = onoff_key_acts_inquiry,
	.register_notify = onoff_key_acts_register_notify,
	.unregister_notify = onoff_key_acts_unregister_notify,
};

#ifdef CONFIG_ONOFF_KEY_POLL_TIMER
static void onoff_key_acts_poll(struct k_timer *timer)
#else
static void onoff_key_acts_poll(struct k_work *work)
#endif
{
#ifdef CONFIG_ONOFF_KEY_POLL_TIMER
	struct device *dev = k_timer_user_data_get(timer);
	struct onoff_key_info *onoff = dev->data;
#else
	struct onoff_key_info *onoff =
			CONTAINER_OF((struct k_work_delayable *)work, struct onoff_key_info, timer);
#endif

	uint8_t is_onoff_pressed = soc_pmu_is_onoff_key_pressed(1);

	LOG_DBG("onoff_pressed:%d prev_key_stable_status:%d scan_count:%d(%d)",
			is_onoff_pressed, onoff->prev_key_stable_status,
			onoff->scan_count, onoff->sample_filter_cnt);

	if (is_onoff_pressed) {
		onoff->timestamp = k_uptime_get_32();
		LOG_DBG("new timestamp:%d", onoff->timestamp);
	}

	//if (onoff->prev_key_stable_status != is_onoff_pressed) {
    if (++onoff->scan_count == onoff->sample_filter_cnt) {
        if (onoff->prev_key_stable_status != is_onoff_pressed) {
            onoff->prev_key_stable_status = is_onoff_pressed;
            onoff_key_acts_report_key(onoff, is_onoff_pressed);
        }else if(onoff->prev_key_stable_status == 1){
            onoff_key_acts_report_key(onoff, 1);
        }else{
        }
        
        onoff->scan_count = 0;
     }
	//}

	if ((k_uptime_get_32() - onoff->timestamp) > onoff->poll_total_ms) {
		onoff->status_check_on = 0;
		onoff->timestamp = 0;
		onoff->scan_count = 0;
		onoff->prev_key_stable_status = ONOFF_KEY_RESERVED;
	} else {
#ifdef CONFIG_ONOFF_KEY_POLL_TIMER
		k_timer_start(&onoff->timer, K_MSEC(onoff->poll_interval_ms), K_NO_WAIT);
#else
		k_work_reschedule(&onoff->timer, K_MSEC(onoff->poll_interval_ms));
#endif
	}
}

static void onoff_key_pmu_notify(void *cb_data, int state)
{
	struct device *dev = (struct device *)cb_data;
	struct onoff_key_info *onoff = dev->data;

	LOG_DBG("PMU notify state:%d", state);

	if ((state != PMU_NOTIFY_STATE_PRESSED)
		&& (state != PMU_NOTIFY_STATE_LONG_PRESSED)) {
		return ;
	}

#if 0	
	if (!soc_pmu_is_onoff_key_pressed(1)) {
		return ;
	}
#endif

	if (onoff->status_check_on) {
		return ;
	}

	onoff->status_check_on = 1;

	onoff->timestamp = k_uptime_get_32();

	onoff_key_acts_report_key(onoff, 1);

#ifdef CONFIG_ONOFF_KEY_POLL_TIMER
	k_timer_start(&onoff->timer, K_MSEC(onoff->poll_interval_ms), K_NO_WAIT);
#else
	k_work_reschedule(&onoff->timer, K_MSEC(onoff->poll_interval_ms));
#endif
}

static int onoff_key_acts_init(const struct device *dev)
{
	struct onoff_key_info *onoff = dev->data;
	uint8_t long_press_time;
#if defined CONFIG_SOC_FALCON
	uint8_t onoff1_rst_time, onoff1_function, onoff0_function;
	bool wait_onoff_rst_lift = false;
#elif defined CONFIG_SOC_EAGLE
	uint8_t onoff_rst_time, onoff_function, onoff_volt_threshold;
#endif
	struct detect_param_t detect_param = {PMU_DETECT_DEV_ONOFF, onoff_key_pmu_notify, (void *)dev};

	LOG_DBG("init on/off key");

	onoff->poll_interval_ms = POLL_INTERVAL_MS;
	onoff->poll_total_ms = CONFIG_ONOFFKEY_POLL_TOTAL_MS;
	onoff->status_check_on = 0;
	onoff->sample_filter_cnt = FILTER_CNT;
	onoff->scan_count = 0;
	onoff->prev_key_stable_status = ONOFF_KEY_RESERVED;

	long_press_time = LONGPRESS_TIME;
    onoff->user_key_code = KEY_POWER;

#ifdef CONFIG_ONOFF_KEY_POLL_TIMER
		k_timer_init(&onoff->timer, onoff_key_acts_poll, NULL);
		k_timer_user_data_set(&onoff->timer, (void *)dev);
#else
		k_work_init_delayable(&onoff->timer, onoff_key_acts_poll);
#endif

#if defined CONFIG_SOC_FALCON
	onoff1_function = ONOFF1KEY_FUNCTION;
	onoff0_function = ONOFF0KEY_FUNCTION;
	onoff1_rst_time = ONOFF1RST_TIME;

	if(ONOFFRST_LIFT != 0) {
		wait_onoff_rst_lift = true;
		if(onoff0_function != 0xff) {
			onoff0_function |= (1 << 7);  //need lift
		}

		if(onoff1_function != 0xff) {
			onoff1_function |= (1 << 7);  //need lift
		}	
	}

	soc_pmu_config_onoffkey_function(onoff0_function, 0);
	soc_pmu_config_onoffkey_function(onoff1_function, 1);
	soc_pmu_config_onoffkey_time(long_press_time);
	soc_pmu_config_onoffrst_time(onoff1_rst_time);
#elif defined CONFIG_SOC_EAGLE
	onoff_function = ONOFFKEY_FUNCTION;
	onoff_rst_time = ONOFFRST_TIME;
#if HAS_PROP(volt_threshold)
	onoff_volt_threshold = ONOFFKEY_VOLT_TH;
#else
	onoff_volt_threshold = 0;
#endif
	soc_pmu_config_onoffkey_function(onoff_function, 0);
	soc_pmu_config_onoffkey_time(long_press_time);
	soc_pmu_config_onoffrst_time(onoff_rst_time);
	soc_pmu_config_onoffkey_threshold(onoff_volt_threshold);
#endif

	if (soc_pmu_register_notify(&detect_param)) {
		LOG_ERR("failed to register pmu notify");
		return -ENXIO;
	}

	return 0;
}

static struct onoff_key_info onoff_key_acts_ddata;

#endif


#if DT_NODE_HAS_STATUS(ONOFFKEYNODE, okay)
DEVICE_DT_DEFINE(ONOFFKEYNODE,
			&onoff_key_acts_init, NULL,
		    &onoff_key_acts_ddata, NULL,
		    POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
		    &onoff_key_acts_driver_api);
#endif
