/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt interface base define.s
 */

#ifndef __BTIF_BASE_H__
#define __BTIF_BASE_H__

#include "bt_status.h"

typedef struct btsrv_base_init_param {
	uint8_t max_pair_list_num:4;
	uint8_t bt_version;
	uint16_t bt_sub_version;
	uint32_t classOfDevice;
	uint16_t bt_device_id[4];
} btsrv_base_init_param_t;

#define BTSRV_BASE_EVENT_READY                      0x00 /*<notifying that Bluetooth service has been started err, zero on success or (negative) error code otherwise*/
#define BTSRV_BASE_EVENT_REQ_HIGH_PERFORMANCE       0x01
#define BTSRV_BASE_EVENT_RELEASE_HIGH_PERFORMANCE   0x02
typedef uint8_t btsrv_base_event_t;

/**
 * @brief btsrv base callback
 *
 * This routine is btsrv base callback.
 *
 * @param event btsrv event
 * @param param param of btsrv event
 *
 * @return N/A
 */
typedef bt_status_t (*btsrv_base_callback)(btsrv_base_event_t event, void *param);

/**
 * @brief start bt service
 *
 * This routine start bt service.
 *
 * @param param stack init parameter
 *
 * @return 0 excute successed , others failed
 */
bt_status_t btif_start(btsrv_base_init_param_t *param, btsrv_base_callback cb);

/**
 * @brief stop bt service
 *
 * This routine stop bt service.
 *
 * @return 0 excute successed , others failed
 */
bt_status_t btif_stop(void);

/**
 * @brief dump bt srv info
 *
 * This routine dump bt srv info.
 *
 * @return 0 excute successed , others failed
 */
bt_status_t btif_dump_service_info(void);

/**
 * @brief Bt set apll temperture compensation
 *
 * @param enable Enable or disable apll temperture compensation.
 *
 * @return 0: successful, other failed.
 */
bt_status_t btif_set_apll_temp_comp(bool enable);

/**
 * @brief Bt do apll temperture compensation
 *
 * @return 0: idle can sleep,  other: busy can't sleep.
 */
bt_status_t btif_do_apll_temp_comp(void);

/**
 * @brief stop bt service
 *
 * This routine stop bt service.
 *
 * @return 0 excute successed , others failed
 */
bt_status_t btif_read_fw_build_version(uint8_t* str_version, uint32_t len);

/**
 * @brief Set to mailbox to controller
 *
 * This routine Set to share buffer to controller
 *
 * @return 0 excute successed , others failed
 */
bt_status_t btif_set_mailbox_ctx_to_controler(int32_t *param, int32_t array_size);

int btif_set_big_tws_timer(uint8_t handle, uint8_t enable, uint8_t timer_id, int32_t anchor_offset_us);
int btif_set_br_bis_coexist(uint8_t enable);

int btif_set_big_user_irc(uint8_t handle, uint8_t user_irc);

#endif /*__BTIF_BASE_H__*/

