/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt log APIs.
 */

#ifndef __BT_PROPERTY_H__
#define __BT_PROPERTY_H__

#include "bt_types.h"
#include "bt_status.h"

#ifndef CFG_BT_HASH
#define CFG_BT_HASH                 "BT_HASH"
#endif

#ifndef CFG_BT_CCC
#define CFG_BT_CCC                  "BT_CCC"
#endif

#ifndef CFG_BT_SC
#define CFG_BT_SC                   "BT_SC"
#endif

#ifndef CFG_BT_CF
#define CFG_BT_CF                   "BT_CF"
#endif

#ifndef CFG_BLE_NAME
#define CFG_BLE_NAME                "BT_LE_NAME"
#endif

#ifndef CFG_BT_ID
#define CFG_BT_ID                   "BT_ID"
#endif

#ifndef CFG_BLE_NAME
#define CFG_BLE_NAME                "BT_LE_NAME"
#endif

#ifndef CFG_BT_IRK
#define CFG_BT_IRK                  "BT_IRK"
#endif

#ifndef CFG_BT_NAME
#define CFG_BT_NAME                 "BT_NAME"
#endif

#ifndef CFG_BT_KEYS
#define CFG_BT_KEYS                 "BT_KEYS"
#endif

typedef void (*bt_property_flush_cb)(const char *key);

/**
 * @brief save value in property.
 * @param key the key of item.
 * @param value the value of item.
 * @param value_len length to set.
 * @return BT_STATUS_SUCESS on success, others on failure.
 */
bt_status_t bt_property_set(const char *key, char *value, int value_len);
/**
 * @brief get value in property.
 * @param key the key of item.
 * @param value the destination buffer.
 * @param value_len length to get.
 * @return <= 0  get failed
 * @return >0    string length of value
 */
int32_t bt_property_get(const char *key, char *value, int value_len);
/**
 * @brief delete a item in property.
 * @param key the key of item.
 * @return BT_STATUS_SUCESS on success, others on failure.
 */
bt_status_t bt_property_delete(const char *key);

/**
 * @brief Register property flush callback function.
 * @param key the key of item.
 * @return BT_STATUS_SUCESS on success, others on failure.
 */
bt_status_t bt_property_reg_flush_cb(bt_property_flush_cb cb);

/**
 * @brief set value of target key
 * @details set value by the target key, value format is string, this property store in factory area .
 *  will not earase when brun fimrware.
 * @param key string point of key
 * @param value point of return value
 * @param value_len  max length of value
 * @return BT_STATUS_SUCESS on success, others on failure.
 */
bt_status_t bt_property_set_factory(const char *key, char *value, int value_len);

/**
 * @brief requstion flush all property cache
 *
 * @details  This routine requstion flush property cache if property cahce enabled
 * if key is NULL means flush all property in cache, otherwise flush target
 * key property, not flush property immediately, system will Come to flush at the right time
 * @param key target proptery want to flush
 * @return BT_STATUS_SUCESS on success, others on failure.
 */
bt_status_t bt_property_flush_req(const char *key);

/**
 * @brief get value of target key
 *
 * @details get value by the target key, value format is int array.
 *
 * @param key string point of key
 * @param value int type value want to set
 * @param value_len length of int array
 * @param default_value default value if not found the key of target value
 * @return BT_STATUS_SUCESS on success, others on failure.
 */
bt_status_t bt_property_get_byte_array(const char *key, char *value, int value_len, const char *default_value);

#endif /*__BT_PROPERTY_H__ */

