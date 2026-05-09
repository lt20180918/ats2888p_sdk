/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/*********************
 *      INCLUDES
 *********************/
#include "../lvgl_porting.h"
#include "../decoder/lv_img_decoder_acts.h"

#ifdef CONFIG_LVGL_USE_IMG_DECODER_ACTS_RES
#  include <lvgl/lvgl_img_res_decoder.h>
#endif

/**********************
 *   GLOBAL FUNCTIONS
 **********************/
lv_res_t lv_port_init(void)
{
    lv_init();

    lv_img_decoder_acts_basic_init();

#if defined(CONFIG_LVGL_USE_IMG_DECODER_ACTS_RES)
	lvgl_img_decoder_acts_res_init();
#endif

    return LV_RES_OK;
}
