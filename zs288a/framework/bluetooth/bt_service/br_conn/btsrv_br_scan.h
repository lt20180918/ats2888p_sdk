#ifndef __BTSRV_BR_SCAN_H__
#define __BTSRV_BR_SCAN_H__

bt_status_t btsrv_br_conn_scan_enable(bt_gap_scan_t scan, btsrv_br_conn_scan_param_t* param);

bt_status_t btsrv_br_conn_handle_enable_cmpl_evt(void);
#endif