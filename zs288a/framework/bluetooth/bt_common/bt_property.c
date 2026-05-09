/** @brief Bluetooth common property function.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "bt_property.h"
#include "bt_debug.h"

#include "bt_platform_wrapper.h"

static bt_property_flush_cb bt_property_flush_cb_func;

bt_status_t bt_property_delete(const char *key)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (bt_platform_property_delete(key) != 0) {
		ret = BT_STATUS_FAIL;
	}

	return ret;
}

bt_status_t bt_property_set(const char *key, char *value, int value_len)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (!value || !value_len) {
		BT_LOG_INF("[BT][PROPERTY] set delete, value:0x%x, len:%d", value, value_len);
		return bt_property_delete(key);
	}

	if (bt_platform_property_set(key, value, value_len) != 0) {
		BT_LOG_WRN("[BT][PROPERTY] set fail, value:0x%x, len:%d", value, value_len);
		return BT_STATUS_FAIL;
	}

	if (bt_property_flush_cb_func) {
		bt_property_flush_cb_func(key);
	}

	return ret;
}

int32_t bt_property_get(const char *key, char *value, int value_len)
{
	return bt_platform_property_get(key, value, value_len);
}

bt_status_t bt_property_set_factory(const char *key, char *value, int value_len)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	if (bt_platform_property_set_factory(key, value, value_len) != 0) {
		ret = BT_STATUS_FAIL;
	}

	return ret;
}

bt_status_t bt_property_flush_req(const char *key)
{
	if (bt_platform_property_flush_req(key) != 0 ) {
		return BT_STATUS_FAIL;
	}

	bt_platform_property_flush_req_deal();
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_property_reg_flush_cb(bt_property_flush_cb cb)
{
	bt_property_flush_cb_func = cb;
	return BT_STATUS_SUCCESS;
}

bt_status_t bt_property_get_byte_array(const char *key, char *value, int value_len, const char *default_value)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	if (bt_platform_property_get_byte_array(key, value, value_len, default_value) != 0 ) {
		ret = BT_STATUS_FAIL;
	}
	return ret;
}

