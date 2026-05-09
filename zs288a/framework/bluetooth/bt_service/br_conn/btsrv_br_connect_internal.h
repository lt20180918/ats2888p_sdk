#ifndef __BTSRV_BR_CONNECT_H__
#define __BTSRV_BR_CONNECT_H__
#include "btsrv_message.h"
#include "bt_addr.h"
#include "btif_br_conn.h"
#include "btsrv_br_sniff.h"
#include "bt_debug.h"
#include <acts_bluetooth/host_interface.h>
bt_status_t btsrv_conn_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

void btsrv_br_conn_register_conn_cb(void);

bt_status_t btsrv_br_conn_notify_evt(btsrv_br_conn_evt_t evt, void* param);

bt_status_t btsrv_br_conn_init(btsrv_br_conn_init_t* param, btsrv_br_evt_callback cb);

bt_status_t btsrv_br_disconnect(uint16_t acl_handle);

bt_status_t btsrv_br_do_disconnect(struct bt_conn* conn, uint8_t reason);

bt_status_t btsrv_br_conn_read_remote_name(bt_addr_t* addr);

bt_status_t btsrv_br_conn_set_connection_timeout(uint16_t acl_handle, uint16_t timeout);  /* Range 1 ~0xFFFF  == 0.625ms ~ 40.9s */

bt_status_t btsrv_br_conn_link_key_response(btsrv_br_conn_link_key_t* key);

bt_status_t btsrv_br_conn_user_confirm_response(bt_addr_t* addr, bool accept);

bt_status_t btsrv_br_conn_passkey_confirm_response(bt_addr_t* addr, uint32_t value);

bt_status_t btsrv_br_conn_pin_code_confirm_response(bt_addr_t* addr, uint8_t len, uint8_t* pin_code);

bt_gap_role_t btsrv_br_conn_get_role(uint16_t acl_handle);

btsrv_br_conn_profile_mask_t btsrv_br_conn_get_connected_profile_state(uint16_t acl_handle);

bt_status_t btsrv_br_conn_read_remote_name(bt_addr_t* addr);
bt_status_t btsrv_br_conn_read_remote_name_cancel(bt_addr_t* addr);

bt_status_t btsrv_br_conn_read_name_finish(void *data);

bool btsrv_br_conn_get_link_idle(void);

bool btsrv_br_conn_link_is_idle(void);

bool btsrv_br_conn_support_sniff(struct bt_conn* conn);

btsrv_br_conn_sniff_t* btsrv_br_conn_get_sniff_info(struct bt_conn* conn);

uint8_t btsrv_br_conn_get_all_sniff_info(btsrv_br_conn_sniff_t* sniff_info_buf[], uint8_t count);

bt_status_t btsrv_br_conn_set_link_policy(struct bt_conn* conn, bool sniff_enable);

bt_status_t btsrv_br_conn_set_default_link_policy(bool sniff);

#endif
