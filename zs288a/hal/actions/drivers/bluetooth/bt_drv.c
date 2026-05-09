/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Bluetooth driver for Actions SoC
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <zephyr/sys/__assert.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <soc_atp.h>
#include <drivers/ipmsg.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/bluetooth/bt_drv.h>
#include <zephyr/drivers/gpio.h>
#include <soc_dsp.h>
#include <drivers/compensation.h>
#include "ecc_acts.h"
#include "btdrv_ctx.h"

#ifdef CONFIG_BT_DRV_MANAGER
#include "bt_drv_manager.h"
#endif
#include <zephyr/pm/device.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(bt_drv, CONFIG_LOG_DEFAULT_LEVEL);

#ifndef CONFIG_SOC_TESTCHIP
#define BTNODE	DT_NODELABEL(bluetooth)
#define PROP(prop)	DT_PROP(BTNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(BTNODE, prop)
#endif


#define CONFIG_HCI_RX_THREAD 1
#define CFG_USE_TWS_SHARERAM_PKT    0

#ifdef CONFIG_BT_HCI_TX_PRINT
static const char *tx_type_str[] = {
	"NULL:",
	"TX:01 ",
	"TX:02 ",
	"TX:03 ",
	"TX:04 "
};
#endif

#ifdef CONFIG_BT_HCI_RX_PRINT
static const char *rx_type_str[] = {
	"NULL:",
	"RX:01 ",
	"RX:02 ",
	"RX:03 ",
	"RX:04 ",
};
#endif

#define BTC_BIN_ADDR (0x08100000)
#define BTC_BIN_SIZE (0x34000)

enum {
	BT_CPU_ENABLE,
	BT_CPU_READY,
#ifdef CONFIG_BT_CTRL_TWS
	/* Need to clear bt cpu tws0 pending */
	BT_CPU_TWS0_PENDING,
	BT_CPU_TWS1_PENDING,
#endif
	BT_RX_THREAD_EXIT,
	BT_CPU_NUM_FLAGS,
};


static struct {
	struct device *dev;
	ATOMIC_DEFINE(flags, BT_CPU_NUM_FLAGS);
	btdrv_hci_cb_t *hci_cb;
	uint8_t main_btcore; /*0:bt cpu0 1:bt cpu1*/
	uint8_t bt1_required;/*bt cpu1 need startup*/

	struct k_sem ready_sem;
	struct k_sem hci_rx_sem;
	atomic_t hci_rx_cnt;
	atomic_t log_rx_cnt;

	atomic_t dvfs_is_set;

	/* message send to bt cpu */
	rbuf_msg_t msg;
	uint32_t msg_tx_id;
	uint32_t msg_rx_id;
	uint32_t hci_tx_id;
	uint32_t hci_rx_id;
	uint32_t log_rx_id;

	atomic_t bt1_hci_rx_cnt;
	atomic_t bt1_log_rx_cnt;
	uint32_t bt1_msg_tx_id;
	uint32_t bt1_msg_rx_id;
	uint32_t bt1_hci_tx_id;
	uint32_t bt1_hci_rx_id;
	uint32_t bt1_log_rx_id;

	uint32_t main_msg_tx_id;
	uint32_t main_msg_rx_id;
	uint32_t main_hci_tx_id;
	uint32_t main_hci_rx_id;

#ifdef CONFIG_BT_CTRL_TWS
	btdrv_tws_cb_t tws0_cb;
	btdrv_tws_cb_t tws1_cb;
	uint32_t tws_tx_id[2];
	uint32_t tws_rx_id[2];
#endif
	uint8_t bt_addr[6];
} btc = {
	.ready_sem = Z_SEM_INITIALIZER(btc.ready_sem, 0, 1),
	.hci_rx_sem = Z_SEM_INITIALIZER(btc.hci_rx_sem, 0, UINT_MAX),
	.hci_rx_cnt = ATOMIC_INIT(0),
	.log_rx_cnt = ATOMIC_INIT(0),
	.dvfs_is_set = ATOMIC_INIT(0),

	.bt1_hci_rx_cnt = ATOMIC_INIT(0),
	.bt1_log_rx_cnt = ATOMIC_INIT(0),
};

static btdrv_init_param_t drv_init_param;
uint32_t bt2bt_shareram = 0;
#ifdef CONFIG_SUPPORT_BT_CPU1
static rbuf_t* bt2bt_shareram_rbuf = NULL;
#endif

#ifdef CONFIG_BT_ECC_ACTS
static struct ecc_info {
	struct k_work work;
	ATOMIC_DEFINE(flag, NUM_ECC_FLAGS);
	/* ecc request data size */
	uint16_t size;
	/* ecc request data */
	uint8_t req[128];
	/* ecc response data */
	uint8_t rsp[128];
} btc_ecc;
#endif

#ifdef CONFIG_BT_CTRL_TWS
struct btc_tws {
	/* tws interrupt time */
	uint32_t bt_clk;
	uint16_t intra_off;
	/* timer mode: us/navtive */
	uint8_t  mode;
	/* flag of esco/iso pkt */
	uint8_t  flag;
	/* tws interrupt type */
	uint8_t  type;
	/* clear interrup pending counter */
	uint8_t  pcnt;
	/* write data counter */
	uint8_t  wcnt;
	/* read data counter */
	uint8_t  rcnt;
	/* pkt sequence number */
	uint16_t seq;
	/* data len of hci pkt */
	uint16_t data_len;
#if CFG_USE_TWS_SHARERAM_PKT
	/* hci pkt */
	uint8_t  data[256];
#endif
} __packed;

#define BT_TWS_SIZE    sizeof(struct btc_tws)

/* tws_tx: main -> bt. tws_rx: bt -> main. */
static struct btc_tws *tws_rx[2];
static struct btc_tws *tws_tx[2];
#endif

#if CONFIG_HCI_RX_THREAD
static K_THREAD_STACK_DEFINE(rx_thread_stack, 1024);
static struct k_thread rx_thread_data;
#endif

#ifdef CONFIG_BT_CTRL_LOG
#define BTC_LOG_SIZE (512)

#endif

/* custom hci buf header */
struct bt_hci_hdr {
	/* length of hci packet, round up to 4-byte */
	uint16_t len;
	/* hci packet type */
	uint8_t type;
	uint8_t rfu;
} __packed;

#define BT_HCI_HDR_SIZE sizeof(struct bt_hci_hdr)

/* hci rx/tx data transmit on rbuf */
static struct hci_data {
	/* hci header */
	union {
		struct bt_hci_hdr hdr;
		uint8_t hdr_buff[BT_HCI_HDR_SIZE];
	};
	/* hci packet, Core 5.2 [Vol 4, Part E, 5.4] */
	uint8_t *pkt;
	/* length of hci packet */
	uint16_t pkt_len;
	/* total length of hci data, round up to 4-byte */
	uint16_t total;
	/* current offset of hci packet */
	uint16_t offset;
	/* need to copy header if false */
	uint8_t hdr_len;
	bool has_hdr;
} rx, tx;

static int print_hex(const char *prefix, const uint8_t *data, int size)
{
	int n = 0;

	if (!size) {
		printk("%s zero-length signal packet\n", prefix);
		return 0;
	}

	if (prefix) {
		printk("%s", prefix);
	}

	while (size--) {
		printk("%02x ", *data++);
		n++;
		if (n % 16 == 0) {
			printk("\n");
		}
	}

	if (n % 16) {
		printk("\n");
	}

	return 0;
}

static void rbuf_info_dump(rbuf_t *rbuf)
{
	if ((rbuf->tmp_head != rbuf->head) || (rbuf->tmp_tail != rbuf->tail)) {
		printk("tmp head %u, head %u, tmp tail %u, tail %u\n",
			rbuf->tmp_head, rbuf->head, rbuf->tmp_tail, rbuf->tail);
	}
}

static unsigned int rbuf_put_data(uint32_t id, void *data, uint16_t len)
{
	uint32_t size;
	void *buf = NULL;

	if (!data || !len) {
		return 0;
	}

	buf = rbuf_put_claim(RBUF_FR_OF(id), len, &size);
	if (!buf) {
		return 0;
	}

	memcpy(buf, data, MIN(len, size));
	rbuf_put_finish(RBUF_FR_OF(id), size);

	return size;
}


#ifdef CONFIG_BT_CTRL_LOG
static int btc_log_handler(void *context, void *data, unsigned int size)
{
#ifdef CONFIG_ACTIONS_PRINTK_DMA
	uart_dma_send_buf_prepare(data, size);
#else
	char log_buf[65];
	short len;
	int offset;

	for(offset = 0; offset < size; offset += sizeof(log_buf) - 1) {
		len = (size - offset) > (sizeof(log_buf) - 1) ? (sizeof(log_buf) - 1) : (size - offset);
		memcpy(log_buf, (char*)data + offset, len);
		log_buf[len] = 0;
		printk("%s", log_buf);
		offset += len;
	}
#endif

	return size;
}

static void btc_log_handle(void)
{
	int size;
	unsigned int key;

	if (ipmsg_pending(btc.log_rx_id)){

		if (atomic_get(&btc.log_rx_cnt)){
			atomic_dec(&btc.log_rx_cnt);
		}

		size = 0;
		key = irq_lock();	//btcpu连续的打印语句不应被其它核心的打印插入
#ifdef CONFIG_ACTIONS_PRINTK_DMA
		if (btc.bt1_required == 1 && ipmsg_pending(btc.log_rx_id)){
			uart_dma_send_buf_prepare("[c0]", 4);
		}
#endif
		while (ipmsg_pending(btc.log_rx_id)) {
 			size += ipmsg_recv(btc.log_rx_id, BTC_LOG_SIZE, btc_log_handler, NULL);
		}
		irq_unlock(key);

#ifdef CONFIG_ACTIONS_PRINTK_DMA
		if(size) {
			uart_dma_send_buf_prepare_over();
		}
#endif
	}

	if (ipmsg_pending(btc.bt1_log_rx_id)){

		if (atomic_get(&btc.bt1_log_rx_cnt)){
			atomic_dec(&btc.bt1_log_rx_cnt);
		}

		size = 0;
		key = irq_lock();	//btcpu连续的打印语句不应被其它核心的打印插入

#ifdef CONFIG_ACTIONS_PRINTK_DMA
		if (ipmsg_pending(btc.bt1_log_rx_id)){
			uart_dma_send_buf_prepare("[c1]", 4);
		}
#endif
		while (ipmsg_pending(btc.bt1_log_rx_id)) {
			size += ipmsg_recv(btc.bt1_log_rx_id, BTC_LOG_SIZE, btc_log_handler, NULL);
		}
		irq_unlock(key);
#ifdef CONFIG_ACTIONS_PRINTK_DMA
		if(size) {
			uart_dma_send_buf_prepare_over();
		}
#endif
	}
}

static void bt_log_controler(bool log_on)
{
	if (!atomic_test_bit(btc.flags, BT_CPU_READY)) {
		return;
	}

    printk("bt_log_controler:%d\n",log_on);
	if (log_on) {
		btc.msg.type = MSG_BT_LOG_ON;
		btc.msg.data.w[0] = btc.log_rx_id;
	} else {
		btc.msg.type = MSG_BT_LOG_OFF;
		btc.msg.data.w[0] = 1;		/* Log out from uart */
	}

	rbuf_put_data(btc.msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
	ipmsg_notify(btc.dev, 0);

#ifdef CONFIG_SUPPORT_BT_CPU1
	if (btc.bt1_required == 0){
		return;
	}

	if (log_on) {
		btc.msg.type = MSG_BT_LOG_ON;
		btc.msg.data.w[0] = btc.bt1_log_rx_id;
	} else {
		btc.msg.type = MSG_BT_LOG_OFF;
		btc.msg.data.w[0] = 1;		/* Log out from uart */
	}
	rbuf_put_data(btc.bt1_msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
	ipmsg_notify(btc.dev, 1);
#endif
}


#ifdef CONFIG_PM_DEVICE
static void btc_pm_ctrl_cb(uint32_t command, uint32_t state)
{
	switch (state) {
	case PM_DEVICE_ACTION_RESUME:
		bt_log_controler(true);
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		bt_log_controler(false);
		break;
	default:
		break;;
		k_yield();
	}
}
#else
#define btc_pm_ctrl_cb	NULL
#endif

#endif



static unsigned int rbuf_get_data(uint32_t id, void *dst, uint16_t len)
{
	uint32_t size;
	void *buf = NULL;

	if (!dst || !len) {
		return 0;
	}

	buf = rbuf_get_claim(RBUF_FR_OF(id), len, &size);
	if (!buf) {
		return 0;
	}

	memcpy(dst, buf, MIN(len, size));
	rbuf_get_finish(RBUF_FR_OF(id), size);

	return size;
}

#ifdef CONFIG_BT_ECC_ACTS
static void ecc_send(unsigned short type, int err, int id, void *data, uint16_t len)
{
	unsigned short flag = 0;
	uint8_t *p_data = data;
	uint16_t pos = 0, copy_len;

	k_sched_lock();

	btc.msg.type = type;
	btc.msg.flag = flag++;
	btc.msg.data.w[0] = err;
	btc.msg.data.w[1] = id;
	rbuf_put_data(btc.main_msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));

	if ((err == 0) && data) {
		while (pos < len) {
			btc.msg.type = type;
			btc.msg.flag = flag++;
			copy_len = ((len - pos) > 16) ? 16 : (len - pos);
			memcpy(btc.msg.data.b, &p_data[pos], copy_len);
			rbuf_put_data(btc.main_msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
			pos += copy_len;
		}
	}

	ipmsg_notify(btc.dev, btc.main_btcore);

	k_sched_unlock();
}

static int emulate_le_p192_public_key(void)
{
	int ret;
	struct bt_gen_p192_pk_rsp *rsp = (void *)btc_ecc.rsp;

	LOG_INF("gen p192 public key");

	ret = ecc_gen_p192_pk(rsp->public_key, rsp->private_key);
	if (ret) {
		goto done;
	}

	/* Convert key from big-endian to little-endian */
	sys_mem_swap(rsp->public_key, 24);
	sys_mem_swap(&rsp->public_key[24], 24);
	sys_mem_swap(rsp->private_key, 24);
	print_hex("public key: ", rsp->public_key, 48);
	print_hex("private key: ", rsp->private_key, 24);

done:
	ecc_send(MSG_BT_GEN_P192_PK, ret, sizeof(*rsp), rsp, sizeof(*rsp));
	return ret;
}

static int emulate_le_p192_dhkey(void)
{
	int err;
	struct bt_gen_p192_dhkey_req *req = (void *)btc_ecc.req;
	struct bt_gen_p192_dhkey_rsp *rsp = (void *)btc_ecc.rsp;

	btc.msg.type = MSG_BT_GEN_P192_DHKEY;

	LOG_INF("gen p192 dhkey");
	print_hex("remote pk: ", req->remote_pk, 48);
	print_hex("private key: ", req->private_key, 24);

	/* Convert X and Y coordinates from little-endian to
	 * big-endian (expected by the crypto API).
	 */
	sys_mem_swap(req->remote_pk, 24);
	sys_mem_swap(&req->remote_pk[24], 24);
	/* valid remote public key first and send the result to btc */
	err = ecc_valid_p192_pk(req->remote_pk);
	if (err) {
		goto done;
	}

	sys_mem_swap(req->private_key, 24);
	err = ecc_gen_p192_dhkey(req->remote_pk, req->private_key, rsp->dhkey);
	if (err) {
		goto done;
	}

	/* Convert dhkey from big-endian to little-endian */
	sys_mem_swap(rsp->dhkey, 24);
	rsp->id = req->id;
	print_hex("dhkey: ", rsp->dhkey, 24);

done:
	ecc_send(MSG_BT_GEN_P192_DHKEY, err, (int)req->id, rsp->dhkey, sizeof(rsp->dhkey));
	return err;
}

static int emulate_le_p256_public_key(void)
{
	int ret;
	struct bt_gen_p256_pk_rsp *rsp = (void *)btc_ecc.rsp;

	LOG_INF("gen p256 pk");

	ret = ecc_gen_p256_pk(rsp->public_key, rsp->private_key);
	if (ret) {
		goto done;
	}

	sys_mem_swap(rsp->public_key, 32);
	sys_mem_swap(&rsp->public_key[32], 32);
	sys_mem_swap(rsp->private_key, 32);
	print_hex("public key: ", rsp->public_key, 64);
	print_hex("private key: ", rsp->private_key, 32);

done:
	ecc_send(MSG_BT_GEN_P256_PK, ret, sizeof(*rsp), rsp, sizeof(*rsp));
	return ret;
}

static int emulate_le_p256_dhkey(void)
{
	int err;
	struct bt_gen_p256_dhkey_req *req = (void *)btc_ecc.req;
	struct bt_gen_p256_dhkey_rsp *rsp = (void *)btc_ecc.rsp;

	btc.msg.type = MSG_BT_GEN_P256_DHKEY;

	LOG_INF("gen p256 dhkey");
	print_hex("remote pk: ", req->remote_pk, 64);
	print_hex("private key: ", req->private_key, 32);

	/* Convert X and Y coordinates from little-endian to
	 * big-endian (expected by the crypto API).
	 */
	sys_mem_swap(req->remote_pk, 32);
	sys_mem_swap(&req->remote_pk[32], 32);
	/* valid remote public key first and send the result to btc */
	err = ecc_valid_p256_pk(req->remote_pk);
	if (err) {
		goto done;
	}

	sys_mem_swap(req->private_key, 32);
	err = ecc_gen_p256_dhkey(req->remote_pk, req->private_key, rsp->dhkey);
	if (err) {
		goto done;
	}

	/* Convert dhkey from little-endian to big-endian */
	sys_mem_swap(rsp->dhkey, 32);
	rsp->id = req->id;
	print_hex("dhkey: ", rsp->dhkey, 32);

done:
	ecc_send(MSG_BT_GEN_P256_DHKEY, err, (int)req->id, rsp->dhkey, sizeof(rsp->dhkey));
	return err;
}

static void emulate_key(struct k_work *item)
{
	if (btc_ecc.size) {
		rbuf_get_data(btc.main_msg_rx_id, (void *)btc_ecc.req, btc_ecc.size);
	}

	if (atomic_test_bit(btc_ecc.flag, PENDING_P192_PUB_KEY)) {
		emulate_le_p192_public_key();
		atomic_clear_bit(btc_ecc.flag, PENDING_P192_PUB_KEY);
	} else if (atomic_test_bit(btc_ecc.flag, PENDING_P192_DHKEY)) {
		emulate_le_p192_dhkey();
		atomic_clear_bit(btc_ecc.flag, PENDING_P192_DHKEY);
	} else if (atomic_test_bit(btc_ecc.flag, PENDING_P256_PUB_KEY)) {
		emulate_le_p256_public_key();
		atomic_clear_bit(btc_ecc.flag, PENDING_P256_PUB_KEY);
	} else if (atomic_test_bit(btc_ecc.flag, PENDING_P256_DHKEY)) {
		emulate_le_p256_dhkey();
		atomic_clear_bit(btc_ecc.flag, PENDING_P256_DHKEY);
	} else {
		LOG_ERR("Unhandled ECC request");
	}
}
#endif


static void btc_msg_handler(uint32_t msg_rx_id)
{
	uint16_t ret;
	rbuf_msg_t rx_msg = {0};

#ifdef CONFIG_BT_ECC_ACTS
	/* wait for ecc request processing to complte */
	if (atomic_get(btc_ecc.flag)) {
		return;
	}
#endif

	ret = rbuf_get_data(msg_rx_id, &rx_msg, sizeof(rbuf_msg_t));
	if (ret != sizeof(rbuf_msg_t)) {
		return;
	}

	LOG_INF("msg type: %x, data size: %u\n", rx_msg.type, rx_msg.data.w[0]);

	switch (rx_msg.type) {
	case MSG_BT_HCI_OK:
		if(msg_rx_id == btc.main_msg_rx_id){
			k_sem_give(&btc.ready_sem);
			atomic_set_bit(btc.flags, BT_CPU_READY);
		}
		break;
#ifdef CONFIG_BT_ECC_ACTS
	case MSG_BT_GEN_P192_PK:
		btc_ecc.size = 0;
		atomic_set_bit(btc_ecc.flag, PENDING_P192_PUB_KEY);
		break;
	case MSG_BT_GEN_P192_DHKEY:
		btc_ecc.size = sizeof(struct bt_gen_p192_dhkey_req);
		atomic_set_bit(btc_ecc.flag, PENDING_P192_DHKEY);
		break;
	case MSG_BT_GEN_P256_PK:
		btc_ecc.size = 0;
		atomic_set_bit(btc_ecc.flag, PENDING_P256_PUB_KEY);
		break;
	case MSG_BT_GEN_P256_DHKEY:
		btc_ecc.size = sizeof(struct bt_gen_p256_dhkey_req);
		atomic_set_bit(btc_ecc.flag, PENDING_P256_DHKEY);
		break;
#endif
	default:
		LOG_ERR("unknown msg(type %x)!", rx_msg.type);
		break;
	}

#ifdef CONFIG_BT_ECC_ACTS
	/* process ecc requests */
	if (atomic_get(btc_ecc.flag) > 0) {
		acts_work_submit(&btc_ecc.work);
		return;
	}
#endif

}

/* process hci rx buf after reciving */
static inline void read_complete(void)
{
#ifdef CONFIG_BT_HCI_RX_PRINT
	print_hex(rx_type_str[rx.hdr.type], rx.pkt, rx.pkt_len);
#endif
	if (btc.hci_cb && rx.pkt) {
		btc.hci_cb->recv(rx.pkt_len);
	}

	memset(&rx, 0, sizeof(struct hci_data));

	/* if hci rx rbuf is not empty and hci rx sem is zero, then read again */
	if (!k_sem_count_get(&btc.hci_rx_sem) && ipmsg_pending(btc.main_hci_rx_id)) {

		if (btc.main_hci_rx_id == btc.bt1_hci_rx_id) {
			atomic_inc(&btc.bt1_hci_rx_cnt);
		}else{
			atomic_inc(&btc.hci_rx_cnt);
		}
		k_sem_give(&btc.hci_rx_sem);
	}
}

static uint16_t btdrv_cal_acl_packet_need_len(uint8_t *hdr, uint16_t hdr_size, uint16_t exp_len)
{
	uint16_t handle, need_len, l2cap_len;
	uint8_t flags;

	handle = (hdr[1] <<8 | hdr[0]);
	flags = (handle >> 12) & 0xF;

	if (flags == BT_ACL_HDL_FLAG_START) {
		if (hdr_size >= 6) {
			l2cap_len = (hdr[5] << 8 | hdr[4]);
			need_len = l2cap_len + HCI_ACL_HDR_SIZE + HCI_L2CAP_HEAD_SIZE;
			if (l2cap_len > BTDRV_BR_MAX_MTU_A2DP_AAC || exp_len > need_len) {
				LOG_ERR("l2cap_len too length %d exp_len %d hdr %2x %2x %2x %2x %2x %2x\n",
						l2cap_len, exp_len, hdr[0], hdr[1], hdr[2], hdr[3], hdr[4], hdr[5]);
			}
			return (need_len > exp_len)? need_len : exp_len;
		} else {
			if (BT_MAX_RX_ACL_LEN) {
				/* If the packet split by controler in transfer,
				 * can't calculate the max need length, just alloc max length.
				 */
				return (BTDRV_BR_MAX_MTU_A2DP_AAC + HCI_ACL_HDR_SIZE + HCI_L2CAP_HEAD_SIZE);
			} else {
				/* default buffer lengh */
				return 0;
			}
		}
	} else {
		return exp_len;
	}
}


static uint8_t lost_media = 0;
static uint16_t lost_handle = 0;
static int (*media_filter_cb)(int16_t handle, uint16_t cid) = NULL;

static uint8_t check_filter_media_data(uint8_t *data,uint16_t data_size)
{
    if(media_filter_cb == NULL) {
        lost_handle = 0;
        lost_media = 0;
        return 0;
    }

    uint16_t handle = data[0] | ((data[1]&0xf) << 8);
    uint8_t continue_frag = ((data[1]&0x30) == 0x10)? 1 : 0;
    if(!continue_frag) {
        if(lost_handle && lost_handle == handle) {
            lost_handle = 0;
        }

        if (data_size >= 8){
            uint16_t cid = data[6] | (data[7] << 8);
            if(media_filter_cb && media_filter_cb(handle, cid)) {
                lost_media = 1;
                lost_handle = handle;
            } else {
                lost_media = 0;
            }
        } else {
            lost_media = 0;
        }
    } else {
        if(lost_handle && lost_handle == handle) {
            lost_media = 1;
        } else {
            lost_media = 0;
        }
    }
    return lost_media;
}



int bt_drv_register_media_filter_func(int (*media_filter_func)(int16_t handle, uint16_t cid))
{
	media_filter_cb = media_filter_func;
	return 0;
}

static void get_rx_buf(uint8_t *hdr, uint16_t hdr_size)
{
	uint8_t evt = 0;
	uint16_t need_buf_len;

	switch (rx.hdr.type) {
	case HCI_ACL:
		rx.pkt_len = (hdr[3]<<8 | hdr[2]) + HCI_ACL_HDR_SIZE;
		need_buf_len = btdrv_cal_acl_packet_need_len(hdr, hdr_size, rx.pkt_len);
		if(check_filter_media_data(hdr, hdr_size)) {
			return;
		}
		break;
	case HCI_SCO:
		rx.pkt_len = hdr[2] + HCI_SCO_HDR_SIZE;
		need_buf_len = rx.pkt_len;
		break;
	case HCI_EVT:
		evt = hdr[0];
		rx.pkt_len = hdr[1] + HCI_EVT_HDR_SIZE;
		need_buf_len = rx.pkt_len;
		break;
	case HCI_ISO:
		rx.pkt_len = (hdr[3]<<8 | hdr[2]) + HCI_ISO_HDR_SIZE;
		need_buf_len = rx.pkt_len;
		break;
	default:
		rx.pkt_len = 0;
		LOG_ERR("get_rx_buf unknow type %d !\n", rx.hdr.type);
		return;
	}

	if (btc.hci_cb && btc.hci_cb->get_buf) {
		rx.pkt = btc.hci_cb->get_buf(rx.hdr.type, evt, need_buf_len);
	}
}

static inline int read_hdr(void)
{
	uint32_t size = 0;
	void *data = NULL;
	uint8_t read_size = BT_HCI_HDR_SIZE - rx.hdr_len;

	if (rx.has_hdr) {
		return rx.hdr_len;
	}

	data = rbuf_get_claim(RBUF_FR_OF(btc.main_hci_rx_id), read_size, &size);
	if (!data) {
		if (size) {
			LOG_INF("get buf header failed size %d", size);
		}
		rbuf_info_dump(RBUF_FR_OF(btc.main_hci_rx_id));
		return 0;
	}

	if (size != read_size) {
		LOG_INF("get buf header failed read %d size %d", read_size, size);
	}

	memcpy(&rx.hdr_buff[rx.hdr_len], data, size);
	rx.hdr_len += size;
	rbuf_get_finish(RBUF_FR_OF(btc.main_hci_rx_id), size);

	if (rx.hdr_len == BT_HCI_HDR_SIZE) {
		rx.total = rx.hdr.len;
		rx.has_hdr = true;
	}

	return rx.hdr_len;
}

static inline int read_buf(void)
{
	unsigned int size = 0;
	void *data = NULL;
	uint16_t cpy_len = 0;

	data = rbuf_get_claim(RBUF_FR_OF(btc.main_hci_rx_id), rx.total, &size);
	if (!data) {
		LOG_INF("alloc hci rx rbuf failed total %d(%d) size %d", rx.total, rx.hdr.len, size);
		return 0;
	}

	/* l2cap_len too length to get rx buf, avoid get_rx_buf for part of data. */
	if (!rx.pkt && (rx.total == rx.hdr.len)) {
		get_rx_buf((uint8_t *)data, (uint16_t)size);
	}

	if (rx.pkt) {
		cpy_len = MIN(rx.pkt_len - rx.offset, size);
		memcpy(rx.pkt + rx.offset, data, cpy_len);
		rx.offset += cpy_len;
	} else {
		if(lost_media) {
			cpy_len = MIN(rx.pkt_len - rx.offset, size);
			rx.offset += cpy_len;
		} else{
			LOG_ERR("read_buf total %d drop data %d!\n", rx.total, size);
		}
	}

	rbuf_get_finish(RBUF_FR_OF(btc.main_hci_rx_id), size);
	rx.total -= size;
	return size;
}

#if CONFIG_HCI_RX_THREAD
static void rx_thread(void *p1, void *p2, void *p3)
{
	unsigned int size = 0;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("rx thread started");
	atomic_clear_bit(btc.flags, BT_RX_THREAD_EXIT);

	while (1) {
		k_sem_take(&btc.hci_rx_sem, K_FOREVER);

		if (atomic_test_bit(btc.flags, BT_RX_THREAD_EXIT)) {
			LOG_INF("rx thread return");
			atomic_clear_bit(btc.flags, BT_RX_THREAD_EXIT);
			return;
		}


		if (atomic_get(&btc.bt1_hci_rx_cnt) || atomic_get(&btc.hci_rx_cnt)){

			if (btc.hci_rx_cnt > 6){
				LOG_INF("hci_rx_cnt:%ld",btc.hci_rx_cnt);
			}

			if (btc.bt1_hci_rx_cnt > 6){
				LOG_INF("bt1_hci_rx_cnt:%ld",btc.bt1_hci_rx_cnt);
			}

			if (btc.main_hci_rx_id == btc.hci_rx_id){
				atomic_dec(&btc.hci_rx_cnt);
			}else{
				atomic_dec(&btc.bt1_hci_rx_cnt);
			}
		}

		if (ipmsg_pending(btc.main_hci_rx_id )) {

			if (read_hdr() != BT_HCI_HDR_SIZE) {
				goto next_sem;
			}

			do {
				size = read_buf();
			} while (size && rx.total);

			if (!rx.total) {
				read_complete();
			} else {
				if (rx.pkt) {
					LOG_INF("read hci rx buf incompletely");
				} else {
					LOG_INF("read hci rx buf NULL");
				}
			}
		}else{
#ifdef CONFIG_BT_CTRL_LOG
			if (ipmsg_get_btc_init_param()->btc_debug_log == 2){
				btc_log_handle();
			}
#endif
		}

next_sem:
		k_yield();
	}
}
#endif

static inline unsigned int send_buf(void)
{
	uint8_t *buf = NULL;
	uint16_t copy_len;
	unsigned int size = 0;

	buf = rbuf_put_claim(RBUF_FR_OF(btc.main_hci_tx_id), tx.total, &size);
	if (buf == NULL) {
		LOG_ERR("alloc hci tx rbuf failed");
		return 0;
	}

	if (!tx.has_hdr) {
		memcpy(buf, &tx.hdr, BT_HCI_HDR_SIZE);
		buf += BT_HCI_HDR_SIZE;
		copy_len = MIN(size - BT_HCI_HDR_SIZE, tx.pkt_len - tx.offset);
		tx.has_hdr = true;
	} else {
		copy_len = MIN(size, tx.pkt_len - tx.offset);
	}

	memcpy(buf, tx.pkt + tx.offset, copy_len);
	tx.offset += copy_len;

	rbuf_put_finish(RBUF_FR_OF(btc.main_hci_tx_id), size);
	tx.total -= size;

	return size;
}

/* data fmt: hdr(4) + payload(n) */
int btdrv_send(uint8_t type, uint8_t *data, uint16_t len)
{
	int err = 0;
	unsigned int size = 0;

	if (!atomic_test_bit(btc.flags, BT_CPU_READY)) {
		return -EINVAL;
	}

	if (!data || !len) {
		return -EINVAL;
	}

	tx.pkt = data;
	tx.total = ROUND_UP(len, 4) + BT_HCI_HDR_SIZE;
	tx.hdr.len = tx.total - BT_HCI_HDR_SIZE;
	tx.hdr.type = type;
	tx.pkt_len = len;

	do {
		size = send_buf();
	} while (size && tx.total);

	if (!tx.total) {
		ipmsg_notify(btc.dev, btc.main_btcore);
#ifdef CONFIG_BT_HCI_TX_PRINT
		print_hex(tx_type_str[tx.hdr.type], tx.pkt, tx.pkt_len);
#endif
	} else {
		err = -EINVAL;
		LOG_ERR("send hci rbuf failed");
	}

	memset(&tx, 0, sizeof(struct hci_data));
	return err;
}

struct btc_protocol_mailbox {
	/* message id */
	volatile uint32_t msg_magic : 8; /* 0xcc */
	volatile uint32_t msg_status : 2;  /* 0-null, 1-new message, 2-complite */
	volatile uint32_t msg_flags : 14;  /* reserved for future */
	volatile uint32_t msg_id : 8; /* 0x1 - configure cis xfer bypass; 0x02 - configure sco xfer bypass */
	/* message result */
	volatile uint32_t result;
	/* user-defined parameter list */
	volatile uint32_t param1;
	volatile uint32_t param2;
};

struct btc_protocol_mailbox btc_prt_mailbox __in_section_unique(DSP_BT_SHARE_RAM);

void * btdrv_get_mailbox_ctx(void)
{
	return &btc_prt_mailbox;
}

void * btdrv_get_mailbox_ctx_btcpu(void)
{
	return (void *) mcu_to_btmcu_address((uint32_t)&btc_prt_mailbox, 0);
}

int btdrv_send_mailbox_sync(uint8_t msg_id, uint8_t *data, uint16_t len)
{
	int err = 0;
	unsigned int wait_times = 0;

	btc_prt_mailbox.msg_id = msg_id;

	btc_prt_mailbox.msg_flags = 0;
	btc_prt_mailbox.result = 0;
	btc_prt_mailbox.param1 = mcu_to_btmcu_address((uint32_t)data, 0);
	btc_prt_mailbox.param2 = (uint32_t)len;

	btc_prt_mailbox.msg_magic = 0xcc;
	btc_prt_mailbox.msg_status = 1;

	ipmsg_notify(btc.dev, 0);

	while (1) {
		if (btc_prt_mailbox.msg_status == 2) {
			err = btc_prt_mailbox.result;
			break;
		}
		k_busy_wait(100);
		wait_times++;
		/* FIXME: wait timeout 100ms */
		if (wait_times > 1000) {
			LOG_ERR("send mailbox 0x%x timeout", msg_id);
			err = -1;
			break;
		}
	}

	return err;
}

/* BTC interupt handler */
static void btc_recv_cb(void *context, void *arg)
{
	if (ipmsg_pending(btc.msg_rx_id)) {
		btc_msg_handler(btc.msg_rx_id);
#ifdef CFG_BTC_MONITOR
		bt_runing_cnt++;
#endif
	}

	if (ipmsg_pending(btc.hci_rx_id)) {
#if CONFIG_HCI_RX_THREAD
		atomic_inc(&btc.hci_rx_cnt);
		k_sem_give(&btc.hci_rx_sem);
		if (btc.hci_rx_cnt > 6){
			LOG_INF("btc0 irq rx_cnt:%ld",btc.hci_rx_cnt);
		}
#endif
#ifdef CFG_BTC_MONITOR
		bt_runing_cnt++;
#endif
	}

#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_pending(btc.log_rx_id)) {
		atomic_inc(&btc.log_rx_cnt);
		k_sem_give(&btc.hci_rx_sem);
	}
#endif

#ifdef CONFIG_BT_CTRL_TWS
	/* tws0 interrupt pending has been cleared */
	if (atomic_test_bit(btc.flags, BT_CPU_TWS0_PENDING) &&
		(tws_rx[0]->pcnt == tws_tx[0]->pcnt)) {
		atomic_clear_bit(btc.flags, BT_CPU_TWS0_PENDING);
	}

	if (atomic_test_bit(btc.flags, BT_CPU_TWS1_PENDING) &&
		(tws_rx[1]->pcnt == tws_tx[1]->pcnt)) {
		atomic_clear_bit(btc.flags, BT_CPU_TWS1_PENDING);
	}
#endif
}

#ifdef CONFIG_SUPPORT_BT_CPU1
/* BTC interupt handler */
static void btc1_recv_cb(void *context, void *arg)
{
	if (ipmsg_pending(btc.bt1_msg_rx_id)) {
		btc_msg_handler(btc.bt1_msg_rx_id);
	}

	if (ipmsg_pending(btc.bt1_hci_rx_id)) {
#if CONFIG_HCI_RX_THREAD
		atomic_inc(&btc.bt1_hci_rx_cnt);
		k_sem_give(&btc.hci_rx_sem);
		if (btc.bt1_hci_rx_cnt > 6){
			LOG_INF("btc1 irq rx_cnt:%ld",btc.bt1_hci_rx_cnt);
		}
#endif
	}

#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_pending(btc.bt1_log_rx_id)) {
		atomic_inc(&btc.bt1_log_rx_cnt);
		k_sem_give(&btc.hci_rx_sem);
	}
#endif
}
#endif


#ifdef CONFIG_BT_CTRL_TWS
static void btc_tws0_cb(void *context, void *arg)
{
	if (btc.tws0_cb) {
		btc.tws0_cb();
	}

	atomic_set_bit(btc.flags, BT_CPU_TWS0_PENDING);
	tws_tx[0]->pcnt++;
	ipmsg_notify(btc.dev, 0);
}

static void btc_tws1_cb(void *context, void *arg)
{
	if (btc.tws1_cb) {
		btc.tws1_cb();
	}

	atomic_set_bit(btc.flags, BT_CPU_TWS1_PENDING);
	tws_tx[1]->pcnt++;
	ipmsg_notify(btc.dev, 0);
}
#endif

static void set_mac(void)
{
	const uint8_t default_mac[6] ={0xb4, 0xa3,0x12,0xfd,0x4e,0xf4}; //"f44efd12a3b4";
	uint8_t addr[6], mac_str[13];

	if (btc.bt_addr[5] == 0x0){
		memcpy(addr, default_mac, 6);
	}else{
		memcpy(addr, btc.bt_addr, 6);
	}

	bin2hex(addr, 6, mac_str, 13);
    printk("+++++mac:%s++++++++\n", (char *)mac_str);

	btc.msg.type = MSG_BT_INIT;
	btc.msg.data.w[0] = addr[2] << 24 | addr[3] << 16 | addr[4] << 8 | addr[5];
	btc.msg.data.w[1] = addr[0] << 8 | addr[1];

	if (btc.main_btcore == 1)
	{
		rbuf_put_data(btc.bt1_msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
	}else{
		rbuf_put_data(btc.msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
	}

}

#ifdef CONFIG_BT_CTRL_TWS
static struct btc_tws *tws_init(uint32_t *id)
{
	struct btc_tws *tws;
	*id = ipmsg_create(RBUF_RAW, BT_TWS_SIZE);
	if (*id == 0) {
		return NULL;
	}

	rbuf_t *rbuf = RBUF_FR_OF(*id);
	tws = (void *)RBUF_FR_OF(rbuf->buf_off);

	memset(tws, 0, sizeof(struct btc_tws));
	return tws;
}
#endif

static void send_init_msg(void)
{
	set_mac();

#ifdef CONFIG_BT_CTRL_RF_DEBUG
	btc.msg.type = MSG_BT_MDM_RF_DEBUG;
	rbuf_put_data(btc.msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
#endif

	btc.msg.type = MSG_BT_HCI_BUF;
	btc.msg.data.w[0] = btc.hci_rx_id;  /* bt -> main */
	btc.msg.data.w[1] = btc.hci_tx_id;  /* main -> bt */
	btc.msg.data.w[2] = btc.log_rx_id;  /* bt -> main */
	rbuf_put_data(btc.msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));

#ifdef CONFIG_SUPPORT_BT_CPU1
	if (btc.bt1_required){
		btc.msg.type = MSG_BT_HCI_BUF;
		btc.msg.data.w[0] = btc.bt1_hci_rx_id;  /* bt -> main */
		btc.msg.data.w[1] = btc.bt1_hci_tx_id;  /* main -> bt */
		btc.msg.data.w[2] = btc.bt1_log_rx_id;  /* bt -> main */
		rbuf_put_data(btc.bt1_msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
	}
#endif

#ifdef CONFIG_BT_CTRL_TWS
	btc.msg.type = MSG_BT_TWS_INT;
	btc.msg.data.w[0] = btc.tws_rx_id[0];  /* bt -> main */
	btc.msg.data.w[1] = btc.tws_tx_id[0];  /* main -> bt */
	btc.msg.data.w[2] = btc.tws_rx_id[1];
	btc.msg.data.w[3] = btc.tws_tx_id[1];
	rbuf_put_data(btc.msg_tx_id, &btc.msg, sizeof(rbuf_msg_t));
#endif
}

static void init_rbuf(void)
{
	LOG_INF("Bt Core %d, Bt share ram size %d", btc.main_btcore, INTER_RAM_SIZE);

	btc.msg_tx_id = rbuf_msg_create(CPU, BT, RB_MSG_SIZE);
	btc.msg_rx_id = rbuf_msg_create(BT, CPU, RB_MSG_SIZE);
	LOG_INF("msg tx id: %d, msg rx id: %d", btc.msg_tx_id, btc.msg_rx_id);

#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_get_btc_init_param()->btc_debug_log == 2){
		btc.log_rx_id = ipmsg_create(RBUF_RAW, BTC_LOG_SIZE);
		LOG_INF("log id: %d", btc.log_rx_id);
	}
#endif

	btc.hci_rx_id = ipmsg_create(RBUF_RAW, CONFIG_BT_HCI_RX_RBUF_SIZE);
	btc.hci_tx_id = ipmsg_create(RBUF_RAW, CONFIG_BT_HCI_TX_RBUF_SIZE);
	LOG_INF("hci rx id: %d, hci tx id: %d", btc.hci_rx_id, btc.hci_tx_id);

#ifdef CONFIG_BT_CTRL_TWS
	for (uint8_t i = 0; i < 2; i++) {
		tws_rx[i] = tws_init(&btc.tws_rx_id[i]);
		tws_tx[i] = tws_init(&btc.tws_tx_id[i]);
		LOG_INF("tws%d rx id: %d, tx id: %d", i, btc.tws_rx_id[i], btc.tws_tx_id[i]);
	}
#endif

	if (btc.bt1_required == 0)
	{
		goto Exit;
	}

#ifdef CONFIG_SUPPORT_BT_CPU1
	btc.bt1_msg_tx_id = rbuf_msg_create(CPU, BT1, RB_MSG_SIZE);
	btc.bt1_msg_rx_id = rbuf_msg_create(BT1, CPU, RB_MSG_SIZE);
	LOG_INF("bt1 msg tx id: %d, msg rx id: %d", btc.bt1_msg_tx_id, btc.bt1_msg_rx_id);

#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_get_btc_init_param()->btc_debug_log == 2){
		btc.bt1_log_rx_id = ipmsg_create(RBUF_RAW, BTC_LOG_SIZE);
		LOG_INF("bt1 log id: %d", btc.bt1_log_rx_id);
	}
#endif

	btc.bt1_hci_rx_id = ipmsg_create(RBUF_RAW, CONFIG_BT_HCI_RX_RBUF_SIZE);
	btc.bt1_hci_tx_id = ipmsg_create(RBUF_RAW, CONFIG_BT_HCI_TX_RBUF_SIZE);
	LOG_INF("bt1 hci rx id: %d, hci tx id: %d", btc.bt1_hci_rx_id, btc.bt1_hci_tx_id);

	bt2bt_shareram_rbuf = rbuf_pool_alloc(RB_GET_POOL,8192,RBUF_RAW);
	if (bt2bt_shareram_rbuf)
	{
		LOG_INF("bt2bt_shareram_rbuf: 0x%p", bt2bt_shareram_rbuf);
		LOG_INF("buf_off: 0x%08x", bt2bt_shareram_rbuf->buf_off);
		memset((char*)(bt2bt_shareram_rbuf->buf_off + INTER_RAM_ADDR), 0, 8192);//shareram clear 0
		bt2bt_shareram = bt2bt_shareram_rbuf->buf_off +  0x1068000;// add btcore shareram base address
		LOG_INF("bt2bt_shareram: 0x%08x", bt2bt_shareram);
	}

#endif

Exit:
	if (btc.main_btcore)
	{
		btc.main_msg_tx_id = btc.bt1_msg_tx_id;
		btc.main_msg_rx_id = btc.bt1_msg_rx_id;
		btc.main_hci_tx_id = btc.bt1_hci_tx_id;
		btc.main_hci_rx_id = btc.bt1_hci_rx_id;
	}
	else
	{
		btc.main_msg_tx_id = btc.msg_tx_id;
		btc.main_msg_rx_id = btc.msg_rx_id;
		btc.main_hci_tx_id = btc.hci_tx_id;
		btc.main_hci_rx_id = btc.hci_rx_id;
	}

	send_init_msg();
}

int btdrv_set_init_param(btdrv_init_param_t *param)
{
	ipmsg_btc_init_param_t btc_param;

	btc.dev = (struct device *)device_get_binding("BTC");
	if (!btc.dev) {
		LOG_ERR("get device BTC failed");
		return -EINVAL;
	}

	memcpy(btc.bt_addr, param->bt_addr, 6);
	memcpy(&drv_init_param, param, sizeof(btdrv_init_param_t));

#ifdef CONFIG_BT_CTRL_BQB
	extern bool bt_bqb_set_bt_name(char* bt_name);
	bt_bqb_set_bt_name(param->bt_name);
#endif

	btc_param.hosc_capacity = param->hosc_capacity;
	btc_param.set_hosc_cap = param->set_hosc_cap;

	LOG_INF("cap %d", btc_param.hosc_capacity);
#ifdef CONFIG_COMPENSATION_ACTS
	uint32_t cap_value = 0xFF;
    int ret = 0;
	if (!param->set_hosc_cap)
	{
		ret = freq_compensation_get_cap(&cap_value);
		printk("efuse cap valid:%d cap:0x%x\n",ret,cap_value);

		btc_param.hosc_capacity = (cap_value & 0xFF);
		btc_param.set_hosc_cap = 1;
	}
#endif

	btc_param.set_max_rf_power = param->set_max_rf_power;
	btc_param.set_ble_rf_power = param->set_ble_rf_power;
	btc_param.bt_max_rf_tx_power = param->bt_max_rf_tx_power;
	btc_param.ble_rf_tx_power = param->ble_rf_tx_power;
	btc_param.btc_debug_log = param->btc_debug_log;
	btc_param.btc_debug_signal = param->btc_debug_signal;

	btc_param.btc_main_core = param->btc_main_core;
	btc_param.btc0_work_mode = param->btc0_work_mode;
	btc_param.btc1_work_mode = param->btc1_work_mode;

	ipmsg_init_param(btc.dev, &btc_param);

	return 0;
}




static int rf_on(void)
{
	int ret = 0;

#ifdef CONFIG_SOC_SERIES_FALCON
	#ifndef CONFIG_SOC_TESTCHIP
		struct gpio_dt_spec bt0_rf1_gpios = GPIO_DT_SPEC_GET_OR(BTNODE, bt0_rf1_gpios, {});
		struct gpio_dt_spec bt0_rf2_gpios = GPIO_DT_SPEC_GET_OR(BTNODE, bt0_rf2_gpios, {});
		struct gpio_dt_spec bt1_rf1_gpios = GPIO_DT_SPEC_GET_OR(BTNODE, bt1_rf1_gpios, {});
		struct gpio_dt_spec bt1_rf2_gpios = GPIO_DT_SPEC_GET_OR(BTNODE, bt1_rf2_gpios, {});

		/* init bt0 ANT1*/
		if (bt0_rf1_gpios.port != NULL) {
			if (!gpio_is_ready_dt(&bt0_rf1_gpios)) {
				LOG_ERR("GPIO port for bt0_rf1_gpios pin is not ready");
			}
			ret = gpio_pin_configure_dt(&bt0_rf1_gpios, GPIO_OUTPUT);
			if (ret < 0) {
				LOG_ERR("Couldn't configure bt0_rf1_gpios pin; (%d)", ret);
			}

			gpio_pin_set_dt(&bt0_rf1_gpios, 1);
		}

		/* init bt0 ANT2*/
		if (bt0_rf2_gpios.port != NULL) {
			if (!gpio_is_ready_dt(&bt0_rf2_gpios)) {
				LOG_ERR("GPIO port for bt0_rf2_gpios pin is not ready");
			}
			ret = gpio_pin_configure_dt(&bt0_rf2_gpios, GPIO_OUTPUT);
			if (ret < 0) {
				LOG_ERR("Couldn't configure bt0_rf2_gpios pin; (%d)", ret);
			}

			gpio_pin_set_dt(&bt0_rf2_gpios, 1);
		}

		/* init bt1 ANT1*/
		if (bt1_rf1_gpios.port != NULL) {
			if (!gpio_is_ready_dt(&bt1_rf1_gpios)) {
				LOG_ERR("GPIO port for bt1_rf1_gpios pin is not ready");
			}
			ret = gpio_pin_configure_dt(&bt1_rf1_gpios, GPIO_OUTPUT);
			if (ret < 0) {
				LOG_ERR("Couldn't configure bt1_rf1_gpios pin; (%d)", ret);
			}

			gpio_pin_set_dt(&bt1_rf1_gpios, 1);

		}

		/* init bt1 ANT2*/
		if (bt1_rf2_gpios.port != NULL) {
			if (!gpio_is_ready_dt(&bt1_rf2_gpios)) {
				LOG_ERR("GPIO port for bt1_rf2_gpios pin is not ready");
			}
			ret = gpio_pin_configure_dt(&bt1_rf2_gpios, GPIO_OUTPUT);
			if (ret < 0) {
				LOG_ERR("Couldn't configure bt1_rf2_gpios pin; (%d)", ret);
			}

			gpio_pin_set_dt(&bt1_rf2_gpios, 1);

		}
	#endif
#endif
	return ret;
}
int btdrv_init(btdrv_hci_cb_t *cb)
{
	int ret;
	uint8_t irq;

	LOG_INF("bt driver init");
	rf_on();

	/* init dsp bt share ram */
	memset(&btc_prt_mailbox, 0x0, sizeof(btc_prt_mailbox));

	if (atomic_test_bit(btc.flags, BT_CPU_ENABLE)) {
		goto start_cpu;
	}

	if (!cb) {
		return -EINVAL;
	}
	btc.hci_cb = cb;
	btc.bt1_required = 0;

#ifdef CONFIG_SUPPORT_BT_CPU1
	btc.main_btcore = drv_init_param.btc_main_core;
	if (drv_init_param.btc_main_core == 1 || drv_init_param.btc1_work_mode > 0){
		btc.bt1_required = 1;
	}
#else
	btc.main_btcore = 0;
#endif

#ifdef CONFIG_BT_ECC_ACTS
	ret = ecc_init();
	if (ret) {
		LOG_ERR("Ecc init failed");
	}
	k_work_init(&btc_ecc.work, emulate_key);
#endif

	btc.dev = (struct device *)device_get_binding("BTC");
	if (!btc.dev) {
		LOG_ERR("get device BTC failed");
		return -EINVAL;
	}

	irq = IPMSG_BTC_IRQ;
	ipmsg_register_callback(btc.dev, btc_recv_cb, &irq);

#ifdef CONFIG_SUPPORT_BT_CPU1
	irq = IPMSG_BTC1_IRQ;
	ipmsg_register_callback(btc.dev, btc1_recv_cb, &irq);
#endif

#ifdef CONFIG_BT_CTRL_TWS
	irq = IPMSG_TWS0_IRQ;
	ipmsg_register_callback(btc.dev, btc_tws0_cb, &irq);
	irq = IPMSG_TWS1_IRQ;
	ipmsg_register_callback(btc.dev, btc_tws1_cb, &irq);
#endif

#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_get_btc_init_param()->btc_debug_log == 2){
		irq = IPMSG_REG_PW_CTRL;
		ipmsg_register_callback(btc.dev, (ipmsg_callback_t)btc_pm_ctrl_cb, &irq);
	}
#endif

	init_rbuf();

#if CONFIG_HCI_RX_THREAD
	/* Start RX thread */
	k_thread_create(&rx_thread_data, rx_thread_stack,
			K_THREAD_STACK_SIZEOF(rx_thread_stack),
			rx_thread, NULL, NULL, NULL,
			K_PRIO_COOP(CONFIG_BT_HCI_RX_PRIO),
			0, K_NO_WAIT);
	k_thread_name_set(&rx_thread_data, "BT HCI RX");
#endif

	atomic_set_bit(btc.flags, BT_CPU_ENABLE);

start_cpu:
	if (atomic_test_bit(btc.flags, BT_CPU_READY)) {
		return 0;
	}

	ret = ipmsg_load(btc.dev, (void *)BTC_BIN_ADDR, BTC_BIN_SIZE);
	if (ret) {
		LOG_ERR("load bt bin failed");
		return -EINVAL;
	}

	/* Start BT CPU */
	ret = ipmsg_start(btc.dev, NULL, NULL);
	if (ret) {
		LOG_ERR("start bt cpu failed");
		return -EINVAL;
	}


	/* BT CPU will let us know when it's ready */
	LOG_INF("wait bt cpu ready...");
	k_sem_take(&btc.ready_sem, K_FOREVER);
	LOG_INF("bt cpu ready");

#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_get_btc_init_param()->btc_debug_log == 2){
		bt_log_controler(true);
	}
#endif

#ifdef CONFIG_BOARD_FALCON_FPGA_WHOLESYSTEM
	extern void tws_irq_test(void);

	tws_irq_test();
#endif

#ifdef CONFIG_BT_DRV_MANAGER
	bt_drv_manager_start();
#endif

	return 0;
}

int btdrv_exit(void)
{
	if (!atomic_test_bit(btc.flags, BT_CPU_ENABLE)) {
		return -ENODEV;
	}
	LOG_INF("[btdrv_exit]enter");

#ifdef CONFIG_BT_DRV_MANAGER
	bt_drv_manager_stop();
#endif

	atomic_set_bit(btc.flags, BT_RX_THREAD_EXIT);
	k_sem_give(&btc.hci_rx_sem);

	while (atomic_test_bit(btc.flags, BT_RX_THREAD_EXIT)) {
		LOG_INF("btc.flags:0x%lx", btc.flags[0]);
		k_sleep(K_MSEC(10));
	}

	LOG_INF("exit rx thread success");

#ifdef CONFIG_BT_ECC_ACTS
	k_work_cancel(&btc_ecc.work);
#endif

	ipmsg_stop(btc.dev);
	btc.hci_cb = NULL;
#ifdef CONFIG_BT_CTRL_TWS
	btc.tws0_cb = NULL;
	btc.tws1_cb = NULL;
#endif

	// destroy default message queue
	rbuf_msg_destroy(CPU, BT);
	rbuf_msg_destroy(BT, CPU);

	ipmsg_destroy(btc.hci_rx_id);
	ipmsg_destroy(btc.hci_tx_id);


#ifdef CONFIG_BT_CTRL_LOG
	if (ipmsg_get_btc_init_param()->btc_debug_log == 2){
		ipmsg_destroy(btc.log_rx_id);
	}
#endif

#ifdef CONFIG_SUPPORT_BT_CPU1
	if (btc.bt1_required == 1){
		// destroy default message queue
		rbuf_msg_destroy(CPU, BT1);
		rbuf_msg_destroy(BT1, CPU);

		ipmsg_destroy(btc.bt1_hci_rx_id);
		ipmsg_destroy(btc.bt1_hci_tx_id);
		ipmsg_destroy(btc.bt1_log_rx_id);
		if (bt2bt_shareram_rbuf){
			rbuf_pool_free(bt2bt_shareram_rbuf);
		}
	}
#endif

#ifdef CONFIG_BT_CTRL_TWS
	for (uint8_t i = 0; i < 2; i++) {
		ipmsg_destroy(btc.tws_rx_id[i]);
		ipmsg_destroy(btc.tws_tx_id[i]);
	}
#endif

	atomic_clear(btc.flags);
	LOG_INF("[btdrv_exit]exit");

	return 0;
}

int btdrv_reset(void)
{
	/* Reset BT CPU */
	atomic_clear_bit(btc.flags, BT_CPU_READY);

	ipmsg_stop(btc.dev);

	send_init_msg();

	return btdrv_init(NULL);
}

#ifdef CONFIG_BT_CTRL_TWS
int btdrv_tws_irq_enable(uint8_t index)
{
	if (index > BT_TWS_1) {
		return -EINVAL;
	}

	if (!atomic_test_bit(btc.flags, BT_CPU_ENABLE)) {
		return -ENOENT;
	}

	ipmsg_tws_irq_enable(btc.dev, index + 1);
	return 0;
}

int btdrv_tws_irq_disable(uint8_t index)
{
	if (index > BT_TWS_1) {
		return -EINVAL;
	}

	if (!atomic_test_bit(btc.flags, BT_CPU_ENABLE)) {
		return -ENOENT;
	}

	ipmsg_tws_irq_disable(btc.dev, index + 1);
	return 0;
}

int btdrv_tws_irq_cb_set(uint8_t index, btdrv_tws_cb_t cb)
{
	if (index > BT_TWS_1) {
		return -EINVAL;
	}

	if (!atomic_test_bit(btc.flags, BT_CPU_ENABLE)) {
		return -ENOENT;
	}

	if (index == BT_TWS_0) {
		btc.tws0_cb = cb;
	} else if (index == BT_TWS_1) {
		btc.tws1_cb = cb;
	}

	return 0;
}

int btdrv_tws_set_mode(uint8_t index, uint8_t mode)
{
	if (index > BT_TWS_1) {
		return -EINVAL;
	}

	tws_tx[index]->mode = mode;
	return 0;
}

int btdrv_tws_data_read(uint8_t index, uint8_t *buf)
{
#if CFG_USE_TWS_SHARERAM_PKT
	if ((tws_rx[index]->wcnt - tws_rx[index]->rcnt) == 0) {
		return -ENODATA;
	}

	memcpy(buf, tws_rx[index]->data, tws_rx[index]->data_len);
	tws_rx[index]->rcnt++;

	return tws_rx[index]->data_len;
#else
	return 0;
#endif
}

int btdrv_tws_data_write(uint8_t index, uint8_t *data, uint16_t len)
{
#if CFG_USE_TWS_SHARERAM_PKT
	if (!data || !len) {
		return -EINVAL;
	}

	if ((tws_tx[index]->wcnt - tws_tx[index]->rcnt) >= 1) {
		return -ENOBUFS;
	}

	memcpy(tws_tx[index]->data, data, len);
	tws_tx[index]->wcnt++;

	return len;
#else
	return 0;
#endif
}
#endif

#ifdef CONFIG_BOARD_FALCON_FPGA_WHOLESYSTEM
static void _bt_tws0_isr(void)
{
	printk("tws0 isr os %d\n", k_uptime_get_32());
}

static void _bt_tws1_isr(void)
{
	printk("tws1 isr os %d\n", k_uptime_get_32());
}


void tws_irq_test(void)
{
	LOG_INF("tws_irq_test");

	btdrv_tws_irq_cb_set(BT_TWS_0, _bt_tws0_isr);
	btdrv_tws_irq_enable(BT_TWS_0);

	btdrv_tws_irq_cb_set(BT_TWS_1, _bt_tws1_isr);
	btdrv_tws_irq_enable(BT_TWS_1);

}
#endif


int btdrv_fcc_init(void)
{
	int ret;

	LOG_INF("bt fcc driver init");
	rf_on();

	btc.dev = (struct device *)device_get_binding("BTC");
	if (!btc.dev) {
		LOG_ERR("get device BTC failed");
		return -EINVAL;
	}

	ret = ipmsg_load(btc.dev, (void *)BTC_BIN_ADDR, BTC_BIN_SIZE);
	if (ret) {
		LOG_ERR("load bt bin failed");
		return -EINVAL;
	}

	/* Start BT CPU */
	ret = ipmsg_start(btc.dev, NULL, NULL);
	if (ret) {
		LOG_ERR("start bt cpu failed");
		return -EINVAL;
	}

#if defined(CONFIG_BT_FCC_TEST)

#ifdef CONFIG_SOC_SERIES_FALCON
	/* Start FCC thread */
	k_thread_create(&rx_thread_data, rx_thread_stack,
			K_THREAD_STACK_SIZEOF(rx_thread_stack),
			btdrv_run_fcc, NULL, NULL, NULL,
			K_PRIO_COOP(CONFIG_BT_HCI_RX_PRIO),
			0, K_NO_WAIT);
	k_thread_name_set(&rx_thread_data, "BT FCC TEST");
#else
	btdrv_run_fcc(NULL,NULL,NULL);
#endif

#endif
	return 0;
}

int btdrv_fcc_exit(void)
{
	ipmsg_stop(btc.dev);
	return 0;
}
