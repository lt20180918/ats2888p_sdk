#ifndef __BTSRV_HFP_INTERNAL_H__
#define __BTSRV_HFP_INTERNAL_H__
#include <stdbool.h>
#include "bt_os.h"

#include "btsrv_message.h"
#include "btif_hfp.h"
#include "btif_hfg.h"
#include "btsrv_inner.h"
#include "btsrv_hfp.h"

bt_status_t btsrv_hfp_init(btsrv_hfp_init_t* init_param, btsrv_hfp_evt_callback hfp_cb);
int btsrv_sco_init(void);
int btsrv_sco_deinit(void);
int btsrv_hfp_ag_init(btsrv_hfp_ag_callback cb);
bool btsrv_sco_is_allow_connect(void);
void btsrv_sco_allow_connect(bool enable);

bool btsrv_hfp_is_hfp_role(struct bt_conn* conn);

uint8_t btsrv_hfp_get_codec_id(struct bt_conn* conn);

bt_status_t btsrv_hfp_audio_send_data(uint16_t acl_handle, uint8_t* data, uint16_t len);

//int btsrv_sco_get_pending_pkt(uint16_t acl_handle, btsrv_sco_pending_pkt_t* pending_ptk /*Out Param*/);
bt_status_t btsrv_sco_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);
bt_status_t btsrv_hfp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);

bt_status_t btsrv_hfp_handle_evt_audio_connected(struct bt_conn* conn, struct bt_conn* sco_conn);
bt_status_t btsrv_hfp_handle_evt_audio_disconnected(struct bt_conn* sco_conn);
bt_status_t btsrv_hfp_handle_evt_audio_data(struct bt_conn* sco_conn, uint8_t* data, uint16_t len);
bool btsrv_hfp_handle_evt_audio_connect_req(struct bt_conn* sco_conn);

void btsrv_sco_do_disconnect(struct bt_conn* acl_conn);
int btsrv_sco_send_data(struct bt_conn *sco_conn, uint8_t* data, uint16_t data_len);

#endif
