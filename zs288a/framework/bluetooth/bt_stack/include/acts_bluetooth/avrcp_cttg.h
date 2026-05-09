/** @file
 * @brief Advance Audio Remote controller Profile header.
 */

/*
 * Copyright (c) 2015-2016 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef __BT_AVRCP_CTTG_H
#define __BT_AVRCP_CTTG_H

#ifdef __cplusplus
extern "C" {
#endif

#include <acts_bluetooth/avrcp.h>


typedef enum {
	BT_AVRCP_EVT_CONNECT_REQ_IND,
	BT_AVRCP_EVT_GET_CAPS_CFM,
	BT_AVRCP_EVT_SEND_CMD_CFM,
	BT_AVRCP_EVT_REGISTER_NOTIFICATION_IND,
	BT_AVRCP_EVT_REGISTER_NOTIFICATION_CFM,
	BT_AVRCP_EVT_NOTIFY_CHANGED_IND,
	BT_AVRCP_EVT_NOTIFY_CHANGED_CFM,
	BT_AVRCP_EVT_SET_ABS_VOLUME_CFM,
	BT_AVRCP_EVT_SET_ABS_VOLUME_IND,
	BT_AVRCP_EVT_GET_PLAY_STATUS_CFM,
	BT_AVRCP_EVT_GET_ELEMENT_ATTRIBUTES_CFM,
} bt_avrcp_evt_t;

typedef struct {
	uint32_t evt_mask;
} bt_avrcp_get_caps_cfm_t;

typedef struct {
	uint8_t volume;
} bt_avrcp_set_abs_volume_ind_t;

typedef struct {
	uint32_t id;
	uint16_t character_id;
	uint16_t len;
	uint8_t* data;
}bt_avrcp_attr_info_t;

typedef struct {
	uint8_t count;
	bt_avrcp_attr_info_t attrs[TOTAL_ATTRIBUTE_ITEM_NUM];
} bt_avrcp_get_element_attrs_t;

typedef struct {
	uint32_t id_high;
	uint32_t id_low;
} bt_avrcp_event_track_id_t;

typedef struct {
	uint8_t status;
	uint32_t song_len;
	uint32_t song_pos;
} bt_avrcp_get_play_status_cfm_t;

struct bt_avrcp_app_cb {
	void (*connected)(struct bt_conn *conn);
	void (*disconnected)(struct bt_conn *conn);
	void (*notify)(struct bt_conn *conn, uint8_t event_id, void* param);
	void (*pass_ctrl)(struct bt_conn *conn, uint8_t op_id, uint8_t state);
	void (*get_play_status)(struct bt_conn *conn, uint32_t *song_len, uint32_t *song_pos, uint8_t *play_state);
	void (*get_volume)(struct bt_conn *session, uint8_t *volume);
	void (*bt_avrcp_evt_callback)(struct bt_conn* session, bt_avrcp_evt_t evt, void* data);
};

typedef struct  {
	bool sync_volume;
}bt_avrcp_config_t;

int bt_avrcp_config(bt_avrcp_config_t* config);

/* Register avrcp app callback function */
int bt_avrcp_cttg_register_cb(struct bt_avrcp_app_cb *cb);

/* Connect to avrcp TG device */
int bt_avrcp_cttg_connect(struct bt_conn *conn);

/* Disonnect avrcp */
int bt_avrcp_cttg_disconnect(struct bt_conn *conn);

/* Send avrcp control key */
int bt_avrcp_ct_pass_through_cmd(struct bt_conn *conn, avrcp_op_id opid, bool push);

/* Target notify change to controller */
int bt_avrcp_tg_notify_change(struct bt_conn *conn, uint8_t play_state);

/* get current playback track id3 info */
int bt_avrcp_ct_get_element_attributes(struct bt_conn *conn, uint32_t media_attr_id_mask);

int bt_avrcp_ct_set_absolute_volume(struct bt_conn *conn, uint32_t param);

int bt_avrcp_ct_get_capabilities(struct bt_conn *conn);
int bt_avrcp_ct_get_play_status(struct bt_conn *conn);
int bt_avrcp_ct_register_notification(struct bt_conn *conn, uint8_t evt_id);

#ifdef __cplusplus
}
#endif

#endif /* __BT_AVRCP_CTTG_H */
