/*
 * Copyright (c) 2019 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * @file 
 * @brief 
 *
 * Change log:
 *
 */

#ifndef __GFP_BLE_STREAM_CTRL_
#define __GFP_BLE_STREAM_CTRL_

#include <thread_timer.h>
#include <gfp/sys_comm.h>

#ifndef BOOL
#define BOOL int
#endif

#ifndef SYS_LOG_DOMAIN
#define SYS_LOG_DOMAIN "gfp_ble"
#endif

#ifndef SYS_LOG_LEVEL
#define SYS_LOG_LEVEL 3	/* SYS_LOG_LEVEL_INFO */
#endif
#define GFP_RXTX_INTERVAL		(5)

struct gfp_info_t {
	loop_buffer_t  tx_loop_buf;

	struct thread_timer auth_timer;
};

void gfp_ble_stream_init(void);
void gfp_ble_active_disconnect(os_work *work);
void gfp_auth_timeout_start(u32_t duration);
void gfp_auth_timeout_stop(void);
int gfp_send_pkg_to_stream(u8_t *data_ptr, u16_t length, int num);
int gfp_uuid_tx_chrc_attr_get(u8_t num);
int gfp_uuid_tx_attr_get(u8_t num);
void gfp_auth_timeout_start(u32_t duration);
void gfp_auth_timeout_stop(void);
void gfp_spp_stream_init(void);
u8_t gfp_uuid_num_get(void *attr);
int gfp_uuid_tx_chrc_attr_get(u8_t num);
int gfp_uuid_tx_attr_get(u8_t num);
int gfp_spp_send_data(u8_t	*data_ptr, u16_t length);

#endif /*__GFP_BLE_STREAM_CTRL_*/






