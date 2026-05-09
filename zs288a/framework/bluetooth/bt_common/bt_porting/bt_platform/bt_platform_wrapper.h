/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt platform wrapper.
 */

#ifndef __BT_PLATFORM_WRAPPER_H__
#define __BT_PLATFORM_WRAPPER_H__

/*Property*/
extern int bt_platform_property_delete(const char *key);
extern int bt_platform_property_set(const char *key, char *value, int value_len);
extern int bt_platform_property_get(const char *key, char *value, int value_len);
extern int bt_platform_property_set_factory(const char *key, char *value, int value_len);
extern int bt_platform_property_flush_req(const char *key);
extern int bt_platform_property_flush_req_deal(void);
extern int bt_platform_property_get_byte_array(const char *key, char *value, int value_len, const char *default_value);

/*Memory*/
extern void *bt_platform_mem_malloc(int size);
extern void bt_platform_mem_free(void *ptr);

#endif /*__BT_PLATFORM_WRAPPER_H__*/

