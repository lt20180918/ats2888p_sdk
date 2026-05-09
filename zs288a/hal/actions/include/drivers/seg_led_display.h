/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __SEG_LED_DISPLAY_H
#define __SEG_LED_DISPLAY_H

/**
 * @brief actions seg led display APIs
 * @defgroup mb_display actions seg ledisplay APIs
 * @{
 */

#include <zephyr/types.h>
//#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DT_DRV_COMPAT	actions_acts_segled

/* DTS config for seg_led */
#define SEGLEDNODE	DT_NODELABEL(segled)    /* DT_N_NODELABEL_segled */
#define SEGLEDPROP(prop)	DT_PROP(SEGLEDNODE, prop)
#define SEGLED_HAS_PROP(prop)	DT_NODE_HAS_PROP(SEGLEDNODE, prop)

#define SEGLED_REG_BASE DT_REG_ADDR(SEGLEDNODE)
#define SEGLED_CLK_ID SEGLEDPROP(clock_id)
#define SEGLED_RST_ID SEGLEDPROP(reset_id)
#define SEGLED_CLK_SRC SEGLEDPROP(clock_source)
#define SEGLED_CLK_PREDIV SEGLEDPROP(clock_pre_div)
#define SEGLED_CLK_DIV SEGLEDPROP(clock_div)

#define SEGLED_BITMAP_MAX_NUM SEGLEDPROP(bitmap_max)
#define SEGLED_ICONS_NUMBER SEGLEDPROP(icons_number)
#define SEGLED_ITEMS_NUMBER SEGLEDPROP(items_number)
#define SEGLED_COM_NUM SEGLEDPROP(com_number)
#define SEGLED_COM_TYPE SEGLEDPROP(com_type)


/*! struct led_com_map
 *  @brief The structure to depict a character to shown and its bitmap.
 */
struct led_bitmap
{
	uint8_t character;
	uint8_t bitmap;
};

/*! struct led_com_map
 *  @brief The structure to discribe the mapping relationship of COM and LED pin for lighten/hiden a single LED segmemt.
 */
struct led_com_map
{
	uint8_t pin;
	uint8_t com;
};

/*! struct led_seg_map
 *  @brief The structure to discribe the mapping relationship of showing a digital number by the 7 LED segmemts.
 */
struct led_seg_map
{
	struct led_bitmap bit_map[SEGLED_BITMAP_MAX_NUM];
	struct led_com_map icon_map[SEGLED_ICONS_NUMBER];
	struct led_com_map num_map[SEGLED_ITEMS_NUMBER][SEGLED_COM_NUM];
};


#if defined(CONFIG_SEGLED_USE_DEFAULT_MAP)
enum led_def_icon {
	LED_PAUSE = 0,
	LED_PLAY,
	LED_USB,
	LED_SD,
	LED_COL,
	LED_AUX,
	LED_FM,
	LED_P1,
	ICON_MAX
};
#elif defined(CONFIG_SEGLED_USE_1P2INCH_MAP)
enum led_def_icon {
	LED_PM = 0,
	LED_MOON,
	LED_ALARM1,
	LED_ALARM2,
	LED_BT,
	LED_FM,
	LED_SD,
	LED_TONE,
	LED_COL,
	LED_P1,
	ICON_MAX
};
#endif

enum led_def_num {
	NUMBER1 = 0,
	NUMBER2,
	NUMBER3,
	NUMBER4
};

enum led_clear_mode {
	LED_CLEAR_ALL = 0,
	LED_CLEAR_NUM
};

struct seg_led_driver_api {
	int (*display_number)(const struct device *dev, uint8_t num_addr, uint8_t c, bool display);
	int (*display_number_str)(const struct device *dev, uint8_t start_pos, const uint8_t *str, bool display);
	int (*display_icon)(const struct device *dev, uint8_t icon_idx, bool display);
	int (*refresh_onoff)(const struct device *dev, bool is_on);
	int (*clear_screen)(const struct device *dev, uint8_t clr_mode);
	int (*update_seg_map)(const struct device *dev, struct led_seg_map *seg_map);
};

static inline int segled_display_number(const struct device *dev, uint8_t num_addr, uint8_t c, bool display)
{
	const struct seg_led_driver_api *api = dev->api;

	return api->display_number(dev, num_addr, c, display);
}

static inline int segled_display_number_string(const struct device *dev, uint8_t start_pos, const uint8_t *str, bool display)
{
	const struct seg_led_driver_api *api = dev->api;

	return api->display_number_str(dev, start_pos, str, display);
}

static inline int segled_display_icon(const struct device *dev, uint8_t icon_idx, bool display)
{
	const struct seg_led_driver_api *api = dev->api;

	return api->display_icon(dev, icon_idx, display);
}

static inline int segled_refresh_onoff(const struct device *dev, bool is_on)
{
	const struct seg_led_driver_api *api = dev->api;

	return api->refresh_onoff(dev, is_on);
}

static inline int segled_clear_screen(const struct device *dev, uint8_t clr_mode)
{
	const struct seg_led_driver_api *api = dev->api;

	return api->clear_screen(dev, clr_mode);
}

static inline int segled_update_seg_map(const struct device *dev, struct led_seg_map *seg_map)
{
	const struct seg_led_driver_api *api = dev->api;

	return api->update_seg_map(dev, seg_map);
}

#ifdef __cplusplus
}
#endif

/**
 * @}
 */

#endif /* __SEG_LED_DISPLAY_H */
