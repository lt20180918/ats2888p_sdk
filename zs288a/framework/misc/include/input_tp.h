/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file input manager interface
 */

#ifndef __INPUT_POINTER_H__
#define __INPUT_POINTER_H__

#include <stdbool.h>
//#include <input_manager_type.h>


/* virtual keys: simulating gesture events */
#define KEY_GESTURE_DOWN    110 /* GESTURE_DROP_DOWN */
#define KEY_GESTURE_UP      111 /* GESTURE_DROP_UP */
#define KEY_GESTURE_LEFT    112 /* GESTURE_DROP_LEFT */
#define KEY_GESTURE_RIGHT   113 /* GESTURE_DROP_RIGHT */

/**
 * @defgroup input_manager_apis App Input Manager APIs
 * @ingroup system_apis
 * @{
 */


/** key action type */
enum GESTURE_TYPE
{
	/** gesture drop down */
	GESTURE_DROP_DOWN  = 1,
	/** gesture drop up */
	GESTURE_DROP_UP,
	/** gesture drop left */
	GESTURE_DROP_LEFT,
	/** gesture drop right */
	GESTURE_DROP_RIGHT,
};

#define GESTURE_HOR_BITFIELD ((0x1 << GESTURE_DROP_LEFT) | (0x1 << GESTURE_DROP_RIGHT))
#define GESTURE_VER_BITFIELD ((0x1 << GESTURE_DROP_DOWN) | (0x1 << GESTURE_DROP_UP))
#define GESTURE_ALL_BITFIELD (GESTURE_HOR_BITFIELD | GESTURE_VER_BITFIELD)


/** States for input devices*/
enum {
	INPUT_DEV_STATE_REL = 0,
	INPUT_DEV_STATE_PR,
};

/**
 * Represents a point on the screen.
 */
typedef struct {
	int16_t x;
	int16_t y;
} point_t;

/** Data structure passed to an input driver to fill */
typedef struct {
	union {
		struct {          /**< For INPUT_DEV_TYPE_POINTER the currently pressed point*/
			point_t point;
			int16_t gesture;
		};

		uint32_t key;     /**< For INPUT_DEV_TYPE_KEYPAD the currently pressed key*/
		uint32_t btn_id;  /**< For INPUT_DEV_TYPE_BUTTON the currently pressed button*/
		int16_t enc_diff; /**< For INPUT_DEV_TYPE_ENCODER number of steps since the previous read*/
	};

	uint8_t state; /**< LV_INDEV_STATE_REL or LV_INDEV_STATE_PR*/
} input_dev_data_t;

/** Initialized by the user and registered by 'lv_indev_add()'*/
typedef struct {
	/**< Input device type*/
	struct device *input_dev;

	/**< Number of pixels to slide before actually drag the object*/
	uint8_t scroll_limit;

	/**< Drag throw slow-down in [%]. Greater value means faster slow-down */
	uint8_t scroll_throw;

	/**< At least this difference should between two points to evaluate as gesture*/
	uint8_t gesture_min_velocity;

	/**< At least this difference should be to send a gesture*/
	uint8_t gesture_limit;

	/**< Long press time in milliseconds*/
	uint16_t long_press_time;

	/**< Repeated trigger period in long press [ms] */
	uint16_t long_press_rep_time;
} input_drv_t;

/** Run time data of input devices
 * Internally used by the library, you should not need to touch it.
 */
typedef struct {
	uint8_t state; /**< Current state of the input device. */
	int8_t gesture;
	int8_t last_gesture;

	uint16_t pre_view_id;
	uint16_t current_view_id;
	uint16_t last_view_id;
	uint16_t view_id;
	uint16_t related_view_id;

	/*Flags*/
	uint8_t long_pr_sent : 1;
	uint8_t reset_query : 1;
	uint8_t disabled : 1;
	uint8_t wait_until_release : 1;

	struct { /*Pointer and button data*/
		point_t act_point; /**< Current point of input device. */
		point_t last_point; /**< Last point of input device. */
		point_t vect; /**< Difference between `act_point` and `last_point`. */
		point_t scroll_start; /**< Last point of input device. */
		point_t scroll_sum; /*Count the dragged pixels to check scroll_limit*/
		point_t scroll_throw_vect;
		int16_t last_scroll_off;

		point_t gesture_sum; /*Count the gesture pixels to check gesture_limit*/
		/*Flags*/
		uint8_t scroll_in_prog : 1;
		uint8_t scroll_to_screen : 1;
		uint8_t scroll_disabled : 1; /* disable gesture scrolling */
		uint8_t scroll_wait_until_release : 1; /* do nothing until next release */
		uint8_t gesture_sent : 1; /* gesture event reported or not */
	} pointer;


	uint32_t pr_timestamp;         /**< Pressed time stamp*/
	uint32_t longpr_rep_timestamp; /**< Long press repeat time stamp*/
} input_dev_runtime_t;

/** The main input device descriptor with driver, runtime data ('proc') and some additional
 * information*/
typedef struct {
	/**< Input used flag*/
	uint8_t used_flag:1;
	input_drv_t driver;
	input_dev_runtime_t proc;
} input_dev_t;

int input_tp_init(void);
void input_tp_enable(input_drv_t *drv, bool enable);
bool input_tp_read(input_dev_data_t *data);
input_dev_t *input_tp_get_dev(void);

#endif
