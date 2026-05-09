/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file input manager interface
 */


#include <os_common_api.h>
#include <string.h>
#include <app_manager.h>
#include <mem_manager.h>
#include <input_tp.h>
#include <msg_manager.h>
#include <property_manager.h>
#include <wakelock.h>
#include <key_hal.h>

#define CONFIG_READ_DIRCT 1
#define POINTER_GESTURE_MIN_VEC  3
#define POINTER_GESTURE_LIMIT    20

input_dev_t g_input_dev;

#ifndef ABS
# define ABS(x) (((x) >= 0) ? (x) : -(x))
#endif

#ifdef CONFIG_INPUT_DEV_ACTS_TP_KEY
#ifndef CONFIG_READ_DIRCT
K_MSGQ_DEFINE(pointer_scan_msgq, sizeof(input_dev_data_t), 10, 4);
#endif

static uint32_t s_supported_gestures;

static void pointer_gesture_detect(input_dev_data_t *data)
{
	static point_t gesture_sum;
	static input_dev_data_t prev = {
		.point.x = 0,
		.point.y = 0,
		.state = INPUT_DEV_STATE_REL,
		.gesture = 0,
	};
	point_t gesture_vec;
	uint8_t gesture = 0;

	if (prev.state == INPUT_DEV_STATE_REL)
		goto out_exit;

	if (data->state == INPUT_DEV_STATE_PR) {
		gesture_vec.x = data->point.x - prev.point.x;
		gesture_vec.y = data->point.y - prev.point.y;

		if (ABS(gesture_vec.x) < POINTER_GESTURE_MIN_VEC &&
			ABS(gesture_vec.y) < POINTER_GESTURE_MIN_VEC) {
			gesture_sum.x = 0;
			gesture_sum.y = 0;
		}

		gesture_sum.x += gesture_vec.x;
		gesture_sum.y += gesture_vec.y;

		if (ABS(gesture_sum.x) > POINTER_GESTURE_LIMIT ||
			ABS(gesture_sum.y) > POINTER_GESTURE_LIMIT) {
			if (ABS(gesture_sum.x) >= ABS(gesture_sum.y)) {
				gesture = (gesture_sum.x > 0) ? GESTURE_DROP_RIGHT : GESTURE_DROP_LEFT;
			} else {
				gesture = (gesture_sum.y > 0) ? GESTURE_DROP_DOWN : GESTURE_DROP_UP;
			}
		}
	} else if (data->state == INPUT_DEV_STATE_REL) {
		gesture_sum.x = 0;
		gesture_sum.y = 0;
	}

out_exit:
	data->gesture = gesture;
	prev = *data;
}

static void pointer_scan_callback(struct device *dev, struct input_value *val)
{
#ifndef CONFIG_READ_DIRCT
	input_dev_data_t data = {
		.point.x = val->point.loc_x,
		.point.y = val->point.loc_y,
		.state = (val->point.pessure_value == 1)? INPUT_DEV_STATE_PR : INPUT_DEV_STATE_REL,
		.gesture  = val->point.gesture,
	};

	if (k_msgq_put(&pointer_scan_msgq, &data, K_NO_WAIT) != 0) {
		SYS_LOG_ERR("Could put input data into queue");
	}
#endif
}
#endif /* CONFIG_INPUT_DEV_ACTS_TP_KEY */

#define TPNODE  DT_NODELABEL(tp)
int input_tp_init(void)
{
    input_drv_t input_drv;

	memset(&input_drv, 0, sizeof(input_drv));
	
	input_drv.input_dev = (struct device *)DEVICE_DT_GET(TPNODE);
	if (input_drv.input_dev) {
		struct input_capabilities cap;

		memset(&cap, 0, sizeof(cap));
		input_dev_get_capabilities(input_drv.input_dev, &cap);
		s_supported_gestures = cap.pointer.supported_gestures;

		input_dev_register_notify(input_drv.input_dev, pointer_scan_callback);
	}

	memset(&g_input_dev, 0, sizeof(input_dev_t));
    memcpy(&g_input_dev.driver, &input_drv, sizeof(input_drv_t));

	g_input_dev.used_flag = 1;

	SYS_LOG_INF("init ok");
	return 0;
}

bool input_tp_read(input_dev_data_t *data)
{
#if CONFIG_READ_DIRCT
	struct input_value val;
    input_drv_t *drv = &g_input_dev.driver;

	memset(&val, 0, sizeof(struct input_value));

	if(!drv)
	{
		return false;
	}

	input_dev_inquiry(drv->input_dev, &val);
	data->point.x = val.point.loc_x;
	data->point.y = val.point.loc_y;
	data->state = (val.point.pessure_value == 1)? INPUT_DEV_STATE_PR : INPUT_DEV_STATE_REL;

	if (s_supported_gestures == 0) {
		pointer_gesture_detect(data);
	} else {
		data->gesture = val.point.gesture;
	}

#ifdef CONFIG_SYS_WAKELOCK
	if (data->state == INPUT_DEV_STATE_PR) {
		sys_wake_lock(FULL_WAKE_LOCK);
	} else {
		sys_wake_unlock(FULL_WAKE_LOCK);
	}
#endif /* CONFIG_SYS_WAKELOCK */
    return false;

#else
	static input_dev_data_t prev = {
		.point.x = 0,
		.point.y = 0,
		.state = INPUT_DEV_STATE_REL,
		.gesture = 0,
	};

	input_dev_data_t curr;

	if (k_msgq_get(&pointer_scan_msgq, &curr, K_NO_WAIT) == 0) {
		prev = curr;
	}

	*data = prev;
	if (s_supported_gestures == 0) {
		pointer_gesture_detect(data);
	}

	return k_msgq_num_used_get(&pointer_scan_msgq) > 0;
#endif
}

input_dev_t *input_tp_get_dev(void)
{
	return &g_input_dev;
}

void input_tp_enable(input_drv_t *drv, bool enable)
{
	struct device *input_dev = (struct device *)device_get_binding("tpkey");

	if (input_dev) {
		if (enable)
			input_dev_enable(input_dev);
		else
			input_dev_disable(input_dev);
	}

}

