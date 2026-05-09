/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file Header file for the bt log APIs.
 */

#ifndef __BT_LIST_H__
#define __BT_LIST_H__

#include "bt_types.h"

#define BT_LIST_INSERT_FRONT 0x00
#define BT_LIST_INSERT_BACK  0x01
typedef uint8_t bt_list_insert_type_t;

typedef struct bt_node {
	struct bt_node *next; /* ptr to next node */
} bt_node_t;

typedef struct bt_list {
	bt_node_t *head; /* ptr to head of list*/
	bt_node_t *tail; /* ptr to tail of list*/
} bt_list_t;

void bt_list_init(bt_list_t *list);
uint32_t bt_list_get_size(bt_list_t *list);
bool bt_list_node_is_exist(bt_list_t *list, bt_node_t *dest);
bool bt_list_is_empty(bt_list_t *list);
void bt_list_insert_node(bt_list_t *list, bt_node_t *dest, bt_list_insert_type_t type);
void bt_list_delete_node(bt_list_t *list, bt_node_t *dest);
bt_node_t *bt_list_popup_first_node(bt_list_t *list);
void bt_list_append_list(bt_list_t *list, bt_node_t *head, bt_node_t *tail);

#endif /*__BT_LIST_H__*/

