/** @brief Bluetooth common property function.
 *
 * Copyright (c) 2024 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <stdlib.h>

#include <property_manager.h>
#include "bt_platform_wrapper.h"

int bt_platform_property_delete(const char *key)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY
	ret = property_set(key, NULL, 0);
#endif
	return ret;
}

int bt_platform_property_set(const char *key, char *value, int value_len)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY	
	ret = property_set(key, value, value_len);
#endif
	return ret;
}

int bt_platform_property_get(const char *key, char *value, int value_len)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY
	ret = property_get(key, value, value_len);
#endif
	return ret;
}

int bt_platform_property_set_factory(const char *key, char *value, int value_len)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY
	ret = property_set_factory(key, value, value_len);
#endif
	return ret;
}

int bt_platform_property_flush_req(const char *key)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY
	ret = property_flush_req(key);
#endif
	return ret;
}

int bt_platform_property_flush_req_deal(void)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY
	ret = property_flush_req_deal();
#endif
	return ret;
}

int bt_platform_property_get_byte_array(const char *key, char *value, int value_len, const char *default_value)
{
	int ret = -EIO;
#ifdef CONFIG_PROPERTY
	ret = property_get_byte_array(key, value, value_len, default_value);
#endif
	return ret;
}

