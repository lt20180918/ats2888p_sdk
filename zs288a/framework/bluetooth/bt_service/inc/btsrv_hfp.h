#ifndef __BTSRV_HFP_H__
#define __BTSRV_HFP_H__
#include "btsrv_inner.h"

bool btsrv_hfp_is_call_state(struct bt_conn* conn);

bool btsrv_sco_is_connected(void);

bool btsrv_sco_connect_req(struct bt_conn* conn);

struct bt_conn* btsrv_hfp_find_acl_conn_by_sco(struct bt_conn* sco_conn);

struct bt_conn* btsrv_hfp_find_sco_conn_by_acl_conn(struct bt_conn* acl_conn);
#endif