#ifndef __BTSRV_BR_SNIFF_H__
#define __BTSRV_BR_SNIFF_H__
#include "btsrv_br_conn.h"

typedef struct  {
	uint8_t enable:1;
	uint8_t sniff_mode:4;
	uint8_t sniff_entering:1;
	uint8_t sniff_exiting:1;
	uint8_t sniff_exit_pending: 1;
	uint16_t sniff_interval;
	uint16_t conn_rxtx_cnt;
	uint32_t idle_start_time;
	uint32_t sniff_entering_time;
	struct bt_conn* conn;
} btsrv_br_conn_sniff_t;

/* btsrv_sniff.c */
void btsrv_sniff_update_idle_time(struct bt_conn *conn);
void btsrv_sniff_mode_change(void *param);
bool btsrv_sniff_in_sniff_mode(struct bt_conn *conn);
bool btsrv_sniff_in_entering_sniff(struct bt_conn *conn);
void btsrv_sniff_init(btsrv_br_conn_sniff_param_t* param, bool enable);
void btsrv_sniff_deinit(void);

bool btsrv_sniff_is_enable();

bt_status_t btsrv_sniff_enable_by_conn(btsrv_br_conn_sniff_t* ins, bool enable);

bt_status_t btsrv_sniff_enable(bool enable, btsrv_br_conn_sniff_param_t* param);
#endif