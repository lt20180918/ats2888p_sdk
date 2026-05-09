/** @file common_internal.h
 * @brief Bluetooth internel variables.
 *
 * Copyright (c) 2019 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __COMMON_INTERNAL_H__
#define __COMMON_INTERNAL_H__

#include "bt_property.h"
#include "bt_memory.h"
#include "bt_bytes.h"
#include "bt_net_buf.h"

/* Const value, can't change after build*/
struct bt_inner_const_t {
	uint32_t max_conn:4;
	uint32_t br_max_conn:3;
	uint32_t le_max_paired:3;
	uint32_t br_max_paired:3;
	uint32_t br_reserve_pkts:3;
	uint32_t le_reserve_pkts:3;
	uint32_t acl_tx_max:5;
	uint32_t rfcomm_max_credits:4;
	uint32_t enable_auth_no_bonding:1;
	uint32_t pts_test_mode:1;
	uint32_t debug_log:1;
	uint32_t le_addr_type:2;
	uint16_t l2cap_tx_mtu;
	uint16_t rfcomm_l2cap_mtu;
	uint16_t avdtp_rx_mtu;
	uint16_t br_max_mtu_a2dp;		/* For receive aac large than avdtp_rx_mtu */
	uint16_t ag_features;
};

/* Variate value, can change in init */
struct bt_inner_variate_t {
	uint8_t link_miss_reject_conn:1;
	uint8_t max_pair_list_num:4;
	uint8_t hfp_codec;
	uint16_t hf_features;
	uint32_t br_support_capable;
};

struct bt_inner_value_t {
	const struct bt_inner_const_t *const_t;
	const struct bt_inner_variate_t *variate_t;
};

extern const struct bt_inner_value_t bt_inner_value;
/* Value from CONFIG or define */
#define bti_max_conn()                      bt_inner_value.const_t->max_conn
#define bti_br_max_conn()                   bt_inner_value.const_t->br_max_conn
#define bti_le_max_paired()                 bt_inner_value.const_t->le_max_paired
#define bti_br_max_paired()                 bt_inner_value.const_t->br_max_paired
#define bti_br_reserve_pkts()               bt_inner_value.const_t->br_reserve_pkts
#define bti_le_reserve_pkts()               bt_inner_value.const_t->le_reserve_pkts
#define bti_acl_tx_max()                    bt_inner_value.const_t->acl_tx_max
#define bti_rfcomm_max_credits()            bt_inner_value.const_t->rfcomm_max_credits
#define bti_enable_auth_no_bonding()        bt_inner_value.const_t->enable_auth_no_bonding
#define bti_pts_test_mode()                 bt_inner_value.const_t->pts_test_mode
#define bti_debug_log()                     bt_inner_value.const_t->debug_log
#define bti_l2cap_tx_mtu()                  bt_inner_value.const_t->l2cap_tx_mtu
#define bti_rfcomm_l2cap_mtu()              bt_inner_value.const_t->rfcomm_l2cap_mtu
#define bti_avdtp_rx_mtu()                  bt_inner_value.const_t->avdtp_rx_mtu
#define bti_br_max_mtu_a2dp()               bt_inner_value.const_t->br_max_mtu_a2dp
#define bti_ag_features()                   bt_inner_value.const_t->ag_features

/* Value set by user */
#define bti_linkkey_miss_reject()           bt_inner_value.variate_t->link_miss_reject_conn
#define bti_max_pair_list_num()             bt_inner_value.variate_t->max_pair_list_num
#define bti_hf_features()                   bt_inner_value.variate_t->hf_features
#define bti_br_support_capable()            bt_inner_value.variate_t->br_support_capable
#define bti_br_hfp_codec_msbc()             (bt_inner_value.variate_t->hfp_codec & HFP_HF_CODEC_MASK_MSBC)
#define bti_br_hfp_codec_lc3_swb()          (bt_inner_value.variate_t->hfp_codec & HFP_HF_CODEC_MASK_LC3_SWB)

extern int bt_support_gatt_over_br(void);
#define bt_internal_support_gatt_over_br()	bt_support_gatt_over_br()

void hci_data_log_init(void);
void hci_data_log_debug(bool send, struct net_buf *buf);
void hci_data_log_enable(bool enable);
void hci_data_log_debug_level(uint32_t level);

void bt_internal_pool_init(void);

static inline void bt_flag_set_bit(uint32_t* data, uint8_t bit_num)
{
	(*data) |= (0x1 << (bit_num));
}

static inline void bt_flag_clean_bit(uint32_t* data, uint8_t bit_num)
{
	(*data) &= ~(0x1 << (bit_num));
}

static inline void bt_flag_set_bit_to(uint32_t* data, uint8_t bit_num, bool val)
{
	if (val) {
		(*data) |= (0x1 << (bit_num));
	} else {
		(*data) &= ~(0x1 << (bit_num));
	}
}

static inline bool bt_flag_is_set_bit(uint32_t data, uint8_t bit_num)
{
	return ((data) & (0x01 << (bit_num))) ? true : false;
}

static inline bool bt_flag_test_and_set_bit(uint32_t* data, uint8_t bit_num)
{
	bool ret = ((*data) & (0x01 << (bit_num))) ? true : false;
	*data |= (0x01 << (bit_num));
	return ret;
}

static inline bool bt_flag_test_and_clean_bit(uint32_t* data, uint8_t bit_num)
{
	bool ret = ((*data) & (0x01 << (bit_num))) ? true : false;
	*data &= ~(0x01 << (bit_num));
	return ret;
}

#define BT_IS_ENABLED(config_macro) BT_IS_ENABLED1(config_macro)

#define BT_IS_ENABLED1(config_macro) BT_IS_ENABLED2(_BTAAAA##config_macro)

#define _BTAAAA1 _BTYYYY,

#define BT_IS_ENABLED2(one_or_two_args) BT_IS_ENABLED3(one_or_two_args 1, 0)

#define BT_IS_ENABLED3(ignore_this, val, ...) val


#endif /* __COMMON_INTERNAL_H__ */
