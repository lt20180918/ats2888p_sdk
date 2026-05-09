/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for BT driver
 */

#ifndef __BT_DRV_H__
#define __BT_DRV_H__

#define HCI_CMD  0x01
#define HCI_ACL  0x02
#define HCI_SCO  0x03
#define HCI_EVT  0x04
#define HCI_ISO  0x05

#define HCI_CMD_HDR_SIZE 3
#define HCI_ACL_HDR_SIZE 4
#define HCI_SCO_HDR_SIZE 3
#define HCI_EVT_HDR_SIZE 2
#define HCI_ISO_HDR_SIZE 4
#define HCI_L2CAP_HEAD_SIZE		4
#define BT_ACL_HDL_FLAG_START	0x02
#define BTDRV_BR_MAX_MTU_A2DP_AAC	895			/* Value same L2CAP_BR_MAX_MTU_A2DP_AAC as define in L2cap.h */
#ifdef CONFIG_BT_RX_BUF_LEN
#define BT_MAX_RX_ACL_LEN		CONFIG_BT_RX_BUF_LEN
#else
#define BT_MAX_RX_ACL_LEN		0
#endif

#define BT_TWS_0 0
#define BT_TWS_1 1

typedef struct btdrv_init_param {
	uint8_t set_hosc_cap:1;
	uint8_t set_max_rf_power:1;
	uint8_t set_ble_rf_power:1;
	uint8_t hosc_capacity;
	uint8_t bt_max_rf_tx_power;
	uint8_t ble_rf_tx_power;
	/*set BTC log output. 0:disable log output, 1:log output by BTC uart, 2: log output by system print.	*/
	uint8_t btc_debug_log;
	/*set BTC debug signal. 0:disable debug signal, 1:enable debug signal.*/
	uint8_t btc_debug_signal;

	/*btc main core sel: 0-BT_CPU0, 1-BT_CPU*/
	uint8_t btc_main_core;

	/*配置蓝牙核工作方式:(默认值为0)
	 *0 - BT_WORK_SINGLE:表示只单蓝牙核工作模式;
	 *1 - BT_WORK_AUX:仅对 BT1 有效，表示使 BT1 进入辅助核工作模式;
	 *2 - BT_WORK_MIC 仅对 BT0 有效，无线 mic 工作模式，支持 4 路 mic 数据同时收发.	
	 */
	uint8_t btc0_work_mode;
	uint8_t btc1_work_mode; 
	
	/*set bt addr.*/
	uint8_t bt_addr[6];
	/*set bt name.*/
    uint8_t bt_name[30];
	
} btdrv_init_param_t;

typedef void (*btdrv_tws_cb_t)(void);

typedef struct btdrv_hci_cb {
    /**
     * @brief get buffer to receive hci data.
     * @param type hci data type.
     * @param evt hci event code.
     * @param exp_len, 0 default buffer lengh, other: expect buffer length.
     * @return buffer to receive hci data.
     */
    uint8_t * (*get_buf)(uint8_t type, uint8_t evt, uint16_t exp_len);
    /**
     * @brief recv hci data callback.
     * @param len length of hci data.
     * @return 0 for success, non-zero otherwise.
     */
    int (*recv)(uint16_t len);
} btdrv_hci_cb_t;

/**
 * @brief initialize bt controller init parameter, call before btdrv_init.
 * @param param Initialize paramter.
 * @return 0 on success, no-zero otherwise.
 */
int btdrv_set_init_param(btdrv_init_param_t *param);

/**
 * @brief initialize bt controller.
 * @param cb callback structure to receive hci data.
 * @return 0 on success, no-zero otherwise.
 */
int btdrv_init(btdrv_hci_cb_t *cb);


/**
 * @brief deinit bt controller.
 * @return 0 on success, no-zero otherwise.
 */
int btdrv_exit(void);

/**
 * @brief reset bt controller.
 * @param N/A.
 * @return 0 on success, no-zero otherwise.
 */
int btdrv_reset(void);
/**
 * @brief send hci data to bt controller.
 * @param type hci data type.
 * @param data hci data.
 * @param len length of hci data.
 * @return 0 on success, no-zero otherwise.
 */
int btdrv_send(uint8_t type, uint8_t *data, uint16_t len);

/**
 * @brief send sync msg to controller.
 * @param msg_id  message id, > 0.
 * @param data	data to be sent.
 * @param len     length of data to be sent.
 * @return error or not, 0 - success, < 0 - errors.
 */
int btdrv_send_mailbox_sync(uint8_t msg_id, uint8_t *data, uint16_t len);
void * btdrv_get_mailbox_ctx(void);
void * btdrv_get_mailbox_ctx_btcpu(void);

int btdrv_tws_irq_enable(uint8_t index);
int btdrv_tws_irq_disable(uint8_t index);
int btdrv_tws_irq_cb_set(uint8_t index, btdrv_tws_cb_t cb);
int btdrv_tws_set_mode(uint8_t index, uint8_t mode);

/* BQB mode [0:BR BQB Test, 1:BLE BQB Test, 2:BR/BLE dual BQB Test] */
/* bt core[0:bt cpu0, 1:bt cpu1] */
int bqb_init(int core, int bqb_mode);

int bqb_deinit(void);


int fcc_init(int core);
int fcc_deinit(void);

int srrc_init(int core);
int srrc_deinit(void);

int nst_init(int core);
int nst_deinit(void);

int factory_test_init(int core);
int factory_test_deinit(void);


#endif
