/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 ******************************************************************************
 * @file    dma2d_hal.c
 * @brief   DMA2D HAL module driver.
 *          This file provides firmware functions to manage the following
 *          functionalities of the DMA2D peripheral:
 *           + Initialization and de-initialization functions
 *           + IO operation functions
 *           + Peripheral Control functions
 *           + Peripheral State and Errors functions
 *
 @verbatim
 ==============================================================================
                       ##### How to use this driver #####
 ==============================================================================
   [..]
     (#) Initialize the DMA2D module using hal_dma2d_init() function.
     (#) Program the required configuration through the following parameters:
         the transfer mode, the output color mode and the output offset using
         hal_dma2d_config_output() function.
     (#) Program the required configuration through the following parameters:
        -@-   the input color mode, the input color, the input alpha value, the alpha mode,
             the red/blue swap mode, the inverted alpha mode and the input offset using
             hal_dma2d_config_layer() function for foreground or/and background layer.
        -@-   the rotation configuration using hal_dma2d_config_transform.
    *** Polling mode IO operation ***
    =================================
   [..]
      (#) Configure pdata parameter (explained hereafter), destination and data length
          and enable the transfer using hal_dma2d_start().
      (#) Wait for end of transfer using hal_dma2d_poll_transfer(), at this stage
          user can specify the value of timeout according to his end application.
    *** Interrupt mode IO operation ***
    ===================================
    [..]
      (#) Use function @ref hal_dma2d_register_callback() to register user callbacks.
      (#) Configure pdata parameter, destination and data length and enable
          the transfer using hal_dma2d_start().
      (#) At the end of data transfer dma2d_device_handler() function is executed and user can
          add his own function by customization of function pointer xfer_callback (member
          of DMA2D handle structure).
      (#) In case of error, the dma2d_device_handler() function calls the callback
          xfer_error_callback.
        -@-   In Register-to-Memory transfer mode, pdata parameter is the register
              color, in Memory-to-memory or Memory-to-Memory with pixel format
              conversion pdata is the source address.
        -@-   Configure the foreground source address, the background source address,
              the destination and data length then Enable the transfer using
              hal_dma2d_blending_start() either in polling mode or interrupt mode.
        -@-   hal_dma2d_blending_start() function is used if the memory to memory
              with blending transfer mode is selected.
        -@-   hal_dma2d_transform_start() function is used if the memory to memory
              with rotation transfer mode is selected.
        -@-   hal_dma2d_clut_load_start() function is used if the layer's color lookup table
              is required to update.
     (#) To control the DMA2D state, use the following function: hal_dma2d_get_state().
     (#) To read the DMA2D error code, use the following function: hal_dma2d_get_error().
    *** Callback registration ***
    ===================================
    [..]
     (#) Use function @ref hal_dma2d_register_callback() to register a user callback.
     (#) Function @ref hal_dma2d_register_callback() allows to register the callbacks:
         This function takes as parameters the HAL peripheral handle
         and a pointer to the user callback function.
     (#) Use function @ref hal_dma2d_unregister_callback() to reset a callback to the default
         weak (surcharged) function.
    [..]
     (@) You can refer to the DMA2D HAL driver header file for more useful macros
 @endverbatim
 */

/* Includes ------------------------------------------------------------------*/
#include <string.h>
#include <assert.h>
#include <display/draw/sw_math.h>
#include <display/dma2d_hal.h>
#include <linker/linker-defs_acts.h>
#include <zephyr/tracing/tracing.h>

/** @defgroup DMA2D  DMA2D
 * @brief DMA2D HAL module driver
 * @{
 */

/* Private types -------------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/** @defgroup DMA2D_Private_Constants DMA2D Private Constants
 * @{
 */
#define FULL_DEV_IDX  0
#define LITE_DEV_IDX  1
/**
 * @}
 */

/* Private variables ---------------------------------------------------------*/
/* DMA2D global enable bit */
static bool global_en = true;
/* DMA2D device initialize or not ? */
static bool dma2d_dev_initialized = false;
/* DMA2D device handle */
static const struct device *dma2d_dev[2];
static struct dma2d_capabilities dma2d_cap[2];

/* Private constants ---------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
#define IS_DMA2D_LAYER(layer)             (((layer) == HAL_DMA2D_BACKGROUND_LAYER) || ((layer) == HAL_DMA2D_FOREGROUND_LAYER))

#define IS_DMA2D_MODE(mode)               (((mode) == HAL_DMA2D_R2M)          || ((mode) == HAL_DMA2D_M2M) || \
                                           ((mode) == HAL_DMA2D_M2M_BLEND)    || ((mode) == HAL_DMA2D_M2M_BLEND_FG) || \
                                           ((mode) == HAL_DMA2D_M2M_BLEND_BG) || ((mode) == HAL_DMA2D_M2M_TRANSFORM))

#define IS_DMA2D_LINE(line)               ((line) <= HAL_DMA2D_LINE)
#define IS_DMA2D_PIXEL(pixel)             ((pixel) <= HAL_DMA2D_PIXEL)
#define IS_DMA2D_PITCH(pitch)             ((pitch) <= HAL_DMA2D_PITCH)

#define IS_DMA2D_ALPHA_MODE(alpha_mode)   (((alpha_mode) == HAL_DMA2D_NO_MODIF_ALPHA) || \
                                           ((alpha_mode) == HAL_DMA2D_REPLACE_ALPHA)  || \
                                           ((alpha_mode) == HAL_DMA2D_COMBINE_ALPHA))

/* Private function prototypes -----------------------------------------------*/
/** @addtogroup DMA2D_Private_Functions DMA2D Private Functions
 * @{
 */
static int dma2d_set_config(hal_dma2d_handle_t *hdma2d, uint32_t fg_address,
				    uint32_t bg_address, uint32_t dst_address, uint32_t width,
				    uint32_t height);
static void dma2d_set_dst_buffer(hal_dma2d_handle_t *hdma2d, display_buffer_t *dst,
					uint32_t dst_address, uint32_t width, uint32_t height);
static void dma2d_set_src_buffer(hal_dma2d_handle_t *hdma2d, uint16_t layer_idx,
					uint32_t src_address);
/**
 * @}
 */

/* Private functions ---------------------------------------------------------*/
/**
 * @brief  Get the DMA2D device
 * @retval Pointer to the DMA2D device structure
 */
static const struct device *dma2d_get_device(uint32_t preferred_modes)
{
	const uint32_t FULL_FEATURE_MODES = HAL_DMA2D_M2M_BLEND |
			HAL_DMA2D_M2M_BLEND_FG | HAL_DMA2D_M2M_BLEND_BG |
			HAL_DMA2D_M2M_TRANSFORM | HAL_DMA2D_M2M_TRANSFORM_BLEND;
	const struct device *device = NULL;

	if (dma2d_dev_initialized == false) {
		dma2d_dev_initialized = true;

		dma2d_dev[FULL_DEV_IDX] = DEVICE_DT_GET_OR_NULL(DT_NODELABEL(dma2d));
		if (device_is_ready(dma2d_dev[FULL_DEV_IDX])) {
			dma2d_get_capabilities(dma2d_dev[FULL_DEV_IDX], &dma2d_cap[FULL_DEV_IDX]);
		} else {
			dma2d_dev[FULL_DEV_IDX] = NULL;
		}

		dma2d_dev[LITE_DEV_IDX] = DEVICE_DT_GET_OR_NULL(DT_NODELABEL(dma2dlite));
		if (device_is_ready(dma2d_dev[LITE_DEV_IDX])) {
			dma2d_get_capabilities(dma2d_dev[LITE_DEV_IDX], &dma2d_cap[LITE_DEV_IDX]);
		} else {
			dma2d_dev[LITE_DEV_IDX] = NULL;
		}
	}

	if (!(preferred_modes & FULL_FEATURE_MODES) && dma2d_dev[LITE_DEV_IDX]) {
		if (!(preferred_modes & HAL_DMA2D_R2M) || dma2d_cap[LITE_DEV_IDX].support_clear) {
			device = dma2d_dev[LITE_DEV_IDX];
		}
	}

	if (device == NULL) {
		device = dma2d_dev[FULL_DEV_IDX];
	}

	assert(device != NULL);

	return device;
}

static bool is_dma2d_device_ready(const struct device *device)
{
	if (device == NULL) {
		return false;
	}

	if (!global_en && device == dma2d_dev[FULL_DEV_IDX]) {
		return false;
	}

	return true;
}

/* Exported functions --------------------------------------------------------*/
/** @defgroup DMA2D_Exported_Functions DMA2D Exported Functions
 * @{
 */

/** @defgroup DMA2D_Exported_Functions_Group1 Initialization and de-initialization functions
 *  @brief   Initialization and Configuration functions
 *
@verbatim
 ===============================================================================
                ##### Initialization and Configuration functions #####
 ===============================================================================
    [..]  This section provides functions allowing to:
      (+) Initialize and configure the DMA2D
      (+) De-initialize the DMA2D

@endverbatim
 * @{
 */

/**
 * @brief  DMA2D callback from device driver, may called in interrupt routine
 * @param err_code DMA2D device error code
 * @param cmd_seq Current DMA2D device command sequence
 * @param user_data Address of structure hal_dma2d_handle_t
 */
void dma2d_device_handler(int err_code, uint16_t cmd_seq, void *user_data)
{
	hal_dma2d_handle_t *hdma2d = user_data;
	uint32_t error_code;

	/* Update error code */
	error_code = (err_code != 0) ? HAL_DMA2D_ERROR_TIMEOUT : HAL_DMA2D_ERROR_NONE;

	if (hdma2d->xfer_callback != NULL) {
		/* Transfer error Callback */
		hdma2d->xfer_callback(hdma2d, cmd_seq, error_code);
	}

	atomic_dec(&hdma2d->xfer_count);
}

/**
 * @brief  Initialize the DMA2D peripheral and create the associated handle.
 * @param  hdma2d pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @param preferred_modes "bitwise or" of output modes that maybe used.
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_init(hal_dma2d_handle_t *hdma2d, uint32_t preferred_modes)
{
	/* Check the Parameter */
	if (hdma2d == NULL) {
		return -EINVAL;
	}

	/* Initialize the handle */
	memset(hdma2d, 0, sizeof(*hdma2d));
    hdma2d->trans_cfg.scale_x = HAL_DMA2D_SCALE_NONE;
    hdma2d->trans_cfg.scale_y = HAL_DMA2D_SCALE_NONE;

	/* Check the DMA2D peripheral existence */
	hdma2d->device = dma2d_get_device(preferred_modes);
	if (hdma2d->device == NULL) {
		return -ENODEV;
	}

	/* Open the DMA2D device instance */
	hdma2d->instance = dma2d_open(hdma2d->device, 0);
	if (hdma2d->instance < 0) {
		return -EBUSY;
	}

	/* Register the DMA2D device instance callback */
	dma2d_register_callback(hdma2d->device, hdma2d->instance, dma2d_device_handler, hdma2d);

	atomic_set(&hdma2d->xfer_count, 0);

	return 0;
}

/**
 * @brief  Deinitializes the DMA2D peripheral registers to their default reset
 *         values.
 * @param  hdma2d pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_deinit(hal_dma2d_handle_t *hdma2d)
{
	/* Check the DMA2D peripheral State */
	if (hdma2d == NULL || hdma2d->device == NULL) {
		return -EINVAL;
	}

	/* Close the DMA2D device instance */
	dma2d_close(hdma2d->device, hdma2d->instance);

	/* Assign invald value */
	hdma2d->device = NULL;
	hdma2d->instance = -1;

	return 0;
}

/**
 * @brief  Register a User DMA2D Callback
 *         To be used instead of the weak (surcharged) predefined callback
 * @param hdma2d DMA2D handle
 * @param callback_fn pointer to the callback function
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_register_callback(hal_dma2d_handle_t *hdma2d, hal_dma2d_callback_t callback_fn)
{
	int status = 0;

	if (callback_fn == NULL) {
		return -EINVAL;
	}

	if (HAL_DMA2D_STATE_READY == hal_dma2d_get_state(hdma2d)) {
		hdma2d->xfer_callback = callback_fn;
	} else {
		status =  -EBUSY;
	}

	return status;
}

/**
 * @brief  Unregister a DMA2D Callback
 *         DMA2D Callback is redirected to the weak (surcharged) predefined callback
 * @param hdma2d DMA2D handle
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_unregister_callback(hal_dma2d_handle_t *hdma2d)
{
	int status = 0;

	if (HAL_DMA2D_STATE_READY == hal_dma2d_get_state(hdma2d)) {
		hdma2d->xfer_callback = NULL;
	} else {
		status =  -EBUSY;
	}

	return status;
}

/**
 * @}
 */


/** @defgroup DMA2D_Exported_Functions_Group2 IO operation functions
 *  @brief   IO operation functions
 *
@verbatim
 ===============================================================================
                      #####  IO operation functions  #####
 ===============================================================================
    [..]  This section provides functions allowing to:
      (+) Configure the pdata, destination address and data size then
          start the DMA2D transfer.
      (+) Configure the source for foreground and background, destination address
          and data size then start a MultiBuffer DMA2D transfer.
      (+) Configure the pdata, destination address and data size then
          start the DMA2D transfer with interrupt.
      (+) Configure the source for foreground and background, destination address
          and data size then start a MultiBuffer DMA2D transfer with interrupt.
      (+) Poll for transfer complete.
      (+) handle DMA2D interrupt request.


@endverbatim
 * @{
 */

/**
 * @brief  Start the DMA2D Transfer.
 * @param  hdma2d     Pointer to a hal_dma2d_handle_t structure that contains
 *                     the configuration information for the DMA2D.
 * @param  pdata      Configure the source memory Buffer address if
 *                     Memory-to-Memory or Memory-to-Memory with pixel format
 *                     conversion mode is selected, or configure
 *                     the color value if Register-to-Memory mode is selected.
 * @param  dst_address The destination memory Buffer address.
 * @param  width      The width of data to be transferred from source to destination (expressed in number of pixels per line).
 * @param  height     The height of data to be transferred from source to destination (expressed in number of lines).
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
int hal_dma2d_start(hal_dma2d_handle_t *hdma2d, uint32_t pdata, uint32_t dst_address,
			      uint32_t width, uint32_t height)
{
	return dma2d_set_config(hdma2d, pdata, 0, dst_address, width, height);
}

/**
 * @brief  Start the multi-source DMA2D Transfer.
 * @param  hdma2d      Pointer to a hal_dma2d_handle_t structure that contains
 *                      the configuration information for the DMA2D.
 * @param  fg_address The source memory Buffer address for the foreground layer.
 * @param  bg_address The source memory Buffer address for the background layer.
 * @param  dst_address  The destination memory Buffer address.
 * @param  width       The width of data to be transferred from source to destination (expressed in number of pixels per line).
 * @param  height      The height of data to be transferred from source to destination (expressed in number of lines).
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
int hal_dma2d_blending_start(hal_dma2d_handle_t *hdma2d, uint32_t fg_address,
				       uint32_t bg_address, uint32_t dst_address, uint32_t width,
				       uint32_t height)
{
	return dma2d_set_config(hdma2d, fg_address, bg_address, dst_address, width, height);
}

/**
 * @brief  Start the DMA2D Rotation Transfer with interrupt enabled.
 *
 * The source size must be square, and only the ring area defined in hal_dma2d_rotation_cfg_t
 * is rotated, and the pixels inside the inner ring can be filled with constant
 * color defined in hal_dma2d_rotation_cfg_t.
 *
 * @param  hdma2d     Pointer to a hal_dma2d_handle_t structure that contains
 *                     the configuration information for the DMA2D.
 * @param  src_address The source memory Buffer start address.
 * @param  dst_address The destination memory Buffer address.
 * @param  x        X coord of top-left corner of dest area.
 * @param  y        Y coord of top-left corner of dest area.
 * @param  width    Width of dest area.
 * @param  height   Height of dest area.
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
int hal_dma2d_transform_start(hal_dma2d_handle_t *hdma2d, uint32_t src_address, uint32_t dst_address,
		int16_t x, int16_t y, uint16_t width, uint16_t height)
{
	hal_dma2d_transform_cfg_t *cfg = &hdma2d->trans_cfg;
	hal_dma2d_layer_cfg_t *layer = &hdma2d->layer_cfg[HAL_DMA2D_FOREGROUND_LAYER];
	display_buffer_t dst;
	int32_t sw_x0 = cfg->matrix.tx;
	int32_t sw_y0 = cfg->matrix.ty;
	int res = 0;

	/* Check the peripheral existence */
	if (!is_dma2d_device_ready(hdma2d->device)) {
		return -ENODEV;
	}

	dma2d_set_dst_buffer(hdma2d, &dst, dst_address, width, height);
	dma2d_set_src_buffer(hdma2d, HAL_DMA2D_FOREGROUND_LAYER, src_address);

	x -= cfg->image_x0;
	y -= cfg->image_y0;

	cfg->matrix.tx += y * cfg->matrix.shx + x * cfg->matrix.sx;
	cfg->matrix.ty += y * cfg->matrix.sy + x * cfg->matrix.shy;
	cfg->color.full = hdma2d->layer_cfg[HAL_DMA2D_FOREGROUND_LAYER].input_alpha;

	res = dma2d_transform(hdma2d->device, hdma2d->instance, &dst, &layer->src_buf,
					&layer->src_rect, &cfg->matrix, cfg->color,
					(hdma2d->output_cfg.mode == HAL_DMA2D_M2M_TRANSFORM_BLEND) ?
					DISPLAY_BLENDING_COVERAGE : DISPLAY_BLENDING_NONE);
	if (res >= 0) {
		atomic_inc(&hdma2d->xfer_count);
	}

	cfg->matrix.tx = sw_x0;
	cfg->matrix.ty = sw_y0;

	return res;
}

/**
 * @brief  Start DMA2D CLUT Loading.
 * @param  hdma2d   Pointer to a DMA2D_HandleTypeDef structure that contains
 *                   the configuration information for the DMA2D.
 * @param  layer_idx DMA2D Layer index.
 *                   This parameter can be one of the following values:
 *                   DMA2D_BACKGROUND_LAYER(0) / DMA2D_FOREGROUND_LAYER(1)
 * @param  size  Number of colors in the color look up table
 * @param  clut  Pointer to the color look up table.
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
int hal_dma2d_clut_load_start(hal_dma2d_handle_t *hdma2d, uint16_t layer_idx, uint16_t size, const uint32_t *clut)
{
	int res = 0;

	/* Check the peripheral existence */
	if (!is_dma2d_device_ready(hdma2d->device)) {
		return -ENODEV;
	}

	if (layer_idx > HAL_DMA2D_FOREGROUND_LAYER) {
		return -EINVAL;
	}

	res = dma2d_set_clut(hdma2d->device, hdma2d->instance, layer_idx + 1, size, clut);
	if (res >= 0) {
		atomic_inc(&hdma2d->xfer_count);
	}

	return res;
}

/**
 * @brief  Polling for transfer complete.
 * @param  hdma2d Pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @param  timeout timeout duration in milliseconds, if negative, means wait forever
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_poll_transfer(hal_dma2d_handle_t *hdma2d, int32_t timeout)
{
 	int status = 0;

	/* Check the peripheral existence */
	if (hdma2d->device == NULL) {
		return -ENODEV;
	}

	if (HAL_DMA2D_STATE_BUSY != hal_dma2d_get_state(hdma2d)) {
		return 0;
	}

	if (dma2d_poll(hdma2d->device, hdma2d->instance, timeout)) {
		status = -ETIME;
	}

	return status;
}

/**
 * @}
 */

/** @defgroup DMA2D_Exported_Functions_Group3 Peripheral Control functions
 *  @brief    Peripheral Control functions
 *
@verbatim
 ===============================================================================
                    ##### Peripheral Control functions #####
 ===============================================================================
    [..]  This section provides functions allowing to:
      (+) Configure the DMA2D transfer mode and output parameters.
      (+) Configure the DMA2D foreground or background layer parameters.
      (+) Configure the DMA2D rotation parameters.

@endverbatim
 * @{
 */

/**
 * @brief  Configure the DMA2D transfer mode and output according to the
 *         specified parameters in the hal_dma2d_handle_t.
 * @param  hdma2d Pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_config_output(hal_dma2d_handle_t *hdma2d)
{
	return 0;
}

/**
 * @brief  Configure the DMA2D Layer according to the specified
 *         parameters in the hal_dma2d_handle_t.
 * @param  hdma2d Pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @param  layer_idx DMA2D Layer index.
 *                   This parameter can be one of the following values:
 *                   HAL_DMA2D_BACKGROUND_LAYER(0) / HAL_DMA2D_FOREGROUND_LAYER(1)
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_config_layer(hal_dma2d_handle_t *hdma2d, uint16_t layer_idx)
{
	hal_dma2d_layer_cfg_t *cfg = &hdma2d->layer_cfg[layer_idx];

	if (layer_idx == HAL_DMA2D_FOREGROUND_LAYER) {
		if (cfg->alpha_mode == HAL_DMA2D_NO_MODIF_ALPHA) {
			cfg->input_alpha |= 0xff000000;
		} else if (cfg->alpha_mode == HAL_DMA2D_REPLACE_ALPHA) {
			return -ENOTSUP;
		}
	}

	return 0;
}

/**
 * @brief  Configure the DMA2D Rotation according to the specified
 *         parameters in the hal_dma2d_handle_t.
 * @param  hdma2d Pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @retval 0 on success else negative errno code.
 */
int hal_dma2d_config_transform(hal_dma2d_handle_t *hdma2d)
{
	hal_dma2d_transform_cfg_t *cfg = &hdma2d->trans_cfg;
	uint16_t revert_angle, revert_scale_x, revert_scale_y;
	int32_t pivot_x, pivot_y;
	int32_t width = hdma2d->layer_cfg[HAL_DMA2D_FOREGROUND_LAYER].src_rect.w;
	int32_t height = hdma2d->layer_cfg[HAL_DMA2D_FOREGROUND_LAYER].src_rect.h;

	/* Just assume the top-left coordinate of the source before transformation
	 * is (0, 0) in the display coordinate system.
	 */
	switch (cfg->mode) {
	case HAL_DMA2D_ROT_90:
		cfg->matrix = (display_matrix_t) {
			.sx = 0, .shx = FIXEDPOINT12(1), .tx = 0,
			.shy = FIXEDPOINT12(-1), .sy = 0, .ty = FIXEDPOINT12(height - 1),
		};
		return 0;

	case HAL_DMA2D_ROT_180:
		cfg->matrix = (display_matrix_t) {
			.sx = FIXEDPOINT12(-1), .shx = 0, .tx = FIXEDPOINT12(width - 1),
			.shy = 0, .sy = FIXEDPOINT12(-1), .ty = FIXEDPOINT12(height - 1),
		};
		return 0;

	case HAL_DMA2D_ROT_270:
		cfg->matrix = (display_matrix_t) {
			.sx = 0, .shx = FIXEDPOINT12(-1), .tx = FIXEDPOINT12(width - 1),
			.shy = FIXEDPOINT12(1), .sy = 0, .ty = 0,
		};
		return 0;

	case HAL_DMA2D_FLIP_H:
		cfg->matrix = (display_matrix_t) {
			.sx = FIXEDPOINT12(-1), .shx = 0, .tx = FIXEDPOINT12(width - 1),
			.shy = 0, .sy = FIXEDPOINT12(1), .ty = 0,
		};
		return 0;

	case HAL_DMA2D_FLIP_V:
		cfg->matrix = (display_matrix_t) {
			.sx = FIXEDPOINT12(1), .shx = 0, .tx = 0,
			.shy = 0, .sy = FIXEDPOINT12(-1), .ty = FIXEDPOINT12(height - 1),
		};
		return 0;

	case HAL_DMA2D_ROT2D:
	default:
		break;
	}

	/* Check the parameters */
	if (cfg->angle >= 3600) {
		return -EINVAL;
	}

	/* only support scaling up */
	if (cfg->scale_x < HAL_DMA2D_SCALE_NONE ||
		cfg->scale_y < HAL_DMA2D_SCALE_NONE) {
		return -EINVAL;
	}

	pivot_x = FIXEDPOINT12(cfg->pivot_x);
	pivot_y = FIXEDPOINT12(cfg->pivot_y);
	revert_scale_x = HAL_DMA2D_SCALE_NONE * HAL_DMA2D_SCALE_NONE / cfg->scale_x;
	revert_scale_y = HAL_DMA2D_SCALE_NONE * HAL_DMA2D_SCALE_NONE / cfg->scale_y;

	revert_angle = 3600 - cfg->angle;

	/* coordinates in the destination coordinate system */
	cfg->matrix.tx = PX_FIXEDPOINT12(0);
	cfg->matrix.ty = PX_FIXEDPOINT12(0);
	cfg->matrix.sx = FIXEDPOINT12(1);
	cfg->matrix.shy = FIXEDPOINT12(0);
	cfg->matrix.shx = FIXEDPOINT12(0);
	cfg->matrix.sy = FIXEDPOINT12(1);

	/* rotate back to the source coordinate system */
	sw_transform_point32_rot_first(&cfg->matrix.tx, &cfg->matrix.ty,
			cfg->matrix.tx, cfg->matrix.ty,
			pivot_x, pivot_y, revert_angle, revert_scale_x, revert_scale_y, 8);
	sw_transform_point32_rot_first(&cfg->matrix.sx, &cfg->matrix.shy,
			cfg->matrix.sx, cfg->matrix.shy,
			FIXEDPOINT12(0), FIXEDPOINT12(0), revert_angle, revert_scale_x, revert_scale_y, 8);
	sw_transform_point32_rot_first(&cfg->matrix.shx, &cfg->matrix.sy,
			cfg->matrix.shx, cfg->matrix.sy,
			FIXEDPOINT12(0), FIXEDPOINT12(0), revert_angle, revert_scale_x, revert_scale_y, 8);

	/* move to the source pixel coordinate system */
	cfg->matrix.tx -= PX_FIXEDPOINT12(0);
	cfg->matrix.ty -= PX_FIXEDPOINT12(0);

	return 0;
}

/**
 * @}
 */


/** @defgroup DMA2D_Exported_Functions_Group4 Peripheral State and Error functions
 *  @brief    Peripheral State functions
 *
@verbatim
 ===============================================================================
                  ##### Peripheral State and Errors functions #####
 ===============================================================================
    [..]
    This subsection provides functions allowing to:
      (+) Get the DMA2D state
      (+) Get the DMA2D error code

@endverbatim
 * @{
 */

/**
 * @brief  Return the DMA2D state
 * @param  hdma2d pointer to a hal_dma2d_handle_t structure that contains
 *                 the configuration information for the DMA2D.
 * @retval HAL state
 */
hal_dma2d_state_e hal_dma2d_get_state(hal_dma2d_handle_t *hdma2d)
{
	if (!global_en || hdma2d == NULL || hdma2d->device == NULL) {
		return HAL_DMA2D_STATE_RESET;
	} else if (atomic_get(&hdma2d->xfer_count) > 0) {
		return HAL_DMA2D_STATE_BUSY;
	} else {
		return HAL_DMA2D_STATE_READY;
	}
}

/**
 * @}
 */

/**
 * @}
 */


/** @defgroup DMA2D_Private_Functions DMA2D Private Functions
 * @{
 */

static void dma2d_set_dst_buffer(hal_dma2d_handle_t *hdma2d, display_buffer_t *dst,
					uint32_t dst_address, uint32_t width, uint32_t height)
{
	dst->desc.width = width;
	dst->desc.height = height;
	dst->desc.pixel_format = hdma2d->output_cfg.color_format;
	dst->desc.pitch = hdma2d->output_cfg.pitch;
	dst->addr = dst_address;
}

static void dma2d_set_src_buffer(hal_dma2d_handle_t *hdma2d, uint16_t layer_idx,
					uint32_t src_address)
{
	hdma2d->layer_cfg[layer_idx].src_buf.addr = src_address;
}

/**
 * @brief  Set the DMA2D transfer parameters.
 * @param  hdma2d     Pointer to a hal_dma2d_handle_t structure that contains
 *                     the configuration information for the specified DMA2D.
 * @param  fg_address The source memory Buffer address for the foreground layer.
 * @param  bg_address The source memory Buffer address for the background layer.
 * @param  dst_address The destination memory Buffer address.
 * @param  width      The width of data to be transferred from source to destination.
 * @param  height     The height of data to be transferred from source to destination.
 * @retval command sequence (uint16_t) on success else negative errno code.
 */
static int dma2d_set_config(hal_dma2d_handle_t *hdma2d, uint32_t fg_address,
				     uint32_t bg_address, uint32_t dst_address, uint32_t width,
				     uint32_t height)
{
	display_buffer_t dst;
	hal_dma2d_layer_cfg_t *fg = &hdma2d->layer_cfg[HAL_DMA2D_FOREGROUND_LAYER];
	hal_dma2d_layer_cfg_t *bg = &hdma2d->layer_cfg[HAL_DMA2D_BACKGROUND_LAYER];
	display_color_t fg_color, bg_color;
	int res = 0;

	/* Check the peripheral existence */
	if (!is_dma2d_device_ready(hdma2d->device)) {
		return -ENODEV;
	}

	/* Check the parameters */
	if (!IS_DMA2D_PIXEL(width) || !IS_DMA2D_LINE(height)) {
		return -EINVAL;
	}

	dma2d_set_dst_buffer(hdma2d, &dst, dst_address, width, height);

	fg_color.full = hdma2d->layer_cfg[HAL_DMA2D_FOREGROUND_LAYER].input_alpha; /* ARGB8888 */
	bg_color.full = hdma2d->layer_cfg[HAL_DMA2D_BACKGROUND_LAYER].input_alpha; /* ARGB8888 */

	switch (hdma2d->output_cfg.mode) {
	case HAL_DMA2D_R2M:
		fg_color.full = fg_address;
		res = dma2d_clear(hdma2d->device, hdma2d->instance, &dst, fg_color);
		break;
	case HAL_DMA2D_M2M:
		dma2d_set_src_buffer(hdma2d, HAL_DMA2D_FOREGROUND_LAYER, fg_address);
		res = dma2d_blit_rect(hdma2d->device, hdma2d->instance, &dst, &fg->src_buf, &fg->src_rect);
		break;
	case HAL_DMA2D_M2M_BLEND:
		dma2d_set_src_buffer(hdma2d, HAL_DMA2D_FOREGROUND_LAYER, fg_address);
		dma2d_set_src_buffer(hdma2d, HAL_DMA2D_BACKGROUND_LAYER, bg_address);
		res = dma2d_blend2(hdma2d->device, hdma2d->instance, &dst,
						&fg->src_buf, &fg->src_rect, fg_color,
						&bg->src_buf, &bg->src_rect, bg_color,
						DISPLAY_BLENDING_COVERAGE);
		break;
	case HAL_DMA2D_M2M_BLEND_FG:
		fg_color.full = fg_address;
		dma2d_set_src_buffer(hdma2d, HAL_DMA2D_BACKGROUND_LAYER, bg_address);
		res = dma2d_blend2(hdma2d->device, hdma2d->instance, &dst, NULL, NULL,
						fg_color, &bg->src_buf, &bg->src_rect, bg_color,
						DISPLAY_BLENDING_COVERAGE);
		break;
	case HAL_DMA2D_M2M_BLEND_BG:
		bg_color.full = bg_address;
		dma2d_set_src_buffer(hdma2d, HAL_DMA2D_FOREGROUND_LAYER, fg_address);
		res = dma2d_blend2(hdma2d->device, hdma2d->instance, &dst,
						&fg->src_buf, &fg->src_rect, fg_color,
						NULL, NULL, bg_color, DISPLAY_BLENDING_COVERAGE);
		break;
	default:
		res = -EINVAL;
		break;
	}

	if (res >= 0) {
		atomic_inc(&hdma2d->xfer_count);
	}

	return res;
}

/**
 * @brief  Global enable/disable DMAD functions
 * @param  enabled enable or not
 * @retval N/A
 */
void hal_dma2d_set_global_enabled(bool enabled)
{
	const struct device *dma2d_dev = dma2d_get_device(HAL_DMA2D_M2M_BLEND);

	if (dma2d_dev == NULL || enabled == global_en) {
		return;
	}

	if (!enabled) {
		global_en = false;
		dma2d_control(dma2d_dev, DMA2D_CTRL_WORK_MODE,
				(void *)DMA2D_MODE_DISPLAY_ONLY, NULL);
	} else {
		global_en = true;
		dma2d_control(dma2d_dev, DMA2D_CTRL_WORK_MODE,
				(void *)DMA2D_MODE_DEFAULT, NULL);
	}
}

/**
 * @}
 */

/**
 * @}
 */
