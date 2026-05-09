/*
 * Copyright (c) 2018 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef DISPLAY_TRACING_DEF_H_
#define DISPLAY_TRACING_DEF_H_

/* Below IDs are user defined IDs used with systemview */
#define SYS_TRACE_ID_USR_OFFSET              (200u)

#define SYS_TRACE_ID_TP_IRQ                  (1u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_TP_READ                 (2u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_KEY_READ                (3u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_VSYNC                   (4u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_LCD_POST                (5u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_LCD_POST_OVERTIME       (6u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_DE_DRAW                 (7u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_DMA2D_EN                (8u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_COMPOSER_OVERFLOW       (9u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_COMPOSER_OVERVSYNC      (10u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_IMG_DECODE              (11u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_IMG_HW_DECODE           (12u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_GUI_INIT                (20u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_DEINIT              (21u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_CLEAR               (22u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_TASK                (23u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_INDEV_TASK          (24u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_REFR_TASK           (25u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_DISPLAY_CREATE      (26u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_DISPLAY_DELETE      (27u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_WIDGET_DRAW         (28u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_WIDGET_CREATE       (29u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_WIDGET_DELETE       (30u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_DRAW_COMPLEX        (31u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_UPDATE_LAYOUT       (32u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_EVENT               (33u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_WAIT                (34u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_GUI_WAIT_DRAW           (35u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_VIEW_CREATE             (40u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_PRELOAD            (41u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_LAYOUT             (42u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_PAUSE              (43u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_RESUME             (44u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_DELETE             (45u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_SETPROP            (46u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_DRAW               (47u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_POST               (48u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_PROC_CB            (49u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_SCROLL_CB          (50u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_MONITOR_CB         (51u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_KEYEVENT_CB        (52u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_SCROLL_EFFECT      (53u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_SWITCH_EFFECT      (54u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_VIEW_SWAPBUF            (55u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_RES_SCENE_LOAD          (60u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_PICS_LOAD           (61u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_STRS_LOAD           (62u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_BMP_LOAD_0          (63u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_BMP_LOAD_1          (64u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_BMP_LOAD_2          (65u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_CHECK_PRELOAD       (66u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_PICS_PRELOAD        (67u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_UNLOAD              (68u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_SCENE_PRELOAD_0     (69u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_SCENE_PRELOAD_1     (70u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_SCENE_PRELOAD_2     (71u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_SCENE_PRELOAD_3     (72u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_PRELOAD_ADD     	 (73u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_PRELOAD_CANCEL      (74u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_PRELOAD_ALLOC       (75u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_RES_PRELOAD_FREE        (76u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_FLASH_READ              (80u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_FLASH_WRITE             (81u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_FLASH_ERASE             (82u + SYS_TRACE_ID_USR_OFFSET)
#define SYS_TRACE_ID_FLASH_FLUSH             (83u + SYS_TRACE_ID_USR_OFFSET)

#define SYS_TRACE_ID_PIC_DECOMPRESS          (90u + SYS_TRACE_ID_USR_OFFSET)

/**
 * @brief Tracing APIs
 * @defgroup tracing_apis Tracing APIs
 * @{
 */

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 */
#define sys_trace_void(id)

/**
 * @brief Can be called with any id signifying ending a call
 * @param id ID of the operation that was completed
 */
#define sys_trace_end_call(id)

/**
 * @brief Can be called with any id signifying ending a call
 * @param id ID of the operation that was completed
 * @param retv return value of the operation that was completed
 */
#define sys_trace_end_call_u32(id, retv)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 */
#define sys_trace_u32(id, p1)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 */
#define sys_trace_u32x2(id, p1, p2)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 */
#define sys_trace_u32x3(id, p1, p2, p3)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 */
#define sys_trace_u32x4(id, p1, p2, p3, p4)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 * @param p5 5th integer parameter
 */
#define sys_trace_u32x5(id, p1, p2, p3, p4, p5)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 * @param p5 5th integer parameter
 * @param p6 6th integer parameter
 */
#define sys_trace_u32x6(id, p1, p2, p3, p4, p5, p6)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 * @param p5 5th integer parameter
 * @param p6 6th integer parameter
 * @param p7 7th integer parameter
 */
#define sys_trace_u32x7(id, p1, p2, p3, p4, p5, p6, p7)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 * @param p5 5th integer parameter
 * @param p6 6th integer parameter
 * @param p7 7th integer parameter
 * @param p8 8th integer parameter
 */
#define sys_trace_u32x8(id, p1, p2, p3, p4, p5, p6, p7, p8)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 * @param p5 5th integer parameter
 * @param p6 6th integer parameter
 * @param p7 7th integer parameter
 * @param p8 8th integer parameter
 * @param p9 9th integer parameter
 */
#define sys_trace_u32x9(id, p1, p2, p3, p4, p5, p6, p7, p8, p9)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param p1 1st integer parameter
 * @param p2 2nd integer parameter
 * @param p3 3rd integer parameter
 * @param p4 4th integer parameter
 * @param p5 5th integer parameter
 * @param p6 6th integer parameter
 * @param p7 7th integer parameter
 * @param p8 8th integer parameter
 * @param p9 9th integer parameter
 * @param p10 10th integer parameter
 */
#define sys_trace_u32x10(id, p1, p2, p3, p4, p5, p6, p7, p8, p9, p10)

/**
 * @brief Can be called with any id signifying a new call
 * @param id ID of the operation that was started
 * @param string string parameter
 */
#define sys_trace_string(id, string)

#endif