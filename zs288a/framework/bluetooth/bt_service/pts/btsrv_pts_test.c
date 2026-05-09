/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service core interface
 */
#include "btsrv_inner.h"
#include "bt_property.h"
#include "btif_base.h"
#include "btsrv_message.h"
#include "bt_bytes.h"

#define BTSRV_PTS_TEST_ENABLE   1
#define BTSRV_PTS_TEST_DISABLE  0
#define BTSRV_PTS_TEST_INVALID  0xFF
static uint8_t s_btsrv_pts_test_enable = BTSRV_PTS_TEST_INVALID;

#define CFG_BT_PTS_MODE  "BT_PTS_MODE"

#define __bt_weak __attribute__((__weak__))

int __bt_weak btsrv_pts_get_stack_config_cb(btsrv_base_callback*cb, btsrv_base_init_param_t *param)
{
	*cb = NULL;
	bt_mem_set(param, 0, sizeof(btsrv_base_init_param_t));
	return -EINVAL;
}

bool btsrv_pts_is_enable(void)
{
	if (s_btsrv_pts_test_enable == BTSRV_PTS_TEST_INVALID) {
		int len = bt_property_get(CFG_BT_PTS_MODE, &s_btsrv_pts_test_enable, sizeof(s_btsrv_pts_test_enable));
		if (len == -EIO) {
			BT_LOG_ERR("[BTSRV][PTS][TEST] get fail:%d",len);
			s_btsrv_pts_test_enable = BTSRV_PTS_TEST_DISABLE;
		}
	}
	BT_LOG_INF("[BTSRV][PTS][TEST]mode:%d",s_btsrv_pts_test_enable);
	return s_btsrv_pts_test_enable == BTSRV_PTS_TEST_ENABLE ? true : false;
}

int btsrv_pts_enable(bool enable)
{
	if (enable) {
		s_btsrv_pts_test_enable = 1;
	} else {
		s_btsrv_pts_test_enable = 0;
	}
	BT_LOG_INF("[BTSRV][PTS][TEST] Enable: %d", s_btsrv_pts_test_enable);
	int ret = bt_property_set_factory(CFG_BT_PTS_MODE, &s_btsrv_pts_test_enable, sizeof(s_btsrv_pts_test_enable));
	if (ret < 0) {
		BT_LOG_ERR("[BTSRV][PTS][TEST] enable error : %d", ret);
		return -1;
	}
	return bt_property_flush_req(CFG_BT_PTS_MODE);
}

int btsrv_pts_init()
{
	btsrv_base_callback cb;
	uint8_t* message = NULL;
	uint8_t message_len = 0;
	btsrv_base_init_param_t stack_param;

	if (btsrv_pts_get_stack_config_cb(&cb, &stack_param)){
		BT_LOG_ERR("[BTSRV][PTS][TEST]Invalid param.");
		return -1;
	}

	message_len = sizeof(btsrv_base_callback) + sizeof(btsrv_base_init_param_t);
	message = btsrv_message_alloc(message_len);
	bt_bytes_put_be32((uint32_t)cb, message);
	bt_mem_cpy((void*)(message + sizeof(btsrv_base_callback)), (void*)&stack_param, sizeof(btsrv_base_init_param_t));

	int ret = btsrv_message_send(BTSRV_MSG_MODULE_BASE, BTSRV_MSG_ID_BASE_START, message, message_len);
	BT_LOG_INF("[BTSRV][PTS][TEST]Init: 0x%x. cb: 0x%x", ret, cb);
	return ret;
}

