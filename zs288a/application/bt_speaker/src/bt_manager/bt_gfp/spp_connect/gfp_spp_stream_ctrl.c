/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include <bt_manager_inner.h>
#include <gfp/fastpair_act.h>
#include <gfp/helper.h>

#include "gfp_spp_stream_ctrl.h"


io_stream_t spp_stream;
static uint8_t spp_stream_opened = 0;

static bt_manager_osal_work_delayable_t spp_connect_delaywork;
static bt_manager_osal_work_delayable_t spp_disconnect_delaywork;
static bt_manager_osal_work_delayable_t spp_run_delaywork;

/* SPP  */
static const uint8_t gfp_spp_uuid[16] = {0x7c,0x92,0x67,0x4d,0x2c,0xf1,0x86,0x88,
							0xdb,0x4f,0x15,0x25,0x2c,0xfe,0x21,0xdf};
extern bt_manager_osal_work_q_t gfp_spp_ble_q;
//static OS_MUTEX_DEFINE(gfp_spp_mutex);

static void test_connect_delaywork(os_work *work)
{
	int ret;

	if (spp_stream) {
		ret = stream_open(spp_stream, MODE_IN_OUT);
		if (ret) {
			SYS_LOG_ERR("stream_open Failed\n");
		} else {
			spp_stream_opened = 1;
			fastpair_initial_provider_info();
			bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &spp_run_delaywork, 0);
		}
	}
}

static void test_disconnect_delaywork(os_work *work)
{
	int ret;

	if (spp_stream) {
		ret = stream_close(spp_stream);
		if (ret) {
			SYS_LOG_ERR("stream_close Failed\n");
		} else {
			spp_stream_opened = 0;
		}
	}
}

static void test_run_delaywork(os_work *work)
{
	int ret;
	uint8_t read_buf[64];

	if (spp_stream && spp_stream_opened) {
		ret = stream_read(spp_stream, read_buf, 64);
		if (ret > 0) {
			SYS_LOG_INF("spp_stream rx: %d\n", ret);
			rfcomm_message_stream_deal(read_buf,ret);
			//ret = stream_write(spp_stream, read_buf, ret);
			//if (ret > 0) {
			//	SYS_LOG_INF("spp_stream tx: %d\n", ret);
			//}
		}

		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &spp_run_delaywork, 100);
	}
}

static void test_spp_connect(bool connected, uint8_t connect_type)
{
	SYS_LOG_INF("%s\n", (connected) ? "connected" : "disconnected");
	if (connected) {
		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &spp_connect_delaywork, 0);
	} else {
		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &spp_disconnect_delaywork, 0);
	}
}

int gfp_spp_send_data(u8_t	*data_ptr, u16_t length)
{
	int ret = 0;

	if ((!length) || (length > 256) || (!data_ptr)) {
		SYS_LOG_ERR("");
		return 0;
	}

	//SYS_LOG_INF("cmd(%d), %d", cmd, length);
	//print_hex_comm("d2:",data_ptr,16);

	if ((!spp_stream) && (!spp_stream_opened)) {
		goto exit_send_pkt;
	}
	
	ret = stream_write(spp_stream, data_ptr, length);
	if (ret > 0) {
		SYS_LOG_INF("spp_stream tx: %d\n", ret);
	}

exit_send_pkt:
	SYS_LOG_INF("exit");

	return ret;
}


void gfp_spp_stream_init(void)
{
	struct sppble_stream_init_param init_param;

	bt_osal_delayed_work_init(&spp_connect_delaywork, test_connect_delaywork);
	bt_osal_delayed_work_init(&spp_disconnect_delaywork, test_disconnect_delaywork);
	bt_osal_delayed_work_init(&spp_run_delaywork, test_run_delaywork);

	memset(&init_param, 0, sizeof(struct sppble_stream_init_param));
	init_param.spp_uuid = (uint8_t *)gfp_spp_uuid;
	init_param.connect_cb = test_spp_connect;
	init_param.read_timeout = OS_NO_WAIT;	/* K_FOREVER, K_NO_WAIT,  K_MSEC(ms) */
	init_param.write_timeout = OS_FOREVER;

	/* Just call stream_create once, for register spp/ble service
	 * not need call stream_destroy
	 */
	spp_stream = bt_manager_sppble_stream_create(&init_param);
	if (!spp_stream) {
		SYS_LOG_ERR("stream_create failed\n");
	}

	return;
}

