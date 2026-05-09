/*
 * Copyright (c) 2019 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * @file
 * @brief
 *
 * Change log:
 *
 */

#include <os_common_api.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#ifdef CONFIG_BLUETOOTH
#include <acts_bluetooth/host_interface.h>
#include <bt_manager.h>
#include <bt_manager_inner.h>
#endif
#include <gfp/fastpair_act.h>
#include <gfp/helper.h>
#include <btservice_gfp_api.h>

#include "gfp_ble_stream.h"
#include "gfp_ble_stream_ctrl.h"
#include "bt_manager_mem.h"

#define BLE_TEST_STACKSIZE	(1700)
#define BLE_TEST_ATTSIZE		(256)

#define GFP_RXTX_INTERVAL		(5)
#define GFP_RX_BUF_SIZE			(256)
#define GFP_TX_SEND_SIZE		(256)
#define GFP_TX_BUF_SIZE			(1024)
#define GFP_TX_CMD_BUF_SIZE		(256)
#define GFP_MIX_PACK_LEN		(5)

#define BLE_GFP_RX_BUF_SIZE	 256

static OS_MUTEX_DEFINE(gfp_tx_mutex);
io_stream_t gfp_ble_stream;
static u8_t ble_stream_opened = 0;
static struct gfp_info_t *gfp_info = NULL;

bt_manager_osal_work_q_t gfp_spp_ble_q;
static bt_manager_osal_work_delayable_t connect_delaywork;
static bt_manager_osal_work_delayable_t disconnect_delaywork;
static bt_manager_osal_work_delayable_t run_delaywork_tx;
static bt_manager_osal_work_delayable_t run_delaywork_rx;
//static u8_t read_buf[128];
static bt_manager_osal_work_delayable_t auth_work;

//static bt_osal_work_delayable_t pair_delaywork;



static K_KERNEL_STACK_DEFINE(ble_gfp_stack, BLE_TEST_STACKSIZE);


typedef struct{
    u8_t recv_cmd_type;
    characteristic_write_callback_t cmd_cbk;
} gfp_recv_cmd_list_s;

/* BLE */
#define GFP_BLE_PAIR_SERVICE BT_UUID_DECLARE_16(0xFE2C)
#define GFP_BLE_FIRMWARE_REVISION_CHARACTERISTIC BT_UUID_DECLARE_16(0x2A26)

#define GFP_BLE_MODEL_ID BT_UUID_DECLARE_128(0xea, 0x0b, 0x10, 0x32, \
	0xde, 0x01, 0xb0, 0x8e, 0x14, 0x48, 0x66, 0x83, 0x33, 0x12, 0x2c, 0xfe)

#define GFP_BLE_KEY_PAIRING BT_UUID_DECLARE_128(0xea, 0x0b, 0x10, 0x32, \
	0xde, 0x01, 0xb0, 0x8e, 0x14, 0x48, 0x66, 0x83, 0x34, 0x12, 0x2c, 0xfe)

#define GFP_BLE_PASS_KEY BT_UUID_DECLARE_128(0xea, 0x0b, 0x10, 0x32, \
	0xde, 0x01, 0xb0, 0x8e, 0x14, 0x48, 0x66, 0x83, 0x35, 0x12, 0x2c, 0xfe)

#define GFP_BLE_ACCOUNT_KEY BT_UUID_DECLARE_128(0xea, 0x0b, 0x10, 0x32, \
	0xde, 0x01, 0xb0, 0x8e, 0x14, 0x48, 0x66, 0x83, 0x36, 0x12, 0x2c, 0xfe)

#define GFP_BLE_ADDITIONAL_DATA BT_UUID_DECLARE_128(0xea, 0x0b, 0x10, 0x32, \
	0xde, 0x01, 0xb0, 0x8e, 0x14, 0x48, 0x66, 0x83, 0x37, 0x12, 0x2c, 0xfe)


static struct bt_gatt_attr	gfp_gatt_attr[] = {
	BT_GATT_PRIMARY_SERVICE(GFP_BLE_PAIR_SERVICE),
	BT_GATT_CHARACTERISTIC(GFP_BLE_KEY_PAIRING, BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE, NULL, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
	
	BT_GATT_CHARACTERISTIC(GFP_BLE_PASS_KEY, BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE, NULL, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),

	BT_GATT_CHARACTERISTIC(GFP_BLE_ACCOUNT_KEY, BT_GATT_CHRC_WRITE, BT_GATT_PERM_WRITE, NULL, NULL, NULL),

	BT_GATT_CHARACTERISTIC(GFP_BLE_ADDITIONAL_DATA, BT_GATT_CHRC_WRITE | BT_GATT_CHRC_NOTIFY, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE, NULL, NULL, NULL),
	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
};

static void gfp_connect_delaywork(os_work *work)
{
	SYS_LOG_INF("gfp_connect_delaywork");

	if (gfp_ble_stream) {
		//ret = stream_open(gfp_ble_stream, MODE_IN_OUT);
		//if (ret) {
		//	SYS_LOG_ERR("stream_open Failed");
		//} else 
		{
			gfp_info = bt_manager_mem_malloc(sizeof(struct gfp_info_t));
			if (!gfp_info) {
				SYS_LOG_ERR("Failed malloc gfp_info");
			} else {
				memset(gfp_info, 0, sizeof(struct gfp_info_t));
			}
		}

		ble_stream_opened = 1;
		SYS_LOG_INF("ble_stream_opened %d.",ble_stream_opened);
		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &run_delaywork_tx, 0);
		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &run_delaywork_rx, 0);
	}
}

static void gfp_disconnect_delaywork(os_work *work)
{
	int ret;
	SYS_LOG_INF("gfp_ble_stream");
    int remain_time = 0;

	if (gfp_ble_stream) {
		ret = stream_close(gfp_ble_stream);
		if (ret) {
			SYS_LOG_ERR("stream_close Failed");
		} else {
            if((remain_time = bt_manager_osal_delayed_work_remaining_get(&auth_work))){
                SYS_LOG_INF("@@@@gfp remain@@@@ %d",remain_time);
                fastpair_timeout_handle(NULL);
            }

			gfp_auth_timeout_stop();
			os_mutex_lock(&gfp_tx_mutex, OS_FOREVER);
			SYS_LOG_INF("free-----");

			if (gfp_info) {

				if (gfp_info->tx_loop_buf.data_buf)
				{
					bt_manager_mem_free(gfp_info->tx_loop_buf.data_buf);
					memset(&gfp_info->tx_loop_buf, 0 , sizeof(gfp_info->tx_loop_buf));
				}
				bt_manager_mem_free(gfp_info);
				gfp_info = NULL;
			}
			os_mutex_unlock(&gfp_tx_mutex);
			ble_stream_opened = 0;
			SYS_LOG_INF("ble_stream_opened %d.",ble_stream_opened);
		}
		//gfp_resource_release();
	}
}

const gfp_recv_cmd_list_s gfp_recv_cmd_list[] = {
    {BLE_KEY_PAIRING, (characteristic_write_callback_t)perform_key_based_pairing},
    {BLE_PASS_KEY, (characteristic_write_callback_t)passkey_written},
    {BLE_ACCOUNT_KEY, (characteristic_write_callback_t)account_key_written},
    {BLE_ADDITIONAL_DATA, (characteristic_write_callback_t)additional_data_written},
};

static void gfp_recv_proc(u8_t *buf, u16_t len)
{
    void *attr;
    u16_t payload_len;
    u8_t num;
    int i;
    
    memcpy(&attr, buf, sizeof(u32_t));
    memcpy(&payload_len, buf+sizeof(u32_t), sizeof(u16_t));
    
    num = gfp_uuid_num_get(attr);

    for (i = 0 ; i < sizeof(gfp_recv_cmd_list) / sizeof(gfp_recv_cmd_list_s); i++) {
        if (gfp_recv_cmd_list[i].recv_cmd_type  == num) {
            SYS_LOG_INF(" gfp cmd %x start!!", num);
            gfp_recv_cmd_list[i].cmd_cbk(buf+sizeof(u32_t)+sizeof(u16_t), payload_len);
            break;
        }
    }

    return;
}

static void gfp_rx_process(void)
{
	u16_t len, total_len = 0;
	u16_t payload_len = 0;
	int timeout_count = 0;
	u8_t read_buf[128];
	
	memset(read_buf, 0, 128);
	len = stream_read(gfp_ble_stream, read_buf, sizeof(u32_t));
	if (len <= 0) {
		//SYS_LOG_ERR("");
		return;
	}
	SYS_LOG_INF("gfp_ble_stream attr: %p", (void *)&read_buf[0]);
	len = stream_read(gfp_ble_stream, (u8_t *)&payload_len, sizeof(u16_t));
	if (len <= 0) {
		SYS_LOG_ERR("");
		return;
	}
	SYS_LOG_INF("gfp_ble_stream payload_len: %d", payload_len);
	if (payload_len + sizeof(u32_t) + sizeof(u16_t) > 128)
		return;

	while (stream_get_length(gfp_ble_stream) < payload_len) {
		if (timeout_count++ > 100) {
			break;
		}

		os_sleep(1);
	}

	memcpy(read_buf + sizeof(u32_t), &payload_len, sizeof(u16_t));
	stream_read(gfp_ble_stream, read_buf + sizeof(u32_t) + sizeof(u16_t), payload_len);
	total_len = payload_len + sizeof(u32_t) + sizeof(u16_t);
	print_hex_comm("data:", read_buf, total_len);
	gfp_recv_proc(read_buf, total_len);
}

int gfp_send_pkg_to_stream(u8_t	*data_ptr, u16_t length, int num)
{
	int ret = 0;
	struct gfp_info_t *p;
	u8_t number = (u8_t)num;

	if ((!length) || (length > 256) || (!data_ptr)) {
		return 0;
	}

	//SYS_LOG_INF("cmd(%d), %d", cmd, length);
	//print_hex_comm("d2:",data_ptr,16);

	os_mutex_lock(&gfp_tx_mutex, OS_FOREVER);
	p = gfp_info;
	if (!ble_stream_opened || !p) {
		goto exit_send_pkt;
	}
	
	if (num)
	{
		if (!p->tx_loop_buf.data_buf)
		{
			p->tx_loop_buf.buf_size = GFP_TX_CMD_BUF_SIZE;
			p->tx_loop_buf.data_buf = (u8_t *)app_mem_malloc(p->tx_loop_buf.buf_size);
			if (!p->tx_loop_buf.data_buf) goto exit_send_pkt;
		}

		if ((sizeof(u16_t) + sizeof(u8_t) + length) <= (p->tx_loop_buf.buf_size - p->tx_loop_buf.data_count))
		{
			if (sizeof(u8_t) != bt_loop_buffer_write(&p->tx_loop_buf, &number, sizeof(u8_t)))
				SYS_LOG_ERR("");

			if (sizeof(u16_t) != bt_loop_buffer_write(&p->tx_loop_buf, &length, sizeof(u16_t)))
				SYS_LOG_ERR("");
			
			if(length != bt_loop_buffer_write(&p->tx_loop_buf, data_ptr, length))
				SYS_LOG_ERR("");
		}
		else
		{
			SYS_LOG_ERR("0x%x 0x%x.",
				length,(p->tx_loop_buf.buf_size - p->tx_loop_buf.data_count));
			goto exit_send_pkt;
		}
	}

exit_send_pkt:
	os_mutex_unlock(&gfp_tx_mutex);
	SYS_LOG_INF("exit");

	return ret;
}

static void gfp_tx_process(void)
{
	int ret;
	u16_t get_len = 0;
	u8_t tptr[160];
	struct gfp_info_t *p;
	u8_t num;

	os_mutex_lock(&gfp_tx_mutex, OS_FOREVER);
	p = gfp_info;
	if (!ble_stream_opened || !p) {
		os_mutex_unlock(&gfp_tx_mutex);
		return;
	}

	if (p->tx_loop_buf.data_count) {

		bt_loop_buffer_read(&p->tx_loop_buf, &num, sizeof(u8_t));
		SYS_LOG_INF("num %d",num);
		bt_loop_buffer_read(&p->tx_loop_buf, &get_len, sizeof(u16_t));
		bt_loop_buffer_read(&p->tx_loop_buf, tptr, get_len);

		os_mutex_unlock(&gfp_tx_mutex);

		gfp_tx_attr_set((void *)gfp_uuid_tx_chrc_attr_get(num), (void *)gfp_uuid_tx_attr_get(num));
		ret = stream_write(gfp_ble_stream, &tptr[0], get_len);

		if (ret > 0) {
			SYS_LOG_INF("GFP CMD TX: %d, %d\n", get_len, ret);
		} else {
			SYS_LOG_ERR("CMD ERR TX: %d, %d\n", get_len, ret);
		}
		return;
	}	

	os_mutex_unlock(&gfp_tx_mutex);
}

static void gfp_timeout_handle(os_work *work) 
{
	fastpair_timeout_handle();
}


static void gfp_run_delaywork_rx(os_work *work)
{
	if (gfp_ble_stream && ble_stream_opened) {
		gfp_rx_process();
		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &run_delaywork_rx, 5);
	}
}
static void gfp_run_delaywork_tx(os_work *work)
{
	if (gfp_ble_stream && ble_stream_opened) {
		gfp_tx_process();
		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &run_delaywork_tx, 50);
	}
}

static void gfp_ble_connect(BOOL connected)
{
	SYS_LOG_INF("%s", (connected) ? "connected" : "disconnected");
	if (connected) {
		if (stream_open(gfp_ble_stream, MODE_IN_OUT)) {
			SYS_LOG_ERR("stream_open Failed");
			return;
		}

		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &connect_delaywork, 0);

	} else {
		SYS_LOG_INF("ble_stream_opened %d.",ble_stream_opened);
		if (!ble_stream_opened)
			return;
		SYS_LOG_INF("ble_stream_opened %d.",ble_stream_opened);

		bt_manager_osal_delayed_work_submit_to_queue(&gfp_spp_ble_q, &disconnect_delaywork, 0);
	}
}
#if 0
void pair_connect_delaywork(void)
{
	SYS_LOG_INF("pair_connect_delaywork");
	bt_manager_osal_delayed_work_submit(&pair_delaywork, 50);
}
//extern void pair_connect_reply(os_work *work);
#endif
/* Start after bt engine ready */
void gfp_ble_stream_init(void)
{
	struct gfp_ble_stream_init_param init_param;

	fastpair_init();

	k_work_queue_start(&gfp_spp_ble_q, ble_gfp_stack, K_THREAD_STACK_SIZEOF(ble_gfp_stack), 11, NULL);

	k_thread_name_set(&gfp_spp_ble_q.thread, "gfp_spp_ble_q");
	//os_work_q_start(&gfp_spp_ble_q, (os_thread_stack_t)ble_gfp_stack, BLE_TEST_STACKSIZE, 11);
	bt_osal_delayed_work_init(&connect_delaywork, gfp_connect_delaywork);
	bt_osal_delayed_work_init(&disconnect_delaywork, gfp_disconnect_delaywork);
	bt_osal_delayed_work_init(&run_delaywork_tx, gfp_run_delaywork_tx);
	bt_osal_delayed_work_init(&run_delaywork_rx, gfp_run_delaywork_rx);
	//bt_osal_thread_timer_init(&auth_timer, gfp_ble_active_disconnect, NULL);
	bt_osal_delayed_work_init(&auth_work, gfp_timeout_handle);
	//bt_osal_delayed_work_init(&pair_delaywork, pair_connect_reply);
	SYS_LOG_INF("%s %d.",__func__,__LINE__);

	init_param.gatt_attr = &gfp_gatt_attr[0];
	init_param.attr_size = ARRAY_SIZE(gfp_gatt_attr);
	init_param.keypairing_write_attr = &gfp_gatt_attr[2];
	init_param.passkey_write_attr = &gfp_gatt_attr[5];
	init_param.accountkey_write_attr = &gfp_gatt_attr[8];
	init_param.addtional_write_attr = &gfp_gatt_attr[10];

	init_param.keypairing_ccc_attr = &gfp_gatt_attr[3];
	init_param.passkey_ccc_attr = &gfp_gatt_attr[6];
	init_param.addtional_ccc_attr = &gfp_gatt_attr[11];

	init_param.connect_cb = gfp_ble_connect;
	//SYS_LOG_ERR("connect_cb 0x%p func 0x%p",init_param.connect_cb,gfp_ble_connect);

	/* K_FOREVER, K_NO_WAIT,  K_MSEC(ms) */
	init_param.read_timeout = OS_NO_WAIT;
	init_param.write_timeout = OS_NO_WAIT;

	/* Just call stream_create once, for register spp/ble service
	 * not need call stream_destroy
	 */
	gfp_ble_stream = gfp_ble_stream_create(&init_param);
	if (!gfp_ble_stream) {
		SYS_LOG_ERR("stream_create failed");
	}

	btsrv_gfp_timeout_start_cb(gfp_auth_timeout_start);
	btsrv_gfp_timeout_stop_cb(gfp_auth_timeout_stop);

	gfp_spp_stream_init();
}

void gfp_ble_active_disconnect(os_work *work)
{	
	//if (ap_status_get() < AP_STATUS_AUTH)
	{
		SYS_LOG_INF("DISCONNECT");
		//if(bt_manager_ble_is_connected())
			bt_manager_ble_disconnect(NULL);
	}
}

void gfp_auth_timeout_start(u32_t duration)
{	
	//bt_manager_osal_delayed_work_cancel(&auth_work);

	//if (!bt_osal_thread_timer_is_running(&auth_work))
	{
		SYS_LOG_INF("auth timer creater");
		//bt_osal_thread_timer_start(&auth_timer, duration, 0);
		bt_manager_osal_delayed_work_submit(&auth_work, duration);
	}
}

void gfp_auth_timeout_stop(void)
{	
	//if (bt_osal_thread_timer_is_running(&auth_work))
	{
		SYS_LOG_INF("auth timer destory");
		//bt_osal_thread_timer_stop(&auth_timer);
		bt_manager_osal_delayed_work_cancel(&auth_work);
	}
}

u8_t gfp_uuid_num_get(void *attr)
{
	if ((&gfp_gatt_attr[1] == attr) || (&gfp_gatt_attr[2] == attr))
	{
		return BLE_KEY_PAIRING;
	}
	else if ((&gfp_gatt_attr[4] == attr) || (&gfp_gatt_attr[5] == attr))
	{
		return BLE_PASS_KEY;
	} 
	else if ((&gfp_gatt_attr[7] == attr) || (&gfp_gatt_attr[8] == attr))
	{
		return BLE_ACCOUNT_KEY;
	}
	else if ((&gfp_gatt_attr[9] == attr) || (&gfp_gatt_attr[10] == attr))
	{
		return BLE_ADDITIONAL_DATA;
	}

	return BLE_FP_CHARACTERISTICS_NUM;
}

int gfp_uuid_tx_chrc_attr_get(u8_t num)
{
	if (BLE_KEY_PAIRING == num)
	{
		return (int)&gfp_gatt_attr[1];
	}
	else if (BLE_PASS_KEY == num)
	{
		return (int)&gfp_gatt_attr[4];
	} 
	else if (BLE_ADDITIONAL_DATA == num)
	{
		return (int)&gfp_gatt_attr[9];
	} 

	return 0;
}

int gfp_uuid_tx_attr_get(u8_t num)
{
	if (BLE_KEY_PAIRING == num)
	{
		return (int)&gfp_gatt_attr[2];
	}
	else if (BLE_PASS_KEY == num)
	{
		return (int)&gfp_gatt_attr[5];
	} 
	else if (BLE_ADDITIONAL_DATA == num)
	{
		return (int)&gfp_gatt_attr[10];
	} 

	return 0;
}

