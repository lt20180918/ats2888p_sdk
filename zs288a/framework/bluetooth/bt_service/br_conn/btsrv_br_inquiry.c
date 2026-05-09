/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service adapter interface
 */

#include "btsrv_br_connect_internal.h"
#include "btif_br_conn.h"
#include "btsrv_br_inquiry.h"
#include "bt_memory.h"

#define BT_GAP_EIR_LEN 240

static void btsrv_br_discovery_result(struct bt_br_discovery_result *result)
{
	if (result) {
		uint8_t* eir_data = NULL;
		btsrv_br_conn_evt_inquiry_result_ind_t result_ind = {0};
		result_ind.addr = &result->addr;
		bt_mem_cpy(result_ind.cod, result->cod, 3);
		result_ind.rssi = result->rssi;
		if (result->eir_data) {
			eir_data = bt_mem_malloc(BT_GAP_EIR_LEN);
			if (!eir_data) {
				BT_LOG_ERR("OOM");
			} else {
				bt_mem_set(eir_data, 0, BT_GAP_EIR_LEN);
				result_ind.data = (struct bt_data*)eir_data;
				uint8_t i = 0;

				while (i < BT_GAP_EIR_LEN) {
					struct bt_data* p_data = (struct bt_data*)&eir_data[result_ind.data_count * sizeof(struct bt_data)];
					p_data->data_len = result->eir_data[i] - 1;
					if (result->eir_data[i] == 0 || result->eir_data[i] == 0xFF) {
						break;
					}
					p_data->type = result->eir_data[i + 1];
					p_data->data = &result->eir_data[i + 2];
					i += (result->eir_data[i] + 1);
					result_ind.data_count++;
				}
			}
		}
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_INQUIRY_RESULT_IND, &result_ind);
		if (eir_data) {
			bt_mem_free(eir_data);
		}
	}else {
		btsrv_br_conn_evt_inquiry_complete_ind_t cmpl_ind;
		cmpl_ind.status = BT_STATUS_SUCCESS;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_INQUIRY_COMPLETE_IND, &cmpl_ind);
	}
}

int btsrv_br_inquiry_enable(btsrv_br_conn_inquiry_param_t* param)
{
	int ret;
	struct bt_br_discovery_param discovery_param;

	discovery_param.length = param->length;
	discovery_param.num_responses = param->num_rsp;
	discovery_param.limited = false;
	ret = hostif_bt_br_discovery_start((const struct bt_br_discovery_param *)&discovery_param,
										btsrv_br_discovery_result);
	btsrv_br_conn_evt_inquiry_enable_cfm_t inquiry_cfm;
	inquiry_cfm.status = ret;
	btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_INQUIRY_ENABLE_CFM, &inquiry_cfm);

	return ret;
}

int btsrv_br_inquiry_disable(void)
{
	return hostif_bt_br_discovery_stop();
}

