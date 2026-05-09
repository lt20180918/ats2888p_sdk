/** @file common_internel.c
 * @brief Bluetooth common internel used.
 *
 * Copyright (c) 2019 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "bt_types.h"
#include "bt_memory.h"
#include "bt_debug.h"

#include <acts_bluetooth/bluetooth.h>
#include <acts_bluetooth/conn.h>
#include <acts_bluetooth/hfp_hf.h>
#include <acts_bluetooth/l2cap.h>
#include <acts_bluetooth/a2dp.h>
#include <acts_bluetooth/avrcp_cttg.h>

#include "hci_core.h"
#include "conn_internal.h"
#include "l2cap_internal.h"
#include "rfcomm_internal.h"
#include "hfp_internal.h"
#include "avdtp_internal.h"
#include "a2dp_internal.h"
#include "avrcp_internal.h"
#include "hid_internal.h"
#include "keys.h"
#include "att_internal.h"
#include "spp_internal.h"
#include "common_internal.h"

/* For controler acl tx
 * must large than(le acl data pkts + br acl data pkts)
 */
#define BT_ACL_TX_MAX		CONFIG_BT_CONN_TX_MAX
#define BT_BR_SIG_COUNT		(CONFIG_BT_MAX_BR_CONN*2)
#define BT_BR_RESERVE_PKT	3		/* Avoid send data used all pkts */
#define BT_LE_RESERVE_PKT	1		/* Avoid send data used all pkts */

#ifdef CONFIG_BT_STATIC_RANDOM_ADDR
#define CFG_LE_ADDR_TYPE		BT_ADDR_LE_RANDOM		/* Static random address */
#elif defined(CONFIG_BT_PRIVACY)
#define CFG_LE_ADDR_TYPE		BT_ADDR_LE_PUBLIC_ID	/* rpa */
#else
#define CFG_LE_ADDR_TYPE		BT_ADDR_LE_PUBLIC		/* Public address */
#endif

/* rfcomm */
#if defined(CONFIG_BT_HCI_ACL_FLOW_CONTROL)
#define RFCOMM_MAX_CREDITS_BUF         (CONFIG_BT_ACL_RX_COUNT - 1)
#else
#define RFCOMM_MAX_CREDITS_BUF         (CONFIG_BT_RX_BUF_COUNT - 1)
#endif

#if (RFCOMM_MAX_CREDITS_BUF > 7)
#define RFCOMM_MAX_CREDITS			7
#else
#define RFCOMM_MAX_CREDITS			RFCOMM_MAX_CREDITS_BUF
#endif

#define BT_ENABLE_AUTH_NO_BONDING		1
#define LE_DEFAULT_STAIC_RANDOM_ADDR	1

#ifdef CONFIG_BT_PTS_TEST
#define BT_PTS_TEST_MODE		1
#else
#define BT_PTS_TEST_MODE		0
#endif

#if (CONFIG_SYS_LOG_DEFAULT_LEVEL >= 3)
#define BT_STACK_DEBUG_LOG		1
#else
#define BT_STACK_DEBUG_LOG		0
#endif

#ifdef CONFIG_BT_RFCOMM
#define BT_RFCOMM_L2CAP_MTU		CONFIG_BT_RFCOMM_L2CAP_MTU
#else
#define BT_RFCOMM_L2CAP_MTU		650		/* Just for compile */
#endif

#define L2CAP_BR_MIN_MTU	48

/* hfp */
#define HFP_POOL_COUNT		(CONFIG_BT_MAX_BR_CONN*2)
#define SDP_CLIENT_DISCOVER_USER_BUF_LEN		256

#ifndef CONFIG_BT_STACK_BQB_TEST
#define BT_SUPPORT_LINKKEY_MISS_REJECT_CONN  1
#else
#define BT_SUPPORT_LINKKEY_MISS_REJECT_CONN  0
#endif

/* Bt rx/tx data pool size */
#define BT_DATA_POOL_RX_SIZE		(4*1024)		/* TODO: Better  calculate by CONFIG */
#define BT_DATA_POOL_TX_SIZE		(4*1024)		/* TODO: Better  calculate by CONFIG */

static const struct bt_inner_const_t bt_inner_const_v = {
	.max_conn = CONFIG_BT_MAX_CONN,
	.br_max_conn = CONFIG_BT_MAX_BR_CONN,
	.le_max_paired = (CONFIG_BT_MAX_PAIRED - CONFIG_BT_MAX_BR_PAIRED),
	.br_max_paired = CONFIG_BT_MAX_BR_PAIRED,
	.br_reserve_pkts = BT_BR_RESERVE_PKT,
	.le_reserve_pkts = BT_LE_RESERVE_PKT,
	.acl_tx_max = BT_ACL_TX_MAX,
	.rfcomm_max_credits = RFCOMM_MAX_CREDITS,
	.enable_auth_no_bonding = BT_ENABLE_AUTH_NO_BONDING,
	.pts_test_mode = BT_PTS_TEST_MODE,
	.debug_log = BT_STACK_DEBUG_LOG,
	.le_addr_type = CFG_LE_ADDR_TYPE,
	.l2cap_tx_mtu = CONFIG_BT_L2CAP_TX_MTU,
	.rfcomm_l2cap_mtu = BT_RFCOMM_L2CAP_MTU,
	.avdtp_rx_mtu = BT_AVDTP_MAX_MTU,
	.br_max_mtu_a2dp = L2CAP_BR_MAX_MTU_A2DP,
	.ag_features = BT_HFP_AG_SUPPORTED_FEATURES,
};

static struct bt_inner_variate_t bt_inner_variate_v = {
	.link_miss_reject_conn = BT_SUPPORT_LINKKEY_MISS_REJECT_CONN,
	.max_pair_list_num = 8,

	.hfp_codec = HFP_HF_CODEC_MASK_CVSD,
	.hf_features = BT_HFP_HF_SUPPORTED_FEATURES,
	.br_support_capable = BT_SUPPORT_CAPABLE,
};

const struct bt_inner_value_t bt_inner_value = {
	.const_t = &bt_inner_const_v,
	.variate_t = &bt_inner_variate_v,
};

struct net_buf_pool* br_sig_pool;
struct net_buf_pool* hfp_pool;
struct net_buf_pool* sdp_client_discover_pool;

BT_BUF_POOL_ALLOC_DATA_DEFINE(host_rx_pool, BT_DATA_POOL_RX_SIZE);
BT_BUF_POOL_ALLOC_DATA_DEFINE(host_tx_pool, BT_DATA_POOL_TX_SIZE);

/* L2cap br */
struct bt_l2cap_br bt_l2cap_br_pool[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;
struct bt_keys_link_key br_key_pool[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;

/* conn */
struct bt_conn acl_conns[CONFIG_BT_MAX_CONN] __IN_BT_STACK_SECTION;
struct bt_conn acl_le_adv_conn __IN_BT_STACK_SECTION;
/* CONFIG_BT_MAX_SCO_CONN == CONFIG_BT_MAX_BR_CONN */
struct bt_conn sco_conns[CONFIG_BT_MAX_BR_PAIRED] __IN_BT_STACK_SECTION;

/* hfp, Wait todo: Can use union to manager  hfp_hf_connection and hfp_ag_connection, for reduce memory */
struct bt_hfp_hf hfp_hf_connection[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;
struct bt_hfp_ag hfp_ag_connection[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;

/* a2dp */
struct bt_avdtp_conn avdtp_conn[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;

/* avrcp */
struct bt_avrcp avrcp_connection[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;

/* rfcomm */
struct bt_rfcomm_session bt_rfcomm_connection[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;

/* hid */
struct bt_hid_conn hid_conn[CONFIG_BT_MAX_BR_PAIRED] __IN_BT_STACK_SECTION;

/* SPP */
struct bt_spp_server spp_server[CONFIG_BT_MAX_SPP_CHANNEL] __IN_BT_STACK_SECTION;


extern struct net_buf_pool* prep_pool;
extern struct net_buf_pool* hci_rx_pool;
extern struct net_buf_pool* num_complete_pool;
extern struct net_buf_pool* discardable_pool;
extern struct net_buf_pool* acl_in_pool;
extern struct net_buf_pool* acl_tx_pool;
extern struct net_buf_pool* frag_pool;
extern struct net_buf_pool* disc_pool;
extern struct net_buf_pool* hci_cmd_pool;
extern struct net_buf_pool* sdp_pool;

void bt_internal_pool_init(void)
{
	BT_LOG_INF("bt_internal_pool_init conn struct initial");

	bt_mem_set(bt_l2cap_br_pool, 0, sizeof(struct bt_l2cap_br)*CONFIG_BT_MAX_BR_CONN);
	bt_mem_set(br_key_pool, 0, sizeof(struct bt_keys_link_key)*CONFIG_BT_MAX_BR_CONN);
	bt_mem_set(acl_conns, 0, sizeof(struct bt_conn)*CONFIG_BT_MAX_CONN);
	
	bt_mem_set(sco_conns, 0, sizeof(struct bt_conn)*CONFIG_BT_MAX_BR_PAIRED);
	
	bt_mem_set(hfp_hf_connection, 0, sizeof(struct bt_hfp_hf)*CONFIG_BT_MAX_BR_CONN);
	bt_mem_set(hfp_ag_connection, 0, sizeof(struct bt_hfp_ag)*CONFIG_BT_MAX_BR_CONN);
	
	bt_mem_set(avdtp_conn, 0, sizeof(struct bt_avdtp_conn)*CONFIG_BT_MAX_BR_CONN);
	bt_mem_set(avrcp_connection, 0, sizeof(struct bt_avrcp)*CONFIG_BT_MAX_BR_CONN);
	bt_mem_set(bt_rfcomm_connection, 0, sizeof(struct bt_rfcomm_session)*CONFIG_BT_MAX_BR_CONN);
	bt_mem_set(hid_conn, 0, sizeof(struct bt_hid_conn)*CONFIG_BT_MAX_BR_PAIRED);
	bt_mem_set(spp_server, 0, sizeof(struct bt_spp_server) * CONFIG_BT_MAX_SPP_CHANNEL);

	extern void bt_init_pool(void);
	bt_init_pool();

	extern void bt_conn_init_pool(void);
	bt_conn_init_pool();

	extern void bt_l2cap_init_pool();
	bt_l2cap_init_pool();

	extern void bt_att_init_pool(void);
	bt_att_init_pool();

	extern void bt_sdp_init_pool(void);
	bt_sdp_init_pool();

	extern void bt_iso_init_pool();
	bt_iso_init_pool();

	extern void bt_buf_init_pool(void);
	bt_buf_init_pool();

	static struct net_buf net_buf_br_sig[BT_BR_SIG_COUNT] __IN_BT_STACK_SECTION;
	br_sig_pool = bt_net_buf_add_pool(net_buf_br_sig, BT_BR_SIG_COUNT, &host_tx_pool, (BT_L2CAP_BUF_SIZE(L2CAP_BR_MIN_MTU) + 4));

	static struct net_buf net_buf_hfp[HFP_POOL_COUNT]__IN_BT_STACK_SECTION;
	hfp_pool = bt_net_buf_add_pool(net_buf_hfp, HFP_POOL_COUNT, &host_tx_pool, (BT_RFCOMM_BUF_SIZE(BT_HF_CLIENT_MAX_PDU) + 4));

	static struct net_buf net_buf_sdp_client_discover[CONFIG_BT_MAX_BR_CONN] __IN_BT_STACK_SECTION;
	sdp_client_discover_pool = bt_net_buf_add_pool(net_buf_sdp_client_discover, CONFIG_BT_MAX_BR_CONN, &host_tx_pool, (SDP_CLIENT_DISCOVER_USER_BUF_LEN + 4));
}

int bt_support_gatt_over_br(void)
{
#ifdef CONFIG_BT_GATT_OVER_BR
	return 1;
#else
	return 0;
#endif
}

int bt_init_config_hfp_param(struct bt_stack_config_hfp_param *param)
{
	if (param->hfp_sp_codec_neg) {
		bt_inner_variate_v.hf_features |= BT_CONFIG_HFP_HF_FEATURE_CODEC_NEG;
	} else {
		bt_inner_variate_v.hf_features &= (~BT_CONFIG_HFP_HF_FEATURE_CODEC_NEG);
	}
	BT_LOG_INF("hfp_sp_codec_neg:%d",param->hfp_sp_codec_neg);

	if (param->hfp_sp_voice_recg) {
		bt_inner_variate_v.hf_features |= BT_HFP_HF_FEATURE_VOICE_RECG;
	} else {
		bt_inner_variate_v.hf_features &= (~BT_HFP_HF_FEATURE_VOICE_RECG);
	}
	BT_LOG_INF("hfp_sp_voice_recg:%d",param->hfp_sp_voice_recg);

	if (param->hfp_sp_3way_call) {
		bt_inner_variate_v.hf_features |= BT_HFP_HF_FEATURE_3WAY_CALL;
	} else {
		bt_inner_variate_v.hf_features &= (~BT_HFP_HF_FEATURE_3WAY_CALL);
	}
	BT_LOG_INF("hfp_sp_3way_call:%d",param->hfp_sp_3way_call);

	bt_inner_variate_v.hfp_codec |= param->hfp_codec;

	if (param->hfp_sp_volume) {
		bt_inner_variate_v.hf_features |= BT_HFP_HF_FEATURE_VOLUME;
	} else {
		bt_inner_variate_v.hf_features &= (~BT_HFP_HF_FEATURE_VOLUME);
	}
	BT_LOG_INF("hfp_sp_volume:%d",param->hfp_sp_volume);

	if (param->hfp_sp_ecnr) {
		bt_inner_variate_v.hf_features |= BT_HFP_HF_FEATURE_ECNR;
	} else {
		bt_inner_variate_v.hf_features &= (~BT_HFP_HF_FEATURE_ECNR);
	}	
	BT_LOG_INF("hfp_sp_ecnr:%d",param->hfp_sp_ecnr);

	BT_LOG_INF("hf_features:0x%x",bt_inner_variate_v.hf_features);
	return 0;
}


int bt_init_config_link_param(struct bt_stack_config_link_param *param)
{
	bt_inner_variate_v.link_miss_reject_conn = param->linkkey_miss_reject;
	BT_LOG_INF("reject_key_miss: %d",  param->linkkey_miss_reject);
	return 0;
}


int bt_init_config_param(struct bt_stack_config_param *param)
{

	bt_inner_variate_v.max_pair_list_num = param->max_pair_list_num;

	if (param->classOfDevice) {
		bt_init_class_of_device(param->classOfDevice);
	}

	if (param->bt_device_id) {
		bt_init_device_id(param->bt_device_id);
	}

	if (bt_inner_variate_v.max_pair_list_num < 2) {
		bt_inner_variate_v.max_pair_list_num = 2;
	} else if (bt_inner_variate_v.max_pair_list_num > 8) {
		bt_inner_variate_v.max_pair_list_num = 8;
	}

	return 0;
}

