/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file input manager interface
 */

#ifndef __INPUT_KEYPAD_H__
#define __INPUT_KEYPAD_H__

#include <stdbool.h>
#ifndef CONFIG_SIMULATOR
#include <drivers/input/input_dev.h>
#endif
/** key action type */
enum KEY_VALUE
{
	/** key press down */
    KEY_VALUE_DOWN      = 1,
	/** key press release */
	KEY_VALUE_UP       = 0,
};

/** key press type */
typedef enum
{
    /** the max value of key type, it must be less than  MASK_KEY_UP*/
    KEY_TYPE_NULL       	= 0x00000000,
    KEY_TYPE_LONG_DOWN  	= 0x10000000,
    KEY_TYPE_SHORT_DOWN 	= 0x20000000,
    KEY_TYPE_DOUBLE_CLICK 	= 0x40000000,
    KEY_TYPE_HOLD       	= 0x08000000,
    KEY_TYPE_SHORT_UP   	= 0x04000000,
    KEY_TYPE_LONG_UP    	= 0x02000000,
    KEY_TYPE_HOLD_UP    	= 0x01000000,
    KEY_TYPE_LONG6S_UP 		= 0x00800000,
    KEY_TYPE_LONG6S      	= 0x00400000,
	KEY_TYPE_LONG      		= 0x00200000,
    KEY_TYPE_TRIPLE_CLICK 	= 0x00100000,
    KEY_TYPE_QUAD_CLICK 	= 0x00080000,
    KEY_TYPE_QUINT_CLICK	= 0x00040000,
    KEY_TYPE_CUSTOMED_SEQUENCE_1 = 0x00020000,
    KEY_TYPE_CUSTOMED_SEQUENCE_2 = 0x00010000,
    KEY_TYPE_LONG10S      	= 0x00008000,
    KEY_TYPE_LONG10S_UP 	= 0x00004000,
    KEY_TYPE_ALL        	= 0xFFFF0000,
}key_type_e;


typedef struct {
	/**< Input init param*/
	uint16_t long_press_time;
	uint16_t super_long_press_time;
	uint16_t super_long_press_6s_time;
	uint16_t super_long_press_10s_time;

	uint16_t quickly_click_duration;
	uint16_t key_event_cancel_duration;
	uint8_t hold_press_interval_time;

} input_key_param_t;

typedef void (*event_trigger)(uint16_t key_code, uint32_t key_type);
typedef int (*key_is_support_hold)(uint16_t key_code);



/**
 * @brief input keypad init funcion
 *
 * This routine calls init input manager ,called by main
 *
 * @param event_cb when keyevent report ,this callback called before
 * key event dispatch.
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

int input_keypad_init(input_key_param_t *param, event_trigger event_cb);

/**
 * @brief Lock the input event
 *
 * This routine calls lock input event, input event may not send to system
 * if this function called.
 *
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

bool input_keypad_lock(void);

/**
 * @brief unLock the input event
 *
 * This routine calls unlock input event, input event may send to system
 * if this function called.
 *
 * @note input_keypad_unlock and input_manager_unlock Must match
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

bool input_keypad_unlock(void);
/**
 * @brief get the status of input event lock
 *
 * @return true if input event is locked
 * @return false if input event is not locked.
 */
bool input_keypad_islock(void);

/**
 * @brief enable onoff key inquiry function
 *
 * @return 0: success
 * @return -1: fail.
 */

int input_keypad_onoff_inquiry_enable(bool enable);

/**
 * @brief inquiry onoff key pressed or unpressed
 *
 * @return -1: fail
 * @return 0: KEY_VALUE_DOWN
 * @return 1: KEY_VALUE_UP
 */
int input_keypad_onoff_inquiry(void);

/**
 * @brief register is support hold
 *
 * @return -1: fail
 * @return 0: succsess
 */
int input_keypad_register_is_support_hold(key_is_support_hold is_support_hold);


#endif
