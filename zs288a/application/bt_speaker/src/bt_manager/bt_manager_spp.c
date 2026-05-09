/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager spp profile.
 */
#define SYS_LOG_DOMAIN "bt manager"


#include "bt_manager_internal.h"

#define BTMGR_MAX_SPP_NUM	4
#define MGRSPP_INDEX_TO_ID(x)		((x) | 0x80)
#define MGRSPP_ID_TO_INDEX(x)		((x) & (~0x80))

struct btmgr_uuid_cb {
	bd_address_t addr;
	uint8_t connected:1;
	uint8_t active_connect:1;
	uint8_t app_id;			/* manager in this module, return to app still like channel */
	uint8_t *uuid;
	struct btmgr_spp_cb *cb;
};

struct btmgr_uuid_cb spp_uuid_cb[BTMGR_MAX_SPP_NUM];
OS_MUTEX_DEFINE(sppmgr_lock);

static struct btmgr_uuid_cb *bt_manager_spp_find(uint8_t app_id, uint8_t *uuid)
{
	int i;
	struct btmgr_uuid_cb *spp_info = NULL;

	for (i = 0; i < BTMGR_MAX_SPP_NUM; i++) {
		if (app_id) {
			if (spp_uuid_cb[i].app_id == app_id) {
				spp_info = &spp_uuid_cb[i];
				break;
			}
		} else if (uuid) {
			if (!memcmp(spp_uuid_cb[i].uuid, uuid, BTSRV_SPP_UUID_LEN)) {
				spp_info = &spp_uuid_cb[i];
				break;
			}
		} else {
			if (!spp_uuid_cb[i].app_id) {
				spp_info = &spp_uuid_cb[i];
				spp_info->app_id = MGRSPP_INDEX_TO_ID(i);
				spp_info->active_connect = 0;
				break;
			}
		}
	}

	return spp_info;
}

static void bt_manager_spp_free(struct btmgr_uuid_cb *spp_info)
{
	memset(spp_info, 0, sizeof(struct btmgr_uuid_cb));
}

/* uuid pointer must keep valued is used */
int bt_manager_spp_reg_uuid(uint8_t *uuid, struct btmgr_spp_cb *spp_cb)
{
	bt_status_t ret = 0;
	struct btmgr_uuid_cb *spp_info;
	btsrv_spp_reg_param_t param;

	os_mutex_lock(&sppmgr_lock, OS_FOREVER);
	spp_info = bt_manager_spp_find(0, uuid);
	if (spp_info) {
		SYS_LOG_INF("Already register");
		ret = -EALREADY;
		goto reg_exit;
	}

	spp_info = bt_manager_spp_find(0, NULL);
	if (!spp_info) {
		SYS_LOG_INF("Not more");
		ret = -ENOMEM;
		goto reg_exit;
	}

	spp_info->connected = 0;
	spp_info->uuid = uuid;
	spp_info->cb = spp_cb;

	param.app_id = spp_info->app_id;
	memcpy(param.uuid, uuid, BTSRV_SPP_UUID_LEN);
	
	ret = btif_spp_register_service(&param);
	if (ret) {
		bt_manager_spp_free(spp_info);
		SYS_LOG_INF("Failed %d\n", ret);
	}

reg_exit:
	os_mutex_unlock(&sppmgr_lock);
	return ret;
}

int bt_manager_spp_send_data(uint8_t chl, uint8_t *data, uint32_t len)
{
	struct btmgr_uuid_cb *spp_info = bt_manager_spp_find(chl, NULL);

	if (spp_info) {
		return btif_spp_send_data(spp_info->app_id, data, len);
	} else {
		return -EIO;
	}
}

uint8_t bt_manager_spp_connect(bd_address_t *bd, uint8_t *uuid, struct btmgr_spp_cb *spp_cb)
{
	int ret;
	struct btmgr_uuid_cb *spp_info;
	struct btsrv_spp_connect_param param;

	spp_info = bt_manager_spp_find(0, NULL);
	if (spp_info == NULL) {
		return 0;
	}

	spp_info->connected = 0;
	spp_info->active_connect = 1;
	spp_info->uuid = uuid;
	spp_info->cb = spp_cb;
	memcpy(&spp_info->addr, bd, sizeof(bd_address_t));

	param.app_id = spp_info->app_id;
	memcpy(&param.addr, bd, sizeof(bd_address_t));
	memcpy(param.uuid, uuid, BTSRV_SPP_UUID_LEN);
	ret = btif_spp_connect(&param);
	if (ret) {
		bt_manager_spp_free(spp_info);
		return 0;
	} else {
		return spp_info->app_id;
	}
}

int bt_manager_spp_disconnect(uint8_t chl)
{
	struct btmgr_uuid_cb *spp_info = bt_manager_spp_find(chl, NULL);

	if (spp_info) {
		return btif_spp_disconnect(spp_info->app_id);
	} else {
		return -EIO;
	}
}

int bt_manager_spp_by_uuid_disconnect(uint8_t *uuid)
{
	struct btmgr_uuid_cb *spp_info = bt_manager_spp_find(0, uuid);

	if (spp_info) {
		return btif_spp_disconnect(spp_info->app_id);
	} else {
		return -EIO;
	}
}

static struct btmgr_uuid_cb *bt_manager_snoop_spp_connected_find(uint8_t app_id)
{
	uint8_t i, index;

	for (i = 0; i < BTMGR_MAX_SPP_NUM; i++) {
		if (spp_uuid_cb[i].app_id == app_id) {
			return &spp_uuid_cb[i];
		}
	}

	index = MGRSPP_ID_TO_INDEX(app_id);
	if (!spp_uuid_cb[index].app_id) {
		spp_uuid_cb[index].app_id = MGRSPP_INDEX_TO_ID(i);
		return &spp_uuid_cb[index];
	} else {
		return NULL;
	}
}

static bt_status_t bt_manager_spp_callback(btsrv_spp_event_t event_id, void* params)
{
	struct btmgr_uuid_cb *spp_info;

	os_mutex_lock(&sppmgr_lock, OS_FOREVER);

	if (!params) {
		goto callback_exit;
	}

	switch (event_id) {
		case BTSRV_SPP_EVENT_REGISTER_CFM:
		{
			btsrv_spp_evt_register_cnf_t *event = (btsrv_spp_evt_register_cnf_t *)params;
			if (event->result != BT_STATUS_SUCCESS) {
				spp_info = bt_manager_spp_find(event->app_id, NULL);
				SYS_LOG_WRN("BTSRV_SPP_REGISTER_FAILED\n");
				if (spp_info) {
					bt_manager_spp_free(spp_info);
				}
			}
		}
		break;

		case BTSRV_SPP_EVENT_CONNECT_CFM:
		{
			btsrv_spp_evt_connect_cnf_t *event = (btsrv_spp_evt_connect_cnf_t *)params;
			spp_info = bt_manager_spp_find(event->app_id, NULL);

			if (!spp_info) {
				goto callback_exit;
			}

			if (event->result != BT_STATUS_SUCCESS) {
				SYS_LOG_WRN("BTSRV_SPP_CONNECT_FAILED\n");
				if (spp_info->cb && spp_info->cb->connect_failed) {
					spp_info->cb->connect_failed(spp_info->app_id);
				}
				bt_manager_spp_free(spp_info);
			} else {
				if (!spp_info->connected) {
					spp_info->connected = 1;
					if (spp_info->cb && spp_info->cb->connected) {
						spp_info->cb->connected(spp_info->app_id, spp_info->uuid);
					}
				}
				bt_manager_dev_info_t* dev_info = bt_manager_find_dev_info(&event->addr);
				if (dev_info) {
					dev_info->spp_connected++;
					auto_reconnect_proc_link_event(BT_LINK_EV_SPP_CONNECTED, &dev_info->addr, 0);
				}
			}
		}
		break;

		case BTSRV_SPP_EVENT_DISCONNECT_IND:
		{
			btsrv_spp_evt_disconnect_ind_t *event = (btsrv_spp_evt_disconnect_ind_t *)params;

			spp_info = bt_manager_spp_find(event->app_id, NULL);
			if (!spp_info) {
				goto callback_exit;
			}

			if (spp_info->connected) {
				spp_info->connected = 0;
				if (spp_info->cb && spp_info->cb->disconnected) {
					spp_info->cb->disconnected(spp_info->app_id);
				}
				if (spp_info->active_connect) {
					bt_manager_spp_free(spp_info);
				}
			}

			bt_manager_dev_info_t* dev_info = bt_manager_find_dev_info(&spp_info->addr);
			if (dev_info) {
				if (dev_info->spp_connected) {
					dev_info->spp_connected--;
				}
				auto_reconnect_proc_link_event(BT_LINK_EV_SPP_DISCONNECTED, &dev_info->addr, 0);
			}
		}
		break;

		case BTSRV_SPP_EVENT_RECEIVED_DATA_IND:
		{
			btsrv_spp_evt_received_data_ind_t *event = (btsrv_spp_evt_received_data_ind_t *)params;

			spp_info = bt_manager_spp_find(event->app_id, NULL);
			if (!spp_info) {
				goto callback_exit;
			}

			if (spp_info->cb && spp_info->cb->receive_data) {
				spp_info->cb->receive_data(spp_info->app_id, event->data, event->len);
			}
		}
		break;

		case BTSRV_SPP_EVENT_SNOOP_CONNECTED_IND:
		{
			btsrv_spp_evt_snoop_connected_ind_t *event = (btsrv_spp_evt_snoop_connected_ind_t *)params;
			SYS_LOG_INF("BTSRV_SPP_SNOOP_CONNECTED");
			spp_info = bt_manager_snoop_spp_connected_find(event->app_id);
			if (!spp_info) {
				goto callback_exit;
			}
			if (!spp_info->connected) {
				spp_info->connected = 1;
				spp_info->active_connect = event->active_connect? 1 : 0;
				/* For active do spp connect, app need reg cb and uuid to the spp_info */
				/* App need process snoop device spp connected if callbak*/
				//if (spp_info->cb && spp_info->cb->connected) {
				//	spp_info->cb->connected(spp_info->app_id, spp_info->uuid);
				//}
			}
		}
		break;

		case BTSRV_SPP_EVENT_SNOOP_DISCONNECT_IND:
		{
			btsrv_spp_evt_snoop_disconnect_ind_t *event = (btsrv_spp_evt_snoop_disconnect_ind_t *)params;
			SYS_LOG_INF("BTSRV_SPP_SNOOP_DISCONNECTED");

			spp_info = bt_manager_spp_find(event->app_id, NULL);
			if (!spp_info) {
				goto callback_exit;
			}

			if (spp_info->connected) {
				spp_info->connected = 0;
				/* App need process snoop device spp disconnected if callbak*/
				//if (spp_info->cb && spp_info->cb->disconnected) {
				//	spp_info->cb->disconnected(spp_info->app_id);
				//}

				if (spp_info->active_connect) {
					bt_manager_spp_free(spp_info);
				}
			}
		}
		break;

		default:
			break;
	}

callback_exit:
	os_mutex_unlock(&sppmgr_lock);

	return BT_STATUS_SUCCESS;
}

int bt_manager_spp_profile_start(void)
{
	return btif_spp_start(&bt_manager_spp_callback);
}

int bt_manager_spp_profile_stop(void)
{
	return btif_spp_stop();
}

