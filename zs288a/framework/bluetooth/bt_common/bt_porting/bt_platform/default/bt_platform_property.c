/** @brief Bluetooth common property function.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include "bt_platform_wrapper.h"

int bt_platform_property_delete(const char *key)
{
	return -EIO;
}

int bt_platform_property_set(const char *key, char *value, int value_len)
{
	return -EIO;
}

int bt_platform_property_get(const char *key, char *value, int value_len)
{
	return -EIO;
}

int bt_platform_property_set_factory(const char *key, char *value, int value_len)
{
	return -EIO;
}

int bt_platform_property_flush_req(const char *key)
{
	return -EIO;
}

int bt_platform_property_flush_req_deal(void)
{
	return EIO;
}

int bt_platform_property_get_byte_array(const char *key, char *value, int value_len, const char *default_value)
{
	return -EIO;
}

