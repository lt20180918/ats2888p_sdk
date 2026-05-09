/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service notify interface
 */
#include "btsrv_message.h"
#include "bt_debug.h"
#include "bt_memory.h"

//#define __BTSRV_MESSAGE_TEST__

extern bt_status_t btsrv_main_send_message(void *ptr);
extern bt_status_t btsrv_main_send_message_by_sender(uint16_t sender, uint16_t module_id, uint16_t msg_id);


typedef struct {
	btsrv_message_id_t id;
	btsrv_message_module_t module;
	uint8_t len;
} btsrv_message_header_t;

typedef struct {
	btsrv_message_header_t header;
	uint8_t data[1];
} btsrv_message_t;

static btsrv_message_handler_t btsrv_msg_handler[BTSRV_MSG_MODULE_NUM] = {NULL,};

bt_status_t btsrv_message_receive_dispatch(void *ptr)
{
	btsrv_message_t *message = NULL;
	bt_status_t ret = BT_STATUS_FAIL;

	if (ptr == NULL) {
		BT_LOG_ERR("[BTSRV][MSG] receive null ptr!!!");
		return BT_STATUS_INVALID_PARAM;
	}

	message = (btsrv_message_t *) ptr;

	if (message->header.module < BTSRV_MSG_MODULE_NUM) {

		BT_LOG_INF("[BTSRV][MSG] dispatch module:0x%x, id:0x%x", message->header.module, message->header.id);
		if (btsrv_msg_handler[message->header.module]) {
			if (message->header.len == 0) {
				ret = btsrv_msg_handler[message->header.module](message->header.id, NULL, 0);
			} else {
				ret = btsrv_msg_handler[message->header.module](message->header.id, message->data, message->header.len);
			}
		}
	}

	BT_LOG_DBG("[BTSRV][MSG]receive ret:0x%x, data:0x%x, len:%d", ret, message->data, message->header.len);
	return ret;
}

bt_status_t btsrv_message_handler_register(btsrv_message_module_t module, btsrv_message_handler_t cb)
{
	if ((module >= BTSRV_MSG_MODULE_NUM) || !cb) {
		BT_LOG_WRN("[BTSRV][MSG]Unknow cb:0x%x or mod: 0x%2x", cb, module);
		return BT_STATUS_INVALID_PARAM;
	}

	btsrv_msg_handler[module] = cb;
	BT_LOG_INF("[BTSRV][MSG]Register, mod:0x%02x, cb: 0x%x", module, cb);

	return BT_STATUS_SUCCESS;
}

uint8_t* btsrv_message_alloc(uint8_t data_len)
{
	uint32_t message_len = data_len + sizeof(btsrv_message_header_t);
	uint8_t* message = (uint8_t*) bt_mem_malloc(message_len);
	uint8_t* data = NULL;

	if (message) {
		data = message + sizeof(btsrv_message_header_t);
	}

	BT_LOG_DBG("[BTSRV][MSG]alloc, data:0x%x, msg:0x%x, msg_len:%d", data, message, message_len);

	return data;
}

void btsrv_message_free(uint8_t* data)
{
	uint8_t* message = data - sizeof(btsrv_message_header_t);
	BT_ASSERT(data);
	BT_LOG_DBG("[BTSRV][MSG]free, data:0x%x, msg:0x%x", data, message);
	bt_mem_free((void *) message);
}

#if 0
bt_status_t btsrv_message_send(btsrv_message_module_t module, btsrv_message_id_t id)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	btsrv_message_t *message = (btsrv_message_t *)bt_mem_malloc(sizeof(btsrv_message_header_t));

	BT_LOG_INF("[BTSRV][MSG]send, msg buf:0x%x, msg len:%d", message, sizeof(btsrv_message_header_t));

	message->header.module = module;
	message->header.id = id;
	message->header.len = 0;

	BT_LOG_INF("[BTSRV][MSG]send, module:0x%x, id:0x%x, data len:%d,", message->header.module, message->header.id, message->header.len);

	ret =  btsrv_message_os_send((void *)message);

	BT_LOG_INF("[BTSRV][MSG]send, ret:0x%x", ret);

	return ret;
}
#endif

bt_status_t btsrv_message_send(btsrv_message_module_t module, btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	btsrv_message_t *message = NULL;

	if (data == NULL) {
		BT_ASSERT(len == 0);
		message = (btsrv_message_t *)bt_mem_malloc(sizeof(btsrv_message_header_t));
		if (message == NULL) {
			BT_LOG_WRN("[BTSRV][MSG]send oom!");
			return BT_STATUS_OOM;
		}
		message->header.len = 0;
	} else {
		BT_ASSERT(len != 0);
		message = (btsrv_message_t *)(data - sizeof(btsrv_message_header_t));
		message->header.len = len;
	}

	message->header.module = module;
	message->header.id = id;

	ret = btsrv_main_send_message((void *)message);

	if (ret == BT_STATUS_SUCCESS) {
		BT_LOG_DBG("[BTSRV][MSG]send ok, mod:0x%x, id:0x%x, data:0x%x", module, message->header.id, data);
	} else {
		BT_LOG_ERR("[BTSRV][MSG]send err, ret:0x%x, msg:0x%x, id:0x%x", ret, message, message->header.id);
	}

	return ret;
}

/**********************BTsrv message Test Code**************************/
#ifdef __BTSRV_MESSAGE_TEST__
#include "bt_bytes.h"
static bt_status_t btsrv_message_test_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	BT_LOG_INF("[BTSRV][MSG][TEST]receive: msg id:0x%x, data:0x%x, len:%d", id, data, len);

	switch (id) {
		case BTSRV_MSG_ID_TEST_SEND_NO_DATA:
		{

		}
		break;

		case BTSRV_MSG_ID_TEST_SEND_DATA:
		{
			uint16_t test_data1 = bt_bytes_get_be16((const uint8_t*)data);
			uint8_t test_data2 = data[2];
			BT_LOG_INF("[BTSRV][MSG][TEST]test data1:0x%x, test data2:0x%x", test_data1, test_data2);
		}
		break;

		default:
		{
			BT_LOG_INF("[BTSRV][MSG][TEST]receive unsupport message id.");
		}
		break;
	}
	return BT_STATUS_SUCCESS;
}

bt_status_t btsrv_message_test_init(void)
{
	bt_status_t ret = BT_STATUS_SUCCESS;
	ret = btsrv_message_handler_register(BTSRV_MSG_MODULE_TEST, btsrv_message_test_handler);
	BT_LOG_INF("[BTSRV][MSG][TEST]init: mod:0x%x, cb:0x%x, ret:0x%x", BTSRV_MSG_MODULE_TEST, btsrv_message_test_handler, ret);
	return ret;
}

bt_status_t btsrv_message_test_send_unsupport_id(void)
{
	bt_status_t ret = BT_STATUS_FAIL;
	ret = btsrv_message_send(BTSRV_MSG_MODULE_TEST, BTSRV_MSG_ID_INVALID, NULL, 0);
	BT_LOG_INF("[BTSRV][MSG][TEST]send unknown msg: mod:0x%x, id:0x%x, ret:0x%x", BTSRV_MSG_MODULE_TEST, BTSRV_MSG_ID_TEST_SEND_NO_DATA, ret);
	return ret;
}

bt_status_t btsrv_message_test_send_no_data(void)
{
	bt_status_t ret = BT_STATUS_FAIL;
	ret = btsrv_message_send(BTSRV_MSG_MODULE_TEST, BTSRV_MSG_ID_TEST_SEND_NO_DATA, NULL, 0);
	BT_LOG_INF("[BTSRV][MSG][TEST]send no data: mod:0x%x, id:0x%x, ret:0x%x", BTSRV_MSG_MODULE_TEST, BTSRV_MSG_ID_TEST_SEND_NO_DATA, ret);
	return ret;
}

bt_status_t btsrv_message_test_send_data(void)
{
	bt_status_t ret = BT_STATUS_FAIL;
	uint8_t* data_buf = NULL;
	uint8_t data_len = 0;
	uint16_t test_data1 = 0x1234;
	uint8_t test_data2= 0x56;
	// 1. allocate data buff;
	data_len = sizeof(uint16_t) + sizeof(uint8_t); //3 bytes.
	data_buf = btsrv_message_alloc(data_len);

	if (data_buf) {
		//2. fill data buff
		bt_bytes_put_be16(test_data1, data_buf);
		data_buf[2] = test_data2; //mode 2 bytes.
		BT_LOG_INF("[BTSRV][MSG][TEST]send data: data_buf:0x%x, len:%d", data_buf, data_len);
		ret = btsrv_message_send(BTSRV_MSG_MODULE_TEST, BTSRV_MSG_ID_TEST_SEND_DATA, data_buf, data_len);
		BT_LOG_INF("[BTSRV][MSG][TEST]send, ret:0x%x", ret);

		//3. If send fail, need user to free buffer accorrding itself usage.
		if (ret != BT_STATUS_SUCCESS) {
			btsrv_message_free(data_buf);
			BT_LOG_WRN("[BTSRV][MSG][TEST]send data fail:0x%x", ret);
		}
	} else {
		ret = BT_STATUS_OOM;
	}
	BT_LOG_INF("[[BTSRV][MSG][TEST]send data final ret:0x%x", ret);
	return ret;
}
#endif /*__BTSRV_MESSAGE_TEST__*/

