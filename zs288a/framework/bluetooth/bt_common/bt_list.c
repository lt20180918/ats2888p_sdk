/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file bt list function
 */
#include "bt_debug.h"
#include "bt_list.h"

void bt_list_init(bt_list_t *list)
{
	BT_ASSERT(list);
	list->head =list->tail = NULL;
}

uint32_t bt_list_get_size(bt_list_t *list)
{
	uint32_t size = 0;
	bt_node_t *temp = NULL;
	BT_ASSERT(list);

	temp = list->head;

	while (temp) {
		size ++;
		temp = temp->next;
	}

	return size;
}

bool bt_list_is_empty(bt_list_t *list)
{
	BT_ASSERT(list);

	return (list->head == NULL);
}

bool bt_list_node_is_exist(bt_list_t *list, bt_node_t *dest)
{
	bt_node_t *temp = NULL;
	BT_ASSERT(list);

	//BT_LOG_DBG("[BT][LIST]check exist,list:0x%x, dest:0x%x", list, dest);

	if (bt_list_is_empty(list)) {
		//BT_LOG_DBG("[BT][LIST] empty List!");
		return false;
	}

	for (temp = list->head; temp != NULL; temp = temp->next) {
		//BT_LOG_DBG("[BT][LIST] temp:0x%x, dest:0x%x", temp, dest);
		if (temp == dest) {
			return true;
		}
	}

	//BT_LOG_DBG("[BT][LIST] not found node!");
	return false;
}

void bt_list_insert_node(bt_list_t *list, bt_node_t *dest, bt_list_insert_type_t type)
{

	BT_ASSERT(list && dest);

	//BT_LOG_DBG("[BT][LIST]insert,list:0x%x, dest:0x%x, type:%d", list, dest, type);

	if (BT_LIST_INSERT_BACK == type) {
		if (list->head == NULL) {
			 list->head = dest;
		} else {
			list->tail->next = dest;
		}

		list->tail = dest;
		dest->next = NULL;

	} else if (BT_LIST_INSERT_FRONT == type) {
		if (list->head == NULL) {
			list->tail = dest;
		}

		dest->next = list->head;
		list->head = dest;
	} else {
		BT_ASSERT(0);
	}
}

bt_node_t *bt_list_popup_first_node(bt_list_t *list)
{

	bt_node_t *node = NULL;
	BT_ASSERT(list);

	if (bt_list_is_empty(list)) {
		return node;
	}

	node = list->head;

	list->head = node->next;
	if (list->tail == node) {
		list->tail = list->head;
	}

	return node;
}

void bt_list_delete_node(bt_list_t *list, bt_node_t *dest)
{
	bt_node_t *temp = NULL;

	BT_ASSERT(list && dest);
	//BT_LOG_DBG("[BT][LIST]del,list:0x%x, dest:0x%x");

	if (bt_list_is_empty(list)) {
		BT_LOG_WRN("[BT][LIST]Delete null!");
		return;
	}

	temp = list->head;

	if (temp == dest) {
		list->head = temp->next;
	} else {
		while (temp->next != dest) {
		temp = temp->next;
			BT_ASSERT(temp);
		}

		if (list->tail == dest) {
			list->tail = temp;
		}

		temp->next = dest->next;
	}
}

/**
 * @brief Append a list to the given list
 *
 * Append a singly-linked, NULL-terminated list consisting of nodes containing
 * the pointer to the next node as the first element of a node, to @a list.
 *
 * @param list A pointer on the list to affect
 * @param head A pointer to the first element of the list to append
 * @param tail A pointer to the last element of the list to append
 */
void bt_list_append_list(bt_list_t *list, bt_node_t *head, bt_node_t *tail)
{
	BT_ASSERT(list && head && tail);

	if (!list->tail) {
		list->head = head;
		list->tail = tail;
	} else {
		list->tail->next = head;
		list->tail = tail;
	}
}

