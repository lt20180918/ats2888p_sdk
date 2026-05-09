/** @file bt osal.c
 * @brief Bluetooth base function.
 *
 * Copyright (c) 2023 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bt_manager_property.h"
#include <property_manager.h>
#include <errno.h>

int bt_manager_property_set(const char *key, char *value, int value_len)
{
	int ret = -EIO;

#ifdef CONFIG_PROPERTY
	ret = property_set(key, value, value_len);
#endif
	return ret;
}


int bt_manager_property_get(const char *key, char *value, int value_len)
{
	int ret = -EIO;

#ifdef CONFIG_PROPERTY
	ret = property_get(key, value, value_len);
#endif
	return ret;
}


int bt_manager_property_get_int(const char *key, int default_value)
{
	int ret = -EIO;

#ifdef CONFIG_PROPERTY
	ret = property_get_int(key, default_value);
#endif
	return ret;
}


int bt_manager_property_set_int(const char *key, int value)
{
	int ret = -EIO;

#ifdef CONFIG_PROPERTY
	ret = property_set_int(key, value);
#endif
	return ret;
}


int bt_manager_property_set_factory(const char *key, char *value, int value_len)
{
	int ret = -EIO;

#ifdef CONFIG_PROPERTY
	ret = property_set_factory(key, value, value_len);
#endif
	return ret;
}


int bt_manager_property_flush_req(const char *key)
{
	int ret = -EIO;

#ifdef CONFIG_PROPERTY
	ret = property_flush_req(key);
#endif

	property_flush_req_deal();

	return ret;
}

