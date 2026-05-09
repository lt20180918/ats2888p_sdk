/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file input_dev.h
 * @brief input devices driver common interface
 *
 *          This file builds a public API for input KEY event(pressed or released) and KEY type
 *          to notify user by a callback function.
 */

#ifndef __INCLUDE_INPUT_DEV_H__
#define __INCLUDE_INPUT_DEV_H__

#include <stdint.h>
#include <zephyr/device.h>

/**
 * @defgroup input_device_apis Driver Input Device APIs
 * @ingroup driver_apis
 * @{
 */

/**
 * @brief The <b> input devices </b> can be the following modules.
 *          - ADC KEY
 *          - ONOFF KEY
 *          - GPIO KEY
 *          - TP KEY
 *          - QD(quad decoder) KEY
 *          - IR(infrared rays) KEY
 *          - CAPTURE KEY
 *
 *          User need to enable a input device and register an notify callback function.
 *          And if there is any input events happened, user will get the input value from
 *          the notify callback function.
 *
 * Example:
 *
 * @code
 *
 *   #include <drivers/input/input_dev.h>
 *
 *   static void adckey_notify_cb (struct device *dev, struct input_value *val)
 *   {
 *         printk("input type:%d code:%d value:%d\n", val->keypad.type, val->keypad.code, val->keypad.value);
 *   }
 *
 *   // 1. Get a input device instance.
 *    const struct device *adckey_dev = device_get_binding(CONFIG_INPUT_DEV_ACTS_ADCKEY_NAME);
 *    if (!adckey_dev) {
 *        printk("failed to get adc key device\n");
 *        return -ENODEV;
 *    }
 *
 *    // 2. Register a notify function to the specified input device.
 *    input_dev_register_notify(dev, adckey_notify_cb);
 *
 *    // 3. Enable the specified input device.
 *    input_dev_enable(adckey_dev);
 *
 *    // 4. Disable the specified input device.
 *    input_dev_disable(adckey_dev)
 *
 * @endcode
 */

#ifdef __cplusplus
extern "C" {
#endif

#define ADCKEYNODE	      	DT_NODELABEL(adckey)
#define GPIOKEYNODE	     	DT_NODELABEL(gpiokey)
#define ONOFFKEYNODE	  	DT_NODELABEL(onoffkey)
#define IRKEYNODE	  		DT_NODELABEL(irkey)

#define ADCLINEINNODE0	  	DT_NODELABEL(adclinein0)
#define ADCLINEINNODE1	  	DT_NODELABEL(adclinein1)
#define DIPSWITCHNODE	  	DT_NODELABEL(dipswitch)
#define DIGROTARYNODE		DT_NODELABEL(digrotary)
#define ANAROTARYNODE		DT_NODELABEL(anarotary)
#define LINEINDET_NODE  	DT_NODELABEL(lineindet)
/**
 * @name Macros to define the differenct KEY functions.
 * @{
 */
#define KEY_RESERVED			0
#define KEY_POWER           	1
#define KEY_PREVIOUSSONG    	2
#define KEY_NEXTSONG        	3
#define KEY_VOL          		4
#define KEY_VOLUMEUP        	5
#define KEY_VOLUMEDOWN      	6
#define KEY_MENU            	7
#define KEY_CONNECT         	8
#define KEY_TBD	            	9
#define KEY_LIVE	            9
#define KEY_MUTE            	10
#define KEY_PAUSE_AND_RESUME 	11
#define KEY_FOLDER_ADD			12
#define KEY_FOLDER_SUB			13
#define KEY_NEXT_VOLADD			14
#define KEY_PREV_VOLSUB			15
#define KEY_NUM0 				16
#define KEY_NUM1				17
#define KEY_NUM2				18
#define KEY_NUM3				19
#define KEY_NUM4				20
#define KEY_NUM5				21
#define KEY_NUM6				22
#define KEY_NUM7				23
#define KEY_NUM8				24
#define KEY_NUM9				25
#define KEY_CH_ADD				26
#define KEY_CH_SUB				27
#define KEY_PAUSE           	28
#define KEY_RESUME          	29
#define KEY_POWER_IR			30

#define KEY_ROTARYKEY			DT_PROP(DIGROTARYNODE, rotary_code)
#define KEY_DIPSWITCH			DT_PROP(DIPSWITCHNODE, dipsw_code)


#define KEY_F1              	40
#define KEY_F2              	41
#define KEY_F3             	 	42
#define KEY_F4              	43
#define KEY_F5              	44
#define KEY_F6              	45
#define KEY_ADFU            	46
#define KEY_PAIR				47
#define KEY_TWS					48
#define KEY_ACAST				49
#define KEY_REC					50
#define KEY_PLAY				51

/** irkey protocol define and map table
  * 0: 9012, 1: NEC, 2: RC5, 3: RC6
  */
#define BOARD_IRKEY_PROTOCOL		1
#define BOARD_IRKEY_USER_CODE		0xFE01

#define BOARD_IRKEY_KEY_MAPPINGS	\
	{KEY_MENU,			0x45},	\
	{KEY_PREVIOUSSONG,	0x10},	\
	{KEY_NEXTSONG,		0x11},	\
	{KEY_POWER,			0x0d},	\
	{KEY_VOLUMEUP,		0x15},	\
	{KEY_VOLUMEDOWN,	0x1c},	\
	{KEY_TBD,			0xf3},	\
	{KEY_POWER_IR,		0x4d},	\
	{KEY_CH_ADD,		0x0b},	\
	{KEY_CH_SUB,		0x0e},	\
	{KEY_NUM0,			0x00},	\
	{KEY_NUM1,			0x01},	\
	{KEY_NUM2,			0x02},	\
	{KEY_NUM3,			0x03},	\
	{KEY_NUM4,			0x04},	\
	{KEY_NUM5,			0x05},	\
	{KEY_NUM6,			0x06},	\
	{KEY_NUM7,			0x07},	\
	{KEY_NUM8,			0x08},	\
	{KEY_NUM9,			0x09},

#define ROTARY_ANA_CODE0				DT_PROP(ANAROTARYNODE, rotary_code_0)
#define ROTARY_ANA_CODE1				DT_PROP(ANAROTARYNODE, rotary_code_1)
#define ROTARY_ANA_CODE2				DT_PROP(ANAROTARYNODE, rotary_code_2)
#define ROTARY_ANA_CODE3				DT_PROP(ANAROTARYNODE, rotary_code_3)
#define ROTARY_ANA_CODE4				DT_PROP(ANAROTARYNODE, rotary_code_4)
#define ROTARY_ANA_CODE5				DT_PROP(ANAROTARYNODE, rotary_code_5)
#define ROTARY_ANA_CODE6				DT_PROP(ANAROTARYNODE, rotary_code_6)


#define INPUT_ROTARY_ANA_NUM 			DT_PROP(ANAROTARYNODE, rotary_num)

/**
 *    @brief The macro to define the minimal interresting key.
 *    @note We avoid low common keys in module aliases so they don't get huge.
 */
#define KEY_MIN_INTERESTING	    KEY_MUTE

#define LINEIN_DETECT		    100

#define KEY_MAX			        0x2ff
#define KEY_CNT			        (KEY_MAX+1)

/** @} */

/**
 * @name The macros to define different events.
 * @{
 */
#define EV_SYN			        0x00
#define EV_KEY			        0x01
#define EV_REL			        0x02
#define EV_ABS			        0x03
#define EV_MSC			        0x04
#define EV_SW			        0x05
#define EV_SR			        0x06  /*!< Sliding rheostat */
#define EV_DIPSW                0x07
#define EV_DIG_ROTARY			0x08
#define EV_ANA_ROTARY			0x09
#define EV_LED			        0x11
#define EV_SND			        0x12
#define EV_REP			        0x14
#define EV_FF			        0x15
#define EV_PWR			        0x16
#define EV_FF_STATUS	        0x17
#define EV_MAX			        0x1f
#define EV_CNT			        (EV_MAX+1)
/** @} */

/**
 * @name The macros to define different input device types.
 * @{
 */
#define INPUT_DEV_TYPE_KEYBOARD		1
#define INPUT_DEV_TYPE_TOUCHPAD		2
/** @} */

typedef enum{
	LINEIN_DET_STATE_OUT = 0,
	LINEIN_DET_STATE_IN = 0x11111111,
	LINEIN_DET_STATE_NONE,
}linein_det_state_e;

typedef enum{
	LINEIN_DET_GUITAR_MASK = 0xF,
	LINEIN_DET_MIC_MASK = 0xF0,
	LINEIN_DET_AUX_MASK = 0xF00,
	LINEIN_DET_EARPHONE_MASK = 0xF000,
}linein_det_mask_e;


/**
 * @brief The structure to specify the input device type.
 */
struct input_dev_config {
	uint8_t type; /*!< input device type */
};

/**
 * @brief The sturcture to describe the physicical attributes
 *    such as touch coordinate points or key pad measure values.
 */
struct input_value {
	union {
		struct{
			uint32_t state; /*!< line in status */
			uint32_t reseved; /*!< reserved */
		} linein; /*!< line in infomation */
		struct{
			uint32_t state; /*!< vbus status */
			uint32_t reseved; /*!< reserved */
		} vbus; /*!< vbus infomation */
		struct{
			int16_t loc_x; /*!< logical point x */
			int16_t loc_y; /*!< logical point y */
			uint16_t pessure_value; /*!< pessure messure value */
			uint16_t gesture; /*!< finger gesture  */
		} point; /*!< touch key point infomation */
		struct{
			uint16_t type; /*!< key pad type */
			uint16_t code; /*!< key magic code */
			uint32_t value; /*!< key value */
		} keypad; /*!< key pad infomation */
		struct{
			union {
				struct{
					uint16_t mode;/* protocol kind */
					uint32_t *data;/*!< ir data */
					uint16_t carry_rate;/* carry rate */
				}protocol;
				struct{
					uint16_t mode;/* protocol kind */
					uint16_t onoff;/* on or off */
					uint32_t *cmd;/* ir data */
				}data;
			};
		} ir; /*!< ir infomation */
		union {
			/* reported event */
			struct {
				uint32_t event; /*!< event type */
				uint32_t param; /*!< event data */
			};

			/* reported integer value */
			struct {
				int32_t ival1;
				int32_t ival2;
			};

			/* reported float value */
			struct {
				float fval1;
				float fval2;
			};
		} sensor; /*!< sensor infomation */
	};
};

/**
 * @brief Input gesture types.
 *
 * Input gesture typesenumeration.
 */
enum {
	/** direction gestures: left, right, top, bottom */
	INPUT_GESTURE_DIRECTION = BIT(0),
};

/**
 * @brief Structure holding input device capabilities
 *    such as touch coordinate points or key pad measure values.
 */
struct input_capabilities {
	union {
		struct {
			uint32_t supported_gestures; /*!< finger direction gesture */
		} pointer; /*!< touch key pointer capabilities */
		struct{
			uint16_t cmd_type;
			uint16_t value;
		} vbus;
	};
};

/** @brief Callback function to notify different events which reported by input devices
 *
 *    @note User need to use #register_notify to register the callback function
 *       and use #unregister_notify to unregister.
 */
typedef void (*input_notify_t) (struct device *dev, struct input_value *val);

/**
 * @brief Input device driver public API
 *
 * @note Funtions to define a common behaviors of input devices.
 */
struct input_dev_driver_api {
	void (*enable)(const struct device *dev);
	void (*disable)(const struct device *dev);
	void (*inquiry)(const struct device *dev, struct input_value *val);
	void (*register_notify)(const struct device *dev, input_notify_t notify);
	void (*unregister_notify)(const struct device *dev, input_notify_t notify);
	void (*get_capabilities)(const struct device *dev, struct input_capabilities *capabilities);
};

/**
 * @brief Function to enable the specified input device.
 *
 * @param dev Pointer to the device structure for the input driver instance.
 *
 * @return none
 */
static inline void input_dev_enable(const struct device *dev)
{
	const struct input_dev_driver_api *api = dev->api;

	if (api->enable)
		api->enable(dev);
}

/**
 * @brief Function to disable the specified input device.
 *
 * @param dev Pointer to the device structure for the input driver instance.
 *
 * @return none
 */
static inline void input_dev_disable(const struct device *dev)
{
	const struct input_dev_driver_api *api = dev->api;

	if (api->disable)
		api->disable(dev);
}

/**
 * @brief Function to inquiry the current input status by the specified input device.
 *
 * @param dev Pointer to the device structure for the input driver instance.
 *
 * @return none
 */
static inline void input_dev_inquiry(const struct device *dev,
					     struct input_value *val)
{
	const struct input_dev_driver_api *api = dev->api;

	if (api->inquiry)
		api->inquiry(dev, val);
}

/**
 * @brief Function to register a notify callback function to the specified input device.
 *
 * @param dev Pointer to the device structure for the input driver instance.
 *
 * @param notify The notify callback function.
 *
 * @return none
 */
static inline void input_dev_register_notify(const struct device *dev,
					     input_notify_t notify)
{
	const struct input_dev_driver_api *api = dev->api;

	if (api->register_notify)
		api->register_notify(dev, notify);
}

/**
 * @brief Function to unregister a notify callback function to the specified input device.
 *
 * @param dev Pointer to the device structure for the input driver instance.
 *
 * @param notify The notify callback function.
 *
 * @return none
 */
static inline void input_dev_unregister_notify(const struct device *dev,
					       input_notify_t notify)
{
	const struct input_dev_driver_api *api = dev->api;

	if (api->unregister_notify)
		api->unregister_notify(dev, notify);
}

/**
 * @brief Get input device capabilities
 *
 * @param dev Pointer to device structure
 * @param capabilities Pointer to capabilities structure to populate
 *
 * @return none
 */
static inline void input_dev_get_capabilities(const struct device *dev,
					struct input_capabilities *capabilities)
{
	const struct input_dev_driver_api *api = dev->api;

	if (api->get_capabilities) {
		api->get_capabilities(dev, capabilities);
	}
}

#ifdef __cplusplus
}
#endif

/**
 * @} end defgroup input_device_apis
 */

#endif  /* __INCLUDE_INPUT_DEV_H__ */
