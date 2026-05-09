/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt srv hfp ag api interface
 */
#include "bt_addr.h"
#include "btsrv_hfp_internal.h"
#include "btif_hfg.h"
#include "btsrv_message.h"
#include "bt_memory.h"
#include "bt_os.h"
#include "bt_debug.h"

int btif_hfp_ag_start(btsrv_hfp_ag_callback cb)
{
	int flags, ret = 0;

	flags =bt_os_thread_set_negative_prio();
	ret = btsrv_hfp_ag_init(cb);
	bt_os_thread_revert_prio(flags);
	return ret;
}

int btif_hfp_ag_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_STOP, NULL, 0);
}

int btif_hfp_ag_update_indicator(enum btsrv_hfp_hf_ag_indicators index, uint8_t value)
{
	uint8_t* param = btsrv_message_alloc(2);
	if (!param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}

	param[0] = index;
	param[1] = value;
	return btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_UPDATE_INDICATOR, param, 2);
}

int btif_hfp_ag_send_event(uint16_t acl_hdl, uint8_t *event, uint16_t len)
{
	uint8_t* param = btsrv_message_alloc(len + 3);
	if (!param) {
		BT_LOG_ERR("OOM");
		return BT_STATUS_OOM;
	}
	uint16_t* hdl = (uint16_t*)param;
	hdl[0] = acl_hdl;
	bt_mem_set(param + 2, 0, len + 1);

	strcpy(param, event);
	return btsrv_message_send(BTSRV_MSG_MODULE_HFG, BTSRV_MSG_ID_HFG_SEND_EVENT, param, len);
}

