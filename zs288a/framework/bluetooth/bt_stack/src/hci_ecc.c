/**
 * @file hci_ecc.c
 * HCI ECC emulation
 */

/*
 * Copyright (c) 2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bt_os.h"
#include "bt_debug.h"
#include "bt_bytes.h"

#include <hci_driver.h>

#include <tinycrypt/constants.h>
#include <tinycrypt/utils.h>
#include <tinycrypt/ecc.h>
#include <tinycrypt/ecc_dh.h>

#include <acts_bluetooth/bluetooth.h>
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/hci.h>

#include "hci_ecc.h"
#include "hci_core.h"

#define ECC_THREAD_STACK_SIZE  (CONFIG_BT_HCI_ECC_STACK_SIZE + 228)  /*it will use the part of stack for thread context*/

#define HCI_ECC_DYNAMIC_THREAD		1

#if	HCI_ECC_DYNAMIC_THREAD
#include "common_internal.h"
#define ECC_NAME_PUBLIC_KEY "PUBLIC_KEY"
#define ECC_NAME_DH_KEY "DH_KEY"

enum {
	ECC_PUBLIC_KEY = 0,
	ECC_DH_KEY,
	ECC_NUM,
};

static uint8_t *ecc_thread_stack[ECC_NUM];
static bt_thread_handle_t thread_handles[ECC_NUM];
static int ecc_start_thread(uint8_t ecc_thread_type);
#else
static bt_thread_handle_t ecc_thread_handle = 0;
static char __aligned(BT_ARCH_STACK_PTR_ALIGN) ecc_thread_stack[ECC_THREAD_STACK_SIZE] = {0};
#endif

/* based on Core Specification 4.2 Vol 3. Part H 2.3.5.6.1 */
static const uint8_t debug_private_key_be[32] = {
	0x3f, 0x49, 0xf6, 0xd4, 0xa3, 0xc5, 0x5f, 0x38,
	0x74, 0xc9, 0xb3, 0xe3, 0xd2, 0x10, 0x3f, 0x50,
	0x4a, 0xff, 0x60, 0x7b, 0xeb, 0x40, 0xb7, 0x99,
	0x58, 0x99, 0xb8, 0xa6, 0xcd, 0x3c, 0x1a, 0xbd,
};

#if defined(CONFIG_BT_USE_DEBUG_KEYS)
static const uint8_t debug_public_key[64] = {
	0xe6, 0x9d, 0x35, 0x0e, 0x48, 0x01, 0x03, 0xcc, 0xdb, 0xfd, 0xf4, 0xac,
	0x11, 0x91, 0xf4, 0xef, 0xb9, 0xa5, 0xf9, 0xe9, 0xa7, 0x83, 0x2c, 0x5e,
	0x2c, 0xbe, 0x97, 0xf2, 0xd2, 0x03, 0xb0, 0x20, 0x8b, 0xd2, 0x89, 0x15,
	0xd0, 0x8e, 0x1c, 0x74, 0x24, 0x30, 0xed, 0x8f, 0xc2, 0x45, 0x63, 0x76,
	0x5c, 0x15, 0x52, 0x5a, 0xbf, 0x9a, 0x32, 0x63, 0x6d, 0xeb, 0x2a, 0x65,
	0x49, 0x9c, 0x80, 0xdc
};
#endif

enum {
	PENDING_PUB_KEY,
	PENDING_DHKEY,
	PENDING_EXIT,
	ECC_DEINIT,
	/* Total number of flags - must be at the end of the enum */
	NUM_FLAGS,
};

static uint32_t flags;

#if	HCI_ECC_DYNAMIC_THREAD
static void hci_ecc_public_key_finish_work(bt_work_handle_t work);
static bt_work_handle_t ecc_pub_key_finish_work;
static void hci_ecc_dh_key_finish_work(bt_work_handle_t work);
static bt_work_handle_t ecc_dh_key_finish_work;

#else
static bt_sem_handle_t cmd_sem;
#endif

static struct {
	uint8_t private_key_be[32];

	union {
		uint8_t public_key_be[64];
		uint8_t dhkey_be[32];
	};
} ecc;

static void send_cmd_status(uint16_t opcode, uint8_t status)
{
	struct bt_hci_evt_cmd_status *evt;
	struct bt_hci_evt_hdr *hdr;
	struct net_buf *buf;

	BT_LOG_DBG("opcode %x status %x", opcode, status);

	buf = bt_buf_get_evt(BT_HCI_EVT_CMD_STATUS, false, BT_OS_FOREVER);
	bt_buf_set_type(buf, BT_BUF_EVT);

	hdr = net_buf_add(buf, sizeof(*hdr));
	hdr->evt = BT_HCI_EVT_CMD_STATUS;
	hdr->len = sizeof(*evt);

	evt = net_buf_add(buf, sizeof(*evt));
	evt->ncmd = 1U;
	evt->opcode = bt_bytes_cpu_to_le16(opcode);
	evt->status = status;

	if (BT_IS_ENABLED(CONFIG_BT_RECV_IS_RX_THREAD)) {
		bt_recv_prio(buf);
	} else {
		bt_recv(buf);
	}
}

static uint8_t generate_keys(void)
{
#if !defined(CONFIG_BT_USE_DEBUG_KEYS)
	do {
		int rc;

		rc = uECC_make_key(ecc.public_key_be, ecc.private_key_be,
				   &curve_secp256r1);
		if (rc == TC_CRYPTO_FAIL) {
			BT_LOG_ERR("Failed to create ECC public/private pair");
			return BT_HCI_ERR_UNSPECIFIED;
		}

	/* make sure generated key isn't debug key */
	} while (bt_mem_cmp(ecc.private_key_be, debug_private_key_be, 32) == 0);
#else
	bt_bytes_memcpy_swap(ecc.public_key_be, debug_public_key, 32);
	bt_bytes_memcpy_swap(&ecc.public_key_be[32], &debug_public_key[32], 32);
	bt_mem_cpy(ecc.private_key_be, debug_private_key_be, 32);
#endif
	return 0;
}

static void emulate_le_p256_public_key_cmd(void)
{
	struct bt_hci_evt_le_p256_public_key_complete *evt;
	struct bt_hci_evt_le_meta_event *meta;
	struct bt_hci_evt_hdr *hdr;
	struct net_buf *buf;
	uint8_t status;

	BT_LOG_DBG("");

	status = generate_keys();

	buf = bt_buf_get_rx(BT_BUF_EVT, BT_OS_FOREVER);

	hdr = net_buf_add(buf, sizeof(*hdr));
	hdr->evt = BT_HCI_EVT_LE_META_EVENT;
	hdr->len = sizeof(*meta) + sizeof(*evt);

	meta = net_buf_add(buf, sizeof(*meta));
	meta->subevent = BT_HCI_EVT_LE_P256_PUBLIC_KEY_COMPLETE;

	evt = net_buf_add(buf, sizeof(*evt));
	evt->status = status;

	if (status) {
		(void)bt_mem_set(evt->key, 0, sizeof(evt->key));
	} else {
		/* Convert X and Y coordinates from big-endian (provided
		 * by crypto API) to little endian HCI.
		 */
		bt_bytes_memcpy_swap(evt->key, ecc.public_key_be, 32);
		bt_bytes_memcpy_swap(&evt->key[32], &ecc.public_key_be[32], 32);
	}

	bt_flag_clean_bit(&flags, PENDING_PUB_KEY);

	bt_recv(buf);
}

static void emulate_le_generate_dhkey(void)
{
	struct bt_hci_evt_le_generate_dhkey_complete *evt;
	struct bt_hci_evt_le_meta_event *meta;
	struct bt_hci_evt_hdr *hdr;
	struct net_buf *buf;
	int ret;

	ret = uECC_valid_public_key(ecc.public_key_be, &curve_secp256r1);
	if (ret < 0) {
		BT_LOG_ERR("public key is not valid (ret %d)", ret);
		ret = TC_CRYPTO_FAIL;
	} else {
		ret = uECC_shared_secret(ecc.public_key_be, ecc.private_key_be,
					 ecc.dhkey_be, &curve_secp256r1);
	}

	buf = bt_buf_get_rx(BT_BUF_EVT, BT_OS_FOREVER);

	hdr = net_buf_add(buf, sizeof(*hdr));
	hdr->evt = BT_HCI_EVT_LE_META_EVENT;
	hdr->len = sizeof(*meta) + sizeof(*evt);

	meta = net_buf_add(buf, sizeof(*meta));
	meta->subevent = BT_HCI_EVT_LE_GENERATE_DHKEY_COMPLETE;

	evt = net_buf_add(buf, sizeof(*evt));

	if (ret == TC_CRYPTO_FAIL) {
		evt->status = BT_HCI_ERR_UNSPECIFIED;
		(void)bt_mem_set(evt->dhkey, 0xff, sizeof(evt->dhkey));
	} else {
		evt->status = 0U;
		/* Convert from big-endian (provided by crypto API) to
		 * little-endian HCI.
		 */
		bt_bytes_memcpy_swap(evt->dhkey, ecc.dhkey_be, sizeof(ecc.dhkey_be));
	}

	bt_flag_clean_bit(&flags, PENDING_DHKEY);

	bt_recv(buf);
}

#if (HCI_ECC_DYNAMIC_THREAD == 0)
static void ecc_thread(void *p1)
{
	while (true) {
		bt_os_sem_take_forever(cmd_sem);

		if (bt_flag_is_set_bit(flags, PENDING_EXIT)) {
			bt_flag_clean_bit(&flags, PENDING_EXIT);
			return;
		} else if (bt_flag_is_set_bit(flags, PENDING_PUB_KEY)) {
			emulate_le_p256_public_key_cmd();
		} else if (bt_flag_is_set_bit(flags, PENDING_DHKEY)) {
			emulate_le_generate_dhkey();
		} else {
			BT_ASSERT_MSG(0, "Unhandled ECC command");
		}
	}
}
#endif

static void clear_ecc_events(struct net_buf *buf)
{
	struct bt_hci_cp_le_set_event_mask *cmd;

	cmd = (void *)(buf->data + sizeof(struct bt_hci_cmd_hdr));

	/*
	 * don't enable controller ECC events as those will be generated from
	 * emulation code
	 */
	cmd->events[0] &= ~0x80; /* LE Read Local P-256 PKey Compl */
	cmd->events[1] &= ~0x01; /* LE Generate DHKey Compl Event */
}

static void le_gen_dhkey(struct net_buf *buf)
{
	struct bt_hci_cp_le_generate_dhkey *cmd;
	uint8_t status;

	if (bt_flag_is_set_bit(flags, PENDING_PUB_KEY)) {
		status = BT_HCI_ERR_CMD_DISALLOWED;
		goto send_status;
	}

	if (buf->len < sizeof(struct bt_hci_cp_le_generate_dhkey)) {
		status = BT_HCI_ERR_INVALID_PARAM;
		goto send_status;
	}

	if (bt_flag_test_and_set_bit(&flags, PENDING_DHKEY)) {
		status = BT_HCI_ERR_CMD_DISALLOWED;
		goto send_status;
	}

#if	HCI_ECC_DYNAMIC_THREAD
	if (ecc_start_thread(ECC_DH_KEY)) {
		bt_flag_clean_bit(&flags, PENDING_DHKEY);
		status = BT_HCI_ERR_CMD_DISALLOWED;
		goto send_status;
	}
#endif

	cmd = (void *)buf->data;
	/* Convert X and Y coordinates from little-endian HCI to
	 * big-endian (expected by the crypto API).
	 */
	bt_bytes_memcpy_swap(ecc.public_key_be, cmd->key, 32);
	bt_bytes_memcpy_swap(&ecc.public_key_be[32], &cmd->key[32], 32);
#if	(HCI_ECC_DYNAMIC_THREAD == 0)
	bt_os_sem_give(cmd_sem);
#endif
	status = BT_HCI_ERR_SUCCESS;

send_status:
	net_buf_unref(buf);
	send_cmd_status(BT_HCI_OP_LE_GENERATE_DHKEY, status);
}

static void le_p256_pub_key(struct net_buf *buf)
{
	uint8_t status;

	net_buf_unref(buf);

	if (bt_flag_is_set_bit(flags, PENDING_DHKEY)) {
		status = BT_HCI_ERR_CMD_DISALLOWED;
	} else if (bt_flag_test_and_set_bit(&flags, PENDING_PUB_KEY)) {
		status = BT_HCI_ERR_CMD_DISALLOWED;
	} else {
#if	HCI_ECC_DYNAMIC_THREAD
		if (ecc_start_thread(ECC_PUBLIC_KEY)) {
			bt_flag_clean_bit(&flags, PENDING_PUB_KEY);
			status = BT_HCI_ERR_CMD_DISALLOWED;
		} else {
			status = BT_HCI_ERR_SUCCESS;
		}
#else
		bt_os_sem_give(cmd_sem);
		status = BT_HCI_ERR_SUCCESS;
#endif
	}

	send_cmd_status(BT_HCI_OP_LE_P256_PUBLIC_KEY, status);
}

int bt_hci_ecc_send(struct net_buf *buf)
{
	if (bt_buf_get_type(buf) == BT_BUF_CMD) {
		struct bt_hci_cmd_hdr *chdr = (void *)buf->data;

		switch (bt_bytes_le16_to_cpu(chdr->opcode)) {
		case BT_HCI_OP_LE_P256_PUBLIC_KEY:
			net_buf_pull(buf, sizeof(*chdr));
			le_p256_pub_key(buf);
			return 0;
		case BT_HCI_OP_LE_GENERATE_DHKEY:
			net_buf_pull(buf, sizeof(*chdr));
			le_gen_dhkey(buf);
			return 0;
		case BT_HCI_OP_LE_SET_EVENT_MASK:
			clear_ecc_events(buf);
			break;
		default:
			break;
		}
	}

	hci_data_log_debug(true, buf);
	return bt_dev.drv->send(buf);
}

#if 0
int default_CSPRNG(uint8_t *dst, unsigned int len)
{
	return !bt_rand(dst, len);
}
#endif

void bt_hci_ecc_init(void)
{
#if	HCI_ECC_DYNAMIC_THREAD
	bt_flag_clean_bit(&flags, ECC_DEINIT);
#else
	ecc_thread_handle = bt_os_thread_create("BT ECC", ecc_thread_stack, ECC_THREAD_STACK_SIZE, ecc_thread, NULL, 10);
	cmd_sem = bt_os_sem_create(0, 1);
#endif
}

/* Actions add start */

#if	HCI_ECC_DYNAMIC_THREAD
static void hci_ecc_public_key_finish_work(bt_work_handle_t work)
{
	if (ecc_thread_stack[ECC_PUBLIC_KEY]) {
        bt_mem_free(ecc_thread_stack[ECC_PUBLIC_KEY]);
        ecc_thread_stack[ECC_PUBLIC_KEY] = NULL;
		bt_os_thread_delete(thread_handles[ECC_PUBLIC_KEY]);
	}

	if (!ecc_thread_stack[ECC_DH_KEY]
		&& !ecc_thread_stack[ECC_PUBLIC_KEY]) {
		bt_flag_clean_bit(&flags, PENDING_EXIT);
	}

	BT_ASSERT(work == ecc_pub_key_finish_work);
	bt_os_work_delete(work);
	ecc_pub_key_finish_work = 0;
}

static void hci_ecc_dh_key_finish_work(bt_work_handle_t work)
{
	if (ecc_thread_stack[ECC_DH_KEY]) {
		bt_mem_free(ecc_thread_stack[ECC_DH_KEY]);
		ecc_thread_stack[ECC_DH_KEY] = NULL;
		bt_os_thread_delete(thread_handles[ECC_DH_KEY]);
	}

	if (!ecc_thread_stack[ECC_DH_KEY]
		&& !ecc_thread_stack[ECC_PUBLIC_KEY]) {
		bt_flag_clean_bit(&flags, PENDING_EXIT);
	}

	BT_ASSERT(work == ecc_dh_key_finish_work);
	bt_os_work_delete(work);
	ecc_dh_key_finish_work = 0;
}

static void ecc_thread(void *p1)
{
	if (bt_flag_is_set_bit(flags, PENDING_PUB_KEY)) {
		emulate_le_p256_public_key_cmd();
		bt_flag_clean_bit(&flags, PENDING_PUB_KEY);
		bt_os_thread_set_negative_prio();
		bt_os_work_submit(ecc_pub_key_finish_work);

	} else if (bt_flag_is_set_bit(flags, PENDING_DHKEY)) {
		emulate_le_generate_dhkey();
		bt_flag_clean_bit(&flags, PENDING_DHKEY);
		bt_os_thread_set_negative_prio();
		bt_os_work_submit(ecc_dh_key_finish_work);

	} else {
		BT_ASSERT_MSG(0, "Unhandled ECC command");
	}
}

static int ecc_start_thread(uint8_t ecc_thread_type)
{
	char *name = ECC_NAME_PUBLIC_KEY;
	if (bt_flag_is_set_bit(flags, ECC_DEINIT)) {
		return -EIO;
	}

	if (ecc_thread_type >= ECC_NUM
		|| ecc_thread_stack[ecc_thread_type]) {
		return -EIO;
	}

	ecc_thread_stack[ecc_thread_type] = bt_mem_malloc(ECC_THREAD_STACK_SIZE);
	if (!ecc_thread_stack[ecc_thread_type]) {
		return -ENOMEM;
	}

	if (ecc_thread_type == ECC_DH_KEY) {
		name = ECC_NAME_DH_KEY;
		ecc_dh_key_finish_work = bt_os_work_create(hci_ecc_dh_key_finish_work);
	} else {
		ecc_pub_key_finish_work = bt_os_work_create(hci_ecc_public_key_finish_work);
	}

	bt_flag_set_bit(&flags, PENDING_EXIT);
	thread_handles[ecc_thread_type] = bt_os_thread_create(name, ecc_thread_stack[ecc_thread_type], ECC_THREAD_STACK_SIZE, ecc_thread, NULL, 10);

	return 0;
}
#endif

void bt_hci_ecc_deinit(void)
{
#if	HCI_ECC_DYNAMIC_THREAD
	bt_flag_set_bit(&flags, ECC_DEINIT);
#else
	bt_flag_set_bit(&flags, PENDING_EXIT);
	bt_os_sem_give(cmd_sem);

#endif

	while (bt_flag_is_set_bit(flags, PENDING_EXIT)) {
		bt_os_thread_sleep(50);
	}
}

/* Actions add end */
