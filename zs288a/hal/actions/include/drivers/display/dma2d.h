/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for DMA2D drivers
 */

#ifndef HAL_ACTIONS_INCLUDE_DRIVERS_DISPLAY_DMA2D_H_
#define HAL_ACTIONS_INCLUDE_DRIVERS_DISPLAY_DMA2D_H_

#include <zephyr/device.h>
#include <zephyr/types.h>
#include <drivers/display/graphics.h>

/**
 * @brief DMA2D Interface
 * @defgroup display_engine_interface DMA2D Interface
 * @ingroup display_interfaces
 * @{
 */

#ifdef __cplusplus
extern "C" {
#endif

/* open flags of display engine */
#define DMA2D_FLAG_HIGH_PRIO  BIT(0)
#define DMA2D_FLAG_POST       BIT(1) /* For display post */

/**
 * @enum dma2d_mode_type
 * @brief Enumeration with possible display engine modes
 *
 */
enum dma2d_mode_type {
	DMA2D_MODE_DEFAULT = 0,
	DMA2D_MODE_DISPLAY_ONLY,
};

/**
 * @enum dma2d_ctrl_type
 * @brief Enumeration with possible display engine ctrl command
 *
 */
enum dma2d_ctrl_type {
	DMA2D_CTRL_DISPLAY_PORT = 0, /* configure display video port */
	DMA2D_CTRL_DISPLAY_MODE,     /* configure display video mode */
	/* prepare display refreshing.
	 * arg1 is the callback function, arg2 must point to the display device structure
	 */
	DMA2D_CTRL_DISPLAY_PREPARE_CB,
	/* start display refreshing
	 * arg1 is the callback function, arg2 must point to the display device structure
	 */
	DMA2D_CTRL_DISPLAY_START_CB,
	/* stop display refreshing during sync mode
	 * arg1 is the timeout in milliseconds
	 */
	DMA2D_CTRL_DISPLAY_SYNC_STOP,
	/* work mode
	 */
	DMA2D_CTRL_WORK_MODE,
};

/**
 * @struct dma2d_capabilities
 * @brief Structure holding display engine capabilities
 *
 * @var uint8_t display_engine_capabilities::num_overlays
 * Maximum number of overlays supported
 *
 * @var uint16_t display_engine_capabilities::max_width
 * X Resolution at maximum
 *
 * @var uint16_t display_engine_capabilities::max_height
 * Y Resolution at maximum
 *
 * @var uint8_t display_engine_capabilities::support_blend_fg
 * Blending constant fg color supported
 *
 * @var uint8_t display_engine_capabilities::support_blend_b
 * Blending constant bg color supported
 *
 * @var uint32_t display_engine_capabilities::supported_input_pixel_formats
 * Bitwise or of input pixel formats supported by the display engine
 *
 * @var uint32_t display_engine_capabilities::supported_output_pixel_formats
 * Bitwise or of output pixel formats supported by the display engine
 *
 * @var uint32_t display_engine_capabilities::supported_rotate_pixel_formats
 * Bitwise or of rotation pixel formats supported by the display engine
 *
 */
struct dma2d_capabilities {
	uint16_t max_width;
	uint16_t max_height;
	uint16_t max_pitch;
	uint16_t num_overlays : 3;
	uint16_t support_clear : 1;
	uint16_t support_blend : 1;
	uint16_t support_blend_fg : 1;
	uint16_t support_blend_bg : 1;
	uint32_t supported_input_pixel_formats;
	uint32_t supported_output_pixel_formats;
	uint32_t supported_rotate_pixel_formats;
};

/**
 * @typedef dma2d_prepare_display_t
 * @brief Callback API executed when display engine prepare refreshing the display
 *
 */
typedef void (*dma2d_prepare_display_t)(void *arg, const display_rect_t *area);

/**
 * @typedef dma2d_start_display_t
 * @brief Callback API executed when display engine start refreshing the display
 *
 */
typedef void (*dma2d_start_display_t)(void *arg);

/**
 * @typedef dma2d_instance_callback_t
 * @brief Callback API executed when any display engine instance transfer complete or error
 *
 */
typedef void (*dma2d_instance_callback_t)(int err_code, uint16_t cmd_seq, void *user_data);

/**
 * @typedef dma2d_control_api
 * @brief Callback API to control display engine device
 * See dma2d_control() for argument description
 */
typedef int (*dma2d_control_api)(const struct device *dev,
		int cmd, void *arg1, void *arg2);

/**
 * @typedef dma2d_open_api
 * @brief Callback API to open display engine
 * See dma2d_open() for argument description
 */
typedef int (*dma2d_open_api)(const struct device *dev, uint32_t flags);

/**
 * @typedef dma2d_close_api
 * @brief Callback API to close display engine
 * See dma2d_close() for argument description
 */
typedef int (*dma2d_close_api)(const struct device *dev, int inst);

/**
 * @typedef dma2d_get_capabilities_ap
 * @brief Callback API to get display engine capabilities
 * See dma2d_get_capabilities() for argument description
 */
typedef void (*dma2d_get_capabilities_ap)(const struct device *dev,
		struct dma2d_capabilities *capabilities);

/**
 * @typedef dma2d_register_callback_api
 * @brief Callback API to register instance callback
 * See dma2d_register_callback() for argument description
 */
typedef int (*dma2d_register_callback_api)(const struct device *dev,
		int inst, dma2d_instance_callback_t callback, void *user_data);

/**
 * @typedef dma2d_clear_api
 * @brief Callback API to clear color using display engine
 * See dma2d_clear() for argument description
 */
typedef int (*dma2d_clear_api)(const struct device *dev,
		int inst, const display_buffer_t *dest, display_color_t color);

/**
 * @typedef dma2d_blit_api
 * @brief Callback API to blit using display engine
 * See dma2d_blit_rect() for argument description
 */
typedef int (*dma2d_blit_api)(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src,
		const display_rect_t *rect);

/**
 * @typedef dma2d_blend_api
 * @brief Callback API to blend using display engine
 * See dma2d_blend_rect() for argument description
 */
typedef int (*dma2d_blend_api)(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src,
		const display_rect_t *rect, display_color_t color);

/**
 * @typedef dma2d_blend2_api
 * @brief Callback API to blit using display engine
 * See dma2d_blend2() for argument description
 */
typedef int (*dma2d_blend2_api)(const struct device *dev,
		int inst, const display_buffer_t *dest,
		const display_buffer_t *fg, const display_rect_t *fg_rect, display_color_t fg_color,
		const display_buffer_t *bg, const display_rect_t *bg_rect, display_color_t bg_color,
		display_blending_t blending);

/**
 * @typedef dma2d_transform_api
 * @brief Callback API to transform using display engine
 * See dma2d_transform() for argument description
 */
typedef int (*dma2d_transform_api)(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src,
		const display_rect_t *rect, const display_matrix_t *matrix,
		display_color_t color, display_blending_t blending);

/**
 * @typedef dma2d_compose_api
 * @brief Callback API to compose using display engine
 * See dma2d_compose() for argument description
 */
typedef int (*dma2d_compose_api)(const struct device *dev,
		int inst, const display_buffer_t *target,
		const display_layer_t *layers, int num_ovls);

/**
 * @typedef dma2d_set_clut_api
 * @brief Callback API to set CLUT
 * See dma2d_set_clut() for argument description
 */
typedef int (*dma2d_set_clut_api)(const struct device *dev,
		int inst, uint16_t layer_idx, uint16_t size, const uint32_t *clut);

/**
 * @typedef dma2d_poll_api
 * @brief Callback API to poll complete of display engine
 * See dma2d_poll() for argument description
 */
typedef int (*dma2d_poll_api)(const struct device *dev,
		int inst, int timeout_ms);

/**
 * @brief DMA2D driver API
 * API which a display engine driver should expose
 */
struct dma2d_driver_api {
	dma2d_control_api control;
	dma2d_open_api open;
	dma2d_close_api close;
	dma2d_get_capabilities_ap get_capabilities;
	dma2d_register_callback_api register_callback;
	dma2d_clear_api clear;
	dma2d_blit_api blit;
	dma2d_blend_api blend;
	dma2d_blend2_api blend2;
	dma2d_transform_api transform;
	dma2d_compose_api compose;
	dma2d_set_clut_api set_clut;
	dma2d_poll_api poll;
};

/**
 * @brief Control display engine
 *
 * @param dev Pointer to device structure
 * @param cmd Control command
 * @param arg1 Control command argument 1
 * @param arg2 Control command argument 2
 *
 * @retval 0 on success else negative errno code.
 */
static inline int dma2d_control(const struct device *dev, int cmd,
		void *arg1, void *arg2)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	if (api->control) {
		return api->control(dev, cmd, arg1, arg2);
	}

	return -ENOTSUP;
}

/**
 * @brief Open display engine
 *
 * The instance is not thread safe, and must be referred in the same thread.
 *
 * @param dev Pointer to device structure
 * @param flags flags to display engine
 *
 * @retval instance id on success else negative errno code.
 */
static inline int dma2d_open(const struct device *dev, uint32_t flags)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->open(dev, flags);
}

/**
 * @brief Close display engine
 *
 * The caller must make sure all the commands belong to the inst have completed before close.
 *
 * @param dev Pointer to device structure
 * @param inst instance id return in open()
 *
 * @retval 0 on success else negative errno code.
 */
static inline int dma2d_close(const struct device *dev, int inst)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->close(dev, inst);
}

/**
 * @brief Get display engine capabilities
 *
 * @param dev Pointer to device structure
 * @param capabilities Pointer to capabilities structure to populate
 */
static inline void dma2d_get_capabilities(const struct device *dev,
		struct dma2d_capabilities *capabilities)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	api->get_capabilities(dev, capabilities);
}

/**
 * @brief Register display engine instance callback
 *
 * This procedure will only succeed when display engine instance is not busy, and the
 * registered callback may be called in isr.
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param callback callback function
 * @param user_data callback parameter "user_data"
 *
 * @retval 0 on success else negative errno code.
 */
static inline int dma2d_register_callback(const struct device *dev,
		int inst, dma2d_instance_callback_t callback, void *user_data)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->register_callback(dev, inst, callback, user_data);
}

/**
 * @brief Fill color
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the clear display framebuffer
 * @param color The clear color
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_clear(const struct device *dev,
		int inst, const display_buffer_t *dest, display_color_t color)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->clear(dev, inst, dest, color);
}

/**
 * @brief Blit source fb to destination fb
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the destination fb
 * @param src Pointer to the source fb
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_blit(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->blit(dev, inst, dest, src, NULL);
}

/**
 * @brief Blit source fb to destination fb
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the destination fb
 * @param src Pointer to the source fb
 * @param rect pointer to the source rect of source fb,
 *             indicate the whole source area if NULL.
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_blit_rect(const struct device *dev,
		int inst, const display_buffer_t *dest,
		const display_buffer_t *src, const display_rect_t *rect)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->blit(dev, inst, dest, src, rect);
}

/**
 * @brief Blending source fb over destination fb
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the destination fb
 * @param src Pointer to the src fb, can be NULL
 * @param color Foreground color
         1) used as plane color, when fg is NULL
         2) used as pixel rgb color component, when fg format is A8 (A4/1 not allowed)
         3) used as plane alpha, when fg format is not A8
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_blend(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src,
		display_color_t color)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->blend(dev, inst, dest, src, NULL, color);
}

/**
 * @brief Blending source fb over destination fb
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the destination fb
 * @param src Pointer to the src fb, can be NULL
 * @param rect Pointer to rect of the src fb, can be NULL
 * @param color Foreground color
         1) used as plane color, when src is NULL
         2) used as pixel rgb color component, when src format is A8 (A4/1 not allowed)
         3) used as plane alpha, even src format is A8
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_blend_rect(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src,
		const display_rect_t *rect, display_color_t color)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->blend(dev, inst, dest, src, rect, color);
}

/**
 * @brief Blending source fb over destination fb
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the destination fb
 * @param fg Pointer to the foreground fb, can be NULL
 * @param fg_rect Pointer to rect of the foreground fb, can be NULL
 * @param fg_color Foreground color
         1) used as fg plane color, when fg is NULL
         2) used as fg pixel rgb color component, when fg format is A8 (A4/1 not allowed)
         3) used as fg plane alpha, even fg format is A8
 * @param bg Pointer to the background fb
 * @param bf_rect Pointer to rect of the background fb, can be NULL
 * @param bg_color Background color
         1) used as bg plane color, when bg is NULL
         2) used as bg pixel rgb color component, when bg format is A8 (A4/1 not allowed)
 * @param blending Blending mode
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_blend2(const struct device *dev,
		int inst, const display_buffer_t *dest,
		const display_buffer_t *fg, const display_rect_t *fg_rect, display_color_t fg_color,
		const display_buffer_t *bg, const display_rect_t *bg_rect, display_color_t bg_color,
		display_blending_t blending)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->blend2(dev, inst, dest, fg, fg_rect, fg_color, bg,
				bg_rect, bg_color, blending);
}

/**
 * @brief Transform an image to a framebuffer
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param dest Pointer to the destination fb
 * @param src Pointer to the source fb whose address must be the origin image address before transformation
 * @param matrix Pointer to the transform matrix
 * @param color ARGB-8888 color value whose' alpha channel is used as global alpha for blending
 * @param blending Blending mode
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_transform(const struct device *dev,
		int inst, const display_buffer_t *dest, const display_buffer_t *src,
		const display_rect_t *rect, const display_matrix_t *matrix,
		display_color_t color, display_blending_t blending)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	if (api->transform) {
		return api->transform(dev, inst, dest, src, rect, matrix, color, blending);
	}

	return -ENOTSUP;
}

/**
 * @brief Composing layers to diplay device or target framebuffer
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param target Target buffer, set NULL if output to display device
 * @param layers Array of layers
 * @param num_layers Number of layers
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_compose(const struct device *dev,
		int inst, const display_buffer_t *target,
		const display_layer_t *layers, int num_layers)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->compose(dev, inst, target, layers, num_layers);
}

/**
 * @brief Composing layers to diplay device or target framebuffer
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param layer_idx layer index to upload clut
 * @param size Number of colors in the color look up table
 * @param clut Pointer to the color look up table
 *
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static inline int dma2d_set_clut(const struct device *dev,
		int inst, uint16_t layer_idx, uint16_t size, const uint32_t *clut)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	if (api->set_clut) {
		return api->set_clut(dev, inst, layer_idx, size, clut);
	}

	return -ENOTSUP;
}

/**
 * @brief Polling display engine complete
 *
 * @param dev Pointer to device structure
 * @param inst Instance id returned in open()
 * @param timeout_ms Timeout duration in milliseconds
 *
 * @retval 0 on success else negative errno code.
 */
static inline int dma2d_poll(const struct device *dev,
		int inst, int timeout_ms)
{
	struct dma2d_driver_api *api = (struct dma2d_driver_api *)dev->api;

	return api->poll(dev, inst, timeout_ms);
}

#ifdef __cplusplus
}
#endif

/**
 * @}
 */

#endif /* HAL_ACTIONS_INCLUDE_DRIVERS_DISPLAY_DMA2D_H_ */
