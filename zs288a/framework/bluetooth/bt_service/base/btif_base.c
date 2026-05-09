/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt srv base function.
 */

/*BT Common header files*/
#include "bt_os.h"
#include "bt_memory.h"
#include "bt_debug.h"
#include "bt_bytes.h"

/*BT Service header files*/
#include "btsrv_message.h"
#include "btsrv_inner.h"
#include "btsrv_pts_test.h"
#include "btif_base.h"
#include "btsrv_base_internal.h"

bt_status_t btif_start(btsrv_base_init_param_t *param, btsrv_base_callback cb)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	uint8_t* message = NULL;
	uint8_t message_len = 0;

	btsrv_base_start();

#ifdef CONFIG_BT_SERVICE_PTS
	if (btsrv_pts_is_enable()) {
		btsrv_pts_init();
		BT_LOG_INF("[BTSRV][BASE] PTS mode init.");
		return BT_STATUS_DISALLOW;
	}
#endif /*CONFIG_BT_SERVICE_PTS*/
	message_len = sizeof(btsrv_base_callback) + sizeof(btsrv_base_init_param_t);
	message = btsrv_message_alloc(message_len);
	if (!message) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}	
	
	bt_bytes_put_be32((uint32_t)cb, message);
	bt_mem_cpy((void*)(message + sizeof(uint32_t)), (void*)param, sizeof(btsrv_base_init_param_t));

	ret = btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_START, message, message_len);
	BT_LOG_INF("[BTSRV][BASE] Start, cb:0x%x, param:0x%x, ret:0x%x.", cb, param, ret);
	return ret;
}

bt_status_t btif_stop(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	ret = btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_STOP, NULL, 0);
	BT_LOG_INF("[BTSRV][BASE] stop ret: 0x%x.", ret);
	return ret;
}

bt_status_t btif_read_fw_build_version(uint8_t* str_version, uint32_t len)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	if (hostif_bt_vs_read_bt_build_version(str_version,len) != 0) {
		ret = BT_STATUS_FAIL;
	}
	bt_os_thread_revert_prio(flags);

	return ret;
}

bt_status_t btif_set_apll_temp_comp(bool enable)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	if (hostif_bt_vs_set_apll_temp_comp(enable) != 0) {
		ret = BT_STATUS_FAIL;
	}
	bt_os_thread_revert_prio(flags);

	return ret;
}

bt_status_t btif_do_apll_temp_comp(void)
{
	int flags;
	bt_status_t ret = BT_STATUS_SUCCESS;

	flags = bt_os_thread_set_negative_prio();
	if (hostif_bt_vs_do_apll_temp_comp() != 0) {
		ret = BT_STATUS_FAIL;
	}
	bt_os_thread_revert_prio(flags);

	return ret;
}

bt_status_t btif_dump_service_info(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	ret = btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_DUMP_CNTX, NULL, 0);
	return ret;
}

bt_status_t btif_set_mailbox_ctx_to_controler(int32_t *param, int32_t array_size)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	if (hostif_bt_vs_set_set_le_audio_user_param(param, array_size) != 0) {
		ret = BT_STATUS_FAIL;
	}
	return ret;
}

int btif_set_big_tws_timer(uint8_t handle, uint8_t enable, uint8_t timer_id, int32_t anchor_offset_us)
{
	return hostif_bt_vs_set_big_tws_timer(handle, enable, timer_id, anchor_offset_us);
}


int btif_set_br_bis_coexist(uint8_t enable)
{
	return hostif_bt_vs_set_br_bis_coexist(enable);
}

int btif_set_big_user_irc(uint8_t handle, uint8_t user_irc)
{
	return hostif_bt_vs_set_big_user_irc(handle, user_irc);
}


