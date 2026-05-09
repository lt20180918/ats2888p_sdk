/*
 * Copyright (c) 2021 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt audio interface
 */
#include "btsrv_inner.h"
#include "btsrv_pts_test.h"
#include "bt_os.h"
#include "btsrv_message.h"

static uint8_t bt_le_audio_buf[CONFIG_BT_LE_AUDIO_BUF_SIZE+20] __aligned(4);

extern bt_status_t btsrv_audio_process(btsrv_message_id_t id, uint8_t* data, uint8_t len);
extern bt_status_t btsrv_audio_message_send(btsrv_message_id_t id, uint8_t* data, uint8_t len);

int btif_audio_register_processer(void)
{
#ifdef CONFIG_BT_SERVICE_PTS
	if (btsrv_pts_is_enable()) {
		return 0;
	}
#endif /*CONFIG_BT_SERVICE_PTS*/

	return btsrv_message_handler_register(BTSRV_MSG_MODULE_LEA, &btsrv_audio_process);
}

int btif_audio_init(struct bt_audio_config config, btsrv_audio_callback cb)
{
	int size_need;
	void *data = (void*)bt_le_audio_buf;
	int size = sizeof(bt_le_audio_buf);

	size_need = btsrv_audio_memory_configure(config);
	if (size_need > size) {
		BT_LOG_ERR("No memory %d %d", size_need, size);
		return -ENOMEM;
	}

	btsrv_audio_memory_init(config, cb, data, size);

	return 0;
}

int btif_audio_adv_param_init(struct bt_le_adv_param *param)
{
	return btsrv_audio_param_init(param, BTSRV_AUDIO_ADV_PARAM);
}

int btif_audio_scan_param_init(struct bt_le_scan_param *param)
{
	return btsrv_audio_param_init(param, BTSRV_AUDIO_SCAN_PARAM);
}

int btif_audio_conn_create_param_init(struct bt_conn_le_create_param *param)
{
	return btsrv_audio_param_init(param, BTSRV_AUDIO_CONN_CREATE_PARAM);
}

int btif_audio_conn_param_init(struct bt_le_conn_param *param)
{
	return btsrv_audio_param_init(param, BTSRV_AUDIO_CONN_PARAM);
}

int btif_audio_conn_idle_param_init(struct bt_le_conn_param *param)
{
	return btsrv_audio_param_init(param, BTSRV_AUDIO_CONN_IDLE_PARAM);
}

bt_status_t btif_audio_create_connect(bt_addr_le_t *addr)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_CREATE_CONNECT, (uint8_t *)(addr), sizeof(bt_addr_le_t));
}

int btif_audio_exit(void)
{
	return btsrv_audio_exit();
}

bt_status_t btif_audio_keys_clear(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_KEYS_CLEAR, NULL, 0);
}

int btif_audio_start(void)
{
	return btsrv_audio_start();
}

int btif_audio_stop(void)
{
	return btsrv_audio_stop();
}

bt_status_t btif_audio_pause(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_PAUSE, NULL, 0);
}

bt_status_t btif_audio_resume(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_RESUME, NULL, 0);
}

int btif_audio_pause_scan(void)
{
	return btsrv_audio_pause_scan();
}

int btif_audio_resume_scan(void)
{
	return btsrv_audio_resume_scan();
}

int btif_audio_pause_adv(void)
{
	return btsrv_audio_adv_control(true);
}

int btif_audio_resume_adv(void)
{
	return btsrv_audio_adv_control(false);
}

int btif_audio_update_adv_param(struct bt_le_adv_param *param)
{
	if (!param) {
		BT_LOG_ERR("param NULL\n");
		return -EINVAL;
	}

	return btsrv_audio_update_adv_param(param);
}

int btif_audio_init_adv_data(struct bt_data *adv_data, uint8_t count)
{
	if (!adv_data || count == 0) {
		BT_LOG_ERR("param NULL or count is 0\n");
		return -EINVAL;
	}
	return btsrv_audio_init_adv_data(adv_data, count);
}


bt_status_t btif_audio_relay_control(bool enable)
{
	uint32_t val = enable? 1 : 0;
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_RELAY_CONTROL, (uint8_t *)(&val), sizeof(val));
}

bool btif_audio_stopped(void)
{
	return btsrv_audio_stopped();
}

int btif_audio_server_cap_init(struct bt_audio_capabilities *caps)
{
	return btsrv_pacs_cap_init(caps);
}

bt_status_t btif_audio_stream_config_codec(struct bt_audio_codec *codec)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_CONFIG_CODEC, (uint8_t *)(codec), sizeof(struct bt_audio_codec));
}

bt_status_t btif_audio_stream_prefer_qos(struct bt_audio_preferred_qos *qos)
{
	uint16_t len = sizeof(struct bt_audio_preferred_qos);

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_PREFER_QOS, (uint8_t *)(qos), len);
}

bt_status_t btif_audio_stream_config_qos(struct bt_audio_qoss *qoss)
{
	uint16_t len;

	len = qoss->num_of_qos * sizeof(struct bt_audio_qos);
	len += sizeof(struct bt_audio_qoss);

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_CONFIG_QOS, (uint8_t *)(qoss), len);
}

bt_status_t btif_audio_stream_bind_qos(struct bt_audio_qoss *qoss, uint8_t index)
{
	uint16_t len;
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	bt_status_t err = BT_STATUS_SUCCESS;

	len = qoss->num_of_qos * sizeof(struct bt_audio_qos);
	len += sizeof(struct bt_audio_qoss);

	buf = btsrv_message_alloc(sizeof(len) + sizeof(index));
	bt_mem_cpy(&buf[offset], (uint8_t *)&index, sizeof(index));
	offset += sizeof(index);
	bt_mem_cpy(&buf[offset], (uint8_t *)qoss, len);
	offset += len;

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_STREAM_BIND_QOS, buf, offset);
	if (err) {
		btsrv_message_free(buf);
	}

	return err;
}

static bt_status_t stream_op(struct bt_audio_chan **chans, uint8_t num_chans, int cmd)
{
	uint16_t len = sizeof(struct btsrv_audio_stream_op);
	struct btsrv_audio_stream_op *op;
	uint8_t i;
	bt_status_t err;

	len += num_chans * sizeof(struct bt_audio_chan *);

	op = (struct btsrv_audio_stream_op *)btsrv_message_alloc(len);
	if (!op) {
		return BT_STATUS_FAIL;
	}

	op->num_chans = num_chans;
	for (i = 0; i < num_chans; i++) {
		op->chans[i] = chans[i];
	}

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, cmd, (uint8_t *)op, len);
	if (err) {
		btsrv_message_free((uint8_t *)op);
	}
	return err;
}

static bt_status_t stream_op_contexts(struct bt_audio_chan **chans, uint8_t num_chans,
				uint32_t contexts, int cmd)
{
	uint16_t len = sizeof(struct btsrv_audio_stream_op_contexts);
	struct btsrv_audio_stream_op_contexts *op;
	uint8_t i;
	bt_status_t err;

	len += num_chans * sizeof(struct bt_audio_chan *);

	op = (struct btsrv_audio_stream_op_contexts *)btsrv_message_alloc(len);
	if (!op) {
		return BT_STATUS_FAIL;
	}

	op->contexts = contexts;
	op->num_chans = num_chans;
	for (i = 0; i < num_chans; i++) {
		op->chans[i] = chans[i];
	}

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, cmd, (uint8_t *)op, len);
	if (err) {
		btsrv_message_free((uint8_t *)op);
	}
	return err;
}

bt_status_t btif_audio_stream_sync_forward(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	return stream_op(chans, num_chans, BTSRV_MSG_ID_LEA_STREAM_SYNC_FORWARD);
}

bt_status_t btif_audio_stream_set_ccid(struct bt_audio_chan **chans,
				uint8_t num_chans, struct bt_audio_stream_ccid ccid)
{
	uint16_t len = sizeof(struct btsrv_audio_stream_op_ccid);
	struct btsrv_audio_stream_op_ccid *op;
	uint8_t i;
	bt_status_t err;

	len += num_chans * sizeof(struct bt_audio_chan *);

	op = (struct btsrv_audio_stream_op_ccid *)btsrv_message_alloc(len);
	if (!op) {
		return BT_STATUS_FAIL;
	}

	op->ccid = ccid;
	op->num_chans = num_chans;
	for (i = 0; i < num_chans; i++) {
		op->chans[i] = chans[i];
	}

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_STREAM_SET_CCID, (uint8_t *)op, len);
	if (err) {
		btsrv_message_free((uint8_t *)op);
	}

	return err;
}

bt_status_t btif_audio_stream_enable(struct bt_audio_chan **chans,
				uint8_t num_chans, uint32_t contexts)
{
	return stream_op_contexts(chans, num_chans, contexts,
				BTSRV_MSG_ID_LEA_STREAM_ENABLE);
}

bt_status_t btif_audio_stream_disble(struct bt_audio_chan **chans, uint8_t num_chans)
{
	return stream_op(chans, num_chans, BTSRV_MSG_ID_LEA_STREAM_DISBLE);
}

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE

bt_status_t btif_audio_source_stream_set(struct bt_audio_chan **chans,
				uint8_t num_chans, io_stream_t stream,
				uint32_t locations)
{
	uint16_t len = sizeof(struct btsrv_audio_stream_op_set_loc);
	struct btsrv_audio_stream_op_set_loc *op;
	uint8_t i;
	bt_status_t err;

	len += num_chans * sizeof(struct bt_audio_chan *);

	op = (struct btsrv_audio_stream_op_set_loc *)btsrv_message_alloc(len);
	if (!op) {
		return BT_STATUS_FAIL;
	}

	op->stream = stream;
	op->locations = locations;
	op->num_chans = num_chans;
	for (i = 0; i < num_chans; i++) {
		op->chans[i] = chans[i];
	}

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_STREAM_SOURCE_SET, (uint8_t *)op, len);
	if (err) {
		btsrv_message_free((uint8_t *)op);
	}

	return err;
}

bt_status_t btif_audio_sink_stream_set(struct bt_audio_chan *chan,
				io_stream_t stream)
{
	struct btsrv_audio_stream_op_set op = {
		.chan = chan,
		.stream = stream,
	};

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_SET, (uint8_t *)(&op), sizeof(op));
}

#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

bt_status_t btif_audio_sink_stream_start(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	return stream_op(chans, num_chans, BTSRV_MSG_ID_LEA_STREAM_START);
}

bt_status_t btif_audio_sink_stream_stop(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	return stream_op(chans, num_chans, BTSRV_MSG_ID_LEA_STREAM_STOP);
}

bt_status_t btif_audio_stream_update(struct bt_audio_chan **chans,
				uint8_t num_chans, uint32_t contexts)
{
	return stream_op_contexts(chans, num_chans, contexts,
				BTSRV_MSG_ID_LEA_STREAM_UPDATE);
}

bt_status_t btif_audio_stream_release(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	return stream_op(chans, num_chans, BTSRV_MSG_ID_LEA_STREAM_RELEASE);
}

bt_status_t btif_audio_stream_released(struct bt_audio_chan *chan)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_RELEASED, (uint8_t *)chan, sizeof(struct bt_audio_chan));
}

bt_status_t btif_audio_stream_disconnect(struct bt_audio_chan **chans,
				uint8_t num_chans)
{
	return stream_op(chans, num_chans, BTSRV_MSG_ID_LEA_STREAM_DISCONNECT);
}

void *btif_audio_stream_bandwidth_alloc(struct bt_audio_qoss *qoss)
{
	return btsrv_ascs_bandwidth_alloc(qoss);
}

bt_status_t btif_audio_stream_bandwidth_free(void *cig_handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_BANDWIDTH_FREE, (uint8_t *)(&cig_handle), sizeof(cig_handle));
}

int btif_audio_stream_cb_register(struct bt_audio_stream_cb *cb)
{
	return btsrv_ascs_stream_cb_register(cb);
}

bt_status_t btif_audio_stream_set_tws_sync_cb_offset(struct bt_audio_chan *chan,int32_t offset_from_syncdelay)
{
	struct btsrv_audio_stream_op_set_offset op = {
		.chan = *chan,
		.offset_from_syncdelay = offset_from_syncdelay,
	};

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_STREAM_SET_TWS_SYNC_CB_OFFSET, (uint8_t *)(&op), sizeof(op));
}

bt_status_t btif_audio_volume_up(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VOLUME_UP, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_volume_down(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VOLUME_DOWN, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_volume_set(uint16_t handle, uint8_t value)
{
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	bt_status_t err = BT_STATUS_SUCCESS;

	buf = btsrv_message_alloc(sizeof(handle) + sizeof(value));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(handle));
	offset += sizeof(handle);
	bt_mem_cpy(&buf[offset], (uint8_t *)&value, sizeof(value));
	offset += sizeof(value);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_VOLUME_SET, buf, offset);
	if (err) {
		btsrv_message_free(buf);
	}

	return err;
}

bt_status_t btif_audio_volume_mute(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VOLUME_MUTE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_volume_unmute(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VOLUME_UNMUTE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_volume_unmute_up(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VOLUME_UNMUTE_UP, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_volume_unmute_down(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VOLUME_UNMUTE_DOWN, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_mic_mute(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MIC_MUTE, (uint8_t *)(&handle), sizeof(handle));
}
bt_status_t btif_audio_mic_unmute(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MIC_UNMUTE, (uint8_t *)(&handle), sizeof(handle));
}

int btif_mics_mute_get(uint16_t handle)
{
	return btsrv_mics_mute_get(handle);
}

bt_status_t btif_audio_mic_mute_disable(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MIC_MUTE_DISABLE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_mic_gain_set(uint16_t handle, uint8_t value)
{
	uint8_t *buf = NULL;
	uint8_t offset = 0;
	bt_status_t err = BT_STATUS_SUCCESS;

	buf = btsrv_message_alloc(sizeof(handle) + sizeof(value));
	bt_mem_cpy(&buf[offset], (uint8_t *)&handle, sizeof(handle));
	offset += sizeof(handle);
	bt_mem_cpy(&buf[offset], (uint8_t *)&value, sizeof(value));
	offset += sizeof(value);

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_MIC_GAIN_SET, buf, offset);
	if (err) {
		btsrv_message_free(buf);
	}

	return err;
}

bt_status_t btif_mcs_media_state_get(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_GET_MCS_STATE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_play(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_PLAY, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_pause(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_PAUSE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_fast_rewind(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_FAST_REWIND, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_fast_forward(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_FAST_FORWARD, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_stop(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_STOP, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_play_prev(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_PLAY_PREV, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_audio_media_play_next(uint16_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_MEDIA_PLAY_NEXT, (uint8_t *)(&handle), sizeof(handle));
}

int btif_audio_conn_max_len(uint16_t handle)
{
	return btsrv_audio_conn_max_len(handle);
}

bt_status_t btif_audio_vnd_register_rx_cb(uint16_t handle, bt_audio_vnd_rx_cb rx_cb)
{
	struct btsrv_audio_vnd_cb cb = {
		.handle = handle,
		.rx_cb = rx_cb,
	};

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_VND_CB_REGISTER, (uint8_t *)(&cb), sizeof(cb));
}

int btif_audio_vnd_send(uint16_t handle, uint8_t *buf, uint16_t len)
{
	return btsrv_audio_vnd_send(handle, buf, len);
}

int btif_audio_adv_cb_register(bt_audio_adv_cb start, bt_audio_adv_cb stop)
{
	struct btsrv_audio_adv_cb cb = {
		.start = start,
		.stop = stop,
	};

	return btsrv_audio_adv_cb_register(&cb);
}

int btif_audio_start_adv(void)
{
	return btsrv_audio_start_adv();
}

int btif_audio_stop_adv(void)
{
	return btsrv_audio_stop_adv();
}

bt_status_t btif_audio_call_originate(uint16_t handle, uint8_t *remote_uri)
{
	struct btsrv_audio_call_originate_op op;

	op.handle = handle;
	strncpy(op.uri, remote_uri, BT_AUDIO_CALL_URI_LEN - 1);

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_CALL_ORIGINATE, (uint8_t *)(&op), sizeof(op));
}

bt_status_t btif_audio_call_accept(struct bt_audio_call *call)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_CALL_ACCEPT, (uint8_t *)call, sizeof(*call));
}

bt_status_t btif_audio_call_hold(struct bt_audio_call *call)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_CALL_HOLD, (uint8_t *)call, sizeof(*call));
}

bt_status_t btif_audio_call_retrieve(struct bt_audio_call *call)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_CALL_RETRIEVE, (uint8_t *)call, sizeof(*call));
}

bt_status_t btif_audio_call_terminate(struct bt_audio_call *call)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_CALL_TERMINATE, (uint8_t *)call, sizeof(*call));
}

int btif_audio_call_read_tbs_chrc(struct bt_conn *conn, uint8_t chrc_type)
{
	return call_cli_read_tbs_chrc(conn, chrc_type);
}

int btif_audio_call_set_strength_report_interval(struct bt_conn *conn, uint8_t interval, bool with_rsp)
{
	return call_cli_set_strength_report_interval(conn, interval, with_rsp);
}

/* call control as central */
int btif_audio_call_control_operation(struct bt_audio_call *call, uint8_t opcode)
{
	return btsrv_tbs_cli_control_operation(call, opcode);
}

int btif_audio_call_remote_originate(uint8_t *uri)
{
	return btsrv_tbs_remote_originate(uri);
}

int btif_audio_call_remote_alerting(struct bt_audio_call *call)
{
	return btsrv_tbs_remote_alerting(call);
}

int btif_audio_call_remote_accept(struct bt_audio_call *call)
{
	return btsrv_tbs_remote_accept(call);
}

int btif_audio_call_remote_hold(struct bt_audio_call *call)
{
	return btsrv_tbs_remote_hold(call);
}

int btif_audio_call_remote_retrieve(struct bt_audio_call *call)
{
	return btsrv_tbs_remote_retrieve(call);
}

int btif_audio_call_srv_terminate(struct bt_audio_call *call, uint8_t reason)
{
	return btsrv_tbs_gateway_terminate(call, reason);
}

int btif_audio_call_srv_originate(uint8_t *uri)
{
	return btsrv_tbs_gateway_originate(uri);
}

int btif_audio_call_set_target_uri(struct bt_audio_call *call, uint8_t *uri)
{
	return tbs_srv_set_target_uri(call, uri);
}

int btif_audio_call_set_friendly_name(struct bt_audio_call *call, uint8_t *uri)
{
	return tbs_srv_set_friendly_name(call, uri);
}

int btif_audio_call_set_provider(char *provider)
{
	return tbs_srv_set_provider(provider);
}

int btif_audio_call_set_technology(uint8_t technology)
{
	return tbs_srv_set_technology(technology);
}

int btif_audio_call_set_status_flags(uint8_t status)
{
	return tbs_srv_set_status_flags(status);
}

int btif_audio_call_state_notify(void)
{
	return tbs_srv_call_state_notify();
}

int btif_audio_call_srv_accept(struct bt_audio_call *call)
{
	return tbs_srv_accept(call);
}

int btif_audio_call_srv_hold(struct bt_audio_call *call)
{
	return tbs_srv_hold(call);
}

int btif_audio_call_srv_retrieve(struct bt_audio_call *call)
{
	return tbs_srv_retrieve(call);
}

uint16_t btif_audio_get_local_tmas_role(void)
{
	return tmas_srv_get_local_tmas_role();
}

uint8_t btif_audio_get_loc_gmas_role(void)
{
	return gmas_srv_get_loc_role();
}

int btif_broadcast_scan_param_init(struct bt_le_scan_param *param)
{
	return btsrv_broadcast_scan_param_init(param);
}

bt_status_t btif_broadcast_scan_start(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_BRDCST_SCAN_START, NULL, 0);
}

bt_status_t btif_broadcast_scan_stop(void)
{
	return btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_BRDCST_SCAN_STOP, NULL, 0);
}

int btif_broadcast_source_create(struct bt_broadcast_source_create_param *param)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_source_create(param);
#else
	return -1;
#endif
}

bt_status_t btif_broadcast_source_reconfig(uint32_t handle,
				struct bt_broadcast_qos *qos,
				uint8_t num_subgroups,
				struct bt_broadcast_subgroup *subgroup)
{
	struct btsrv_broadcast_reconfig_param *param;
	struct bt_broadcast_subgroup *tmp;
	uint8_t i;
	uint16_t len;
	bt_status_t err;

	// TODO: move to bt_manager layer?!
	if (!qos && !(num_subgroups && subgroup)) {
		return BT_STATUS_INVALID_PARAM;
	}

	len = sizeof(struct btsrv_broadcast_reconfig_param);

	for (i = 0; i < num_subgroups; i++) {
		tmp = &subgroup[i];
		len += sizeof(struct bt_broadcast_subgroup);
		len += tmp->num_bis * sizeof(struct bt_broadcast_bis);
	}

	param = (struct btsrv_broadcast_reconfig_param *)btsrv_message_alloc(len);
	if (!param) {
		return BT_STATUS_OOM;
	}

	param->handle = handle;

	if (num_subgroups && subgroup) {
		param->codec_valid = 1;
		param->num_subgroups = num_subgroups;
		len -= sizeof(struct btsrv_broadcast_reconfig_param);
		bt_mem_cpy(param->subgroup, subgroup, len);
	} else {
		param->codec_valid = 0;
	}

	if (qos) {
		param->qos_valid = 1;
		bt_mem_cpy(&param->qos, qos, sizeof(*qos));
	} else {
		param->qos_valid = 0;
	} 

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_BRDCST_SRC_RECONFIG, (uint8_t *)param, len);
	if (err) {
		btsrv_message_free((uint8_t *)param);
	}
	return err;
}

#if 0
bt_status_t btif_broadcast_source_update(struct bt_audio_chan **chans,
				uint8_t num_chans, uint16_t contexts,
				uint32_t language)
{
	uint16_t len = sizeof(struct btsrv_broadcast_update_param);
	struct btsrv_broadcast_update_param *param;
	uint8_t i;
	bt_status_t err;

	len += num_chans * sizeof(struct bt_audio_chan *);

	param = (struct btsrv_broadcast_update_param *)btsrv_message_alloc(len);
	if (!param) {
		return -ENOMEM;
	}

	param->language = language;
	param->contexts = contexts;
	param->num_chans = num_chans;
	for (i = 0; i < num_chans; i++) {
		param->chans[i] = chans[i];
	}

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_BRDCST_SRC_UPDATE, (uint8_t *)param, len);
	if (err) {
		btsrv_message_free((uint8_t *)param);
	}

	return err;
}
#else
// TODO: it can only update for a subgroup!!!
bt_status_t btif_broadcast_source_update(struct bt_broadcast_chan *chan,
				uint16_t contexts, uint32_t language)
{
	uint16_t len = sizeof(struct btsrv_broadcast_update_param);
	struct btsrv_broadcast_update_param *param;
	bt_status_t err;

	param = (struct btsrv_broadcast_update_param *)btsrv_message_alloc(len);
	if (!param) {
		return BT_STATUS_OOM;
	}

	param->handle = chan->handle;
	param->id = chan->id;
	param->language = language;
	param->contexts = contexts;

	err = btsrv_message_send(BTSRV_MSG_MODULE_LEA, BTSRV_MSG_ID_LEA_BRDCST_SRC_UPDATE, (uint8_t *)param, len);
	if (err) {
		btsrv_message_free((uint8_t *)param);
	}

	return err;
}
#endif

// TODO: support broadcast start/stop controlled by app_layer

// TODO: handle or struct bt_broadcast_chan *chan???
bt_status_t btif_broadcast_source_enable(uint32_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_SRC_ENABLE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_broadcast_source_disable(uint32_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_SRC_DISABLE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_broadcast_source_release(uint32_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_SRC_RELEASE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_broadcast_source_start_adv(uint32_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_ADV_START, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_broadcast_source_stop_adv(uint32_t handle)
{
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_ADV_STOP, (uint8_t *)(&handle), sizeof(handle));
}



#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
int btif_broadcast_source_stream_set(struct bt_broadcast_chan *chan,
				io_stream_t stream)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_source_stream_set(chan, stream);
#else
	return -1;
#endif
}
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

int btif_broadcast_source_ext_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_source_ext_adv_send(handle, buf, len, type);
#else
	return -1;
#endif
}

int btif_broadcast_source_per_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_source_per_adv_send(handle, buf, len, type);
#else
	return -1;
#endif
}

int btif_broadcast_sink_sync(uint32_t handle, uint32_t bis_indexes,
				const uint8_t broadcast_code[16])
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_sink_sync(handle, bis_indexes, broadcast_code);
#else
	return -1;
#endif
}

bt_status_t btif_broadcast_sink_release(uint32_t handle)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_SNK_RELEASE, (uint8_t *)(&handle), sizeof(handle));
#else
	return -1;
#endif
}

#ifdef CONFIG_BT_HOST_AUDIO_STREAM_ENABLE
int btif_broadcast_sink_stream_set(struct bt_broadcast_chan *chan,
				io_stream_t stream)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_sink_stream_set(chan, stream);
#else
	return -1;
#endif
}
#endif /*CONFIG_BT_HOST_AUDIO_STREAM_ENABLE*/

int btif_broadcast_sink_register_ext_rx_cb(bt_broadcast_vnd_rx_cb cb)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_sink_register_ext_rx_cb(cb);
#else
	return -1;
#endif

}

int btif_broadcast_sink_register_per_rx_cb(uint32_t handle,
				bt_broadcast_vnd_rx_cb cb)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_sink_register_per_rx_cb(handle, cb);
#else
	return -1;
#endif

}

int btif_broadcast_sink_sync_loacations(uint32_t loacations)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_sink_sync_loacations(loacations);
#else
	return -1;
#endif	
}

int btif_broadcast_filter_local_name(uint8_t *name)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_filter_local_name(name);
#else
		return -1;
#endif

}

int btif_broadcast_filter_broadcast_name(uint8_t *name)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_filter_broadcast_name(name);
#else
		return -1;
#endif
}

int btif_broadcast_filter_broadcast_id(uint32_t id)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_filter_broadcast_id(id);
#else
		return -1;
#endif

}

int btif_broadcast_filter_company_id(uint32_t id)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_filter_company_id(id);
#else
		return -1;
#endif
}

int btif_broadcast_filter_uuid16(uint16_t value)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_filter_uuid16(value);
#else
	return -1;
#endif
}

int btif_broadcast_filter_rssi(int8_t rssi)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_filter_rssi(rssi);
#else
	return -1;
#endif
}


int btif_broadcast_register_scan_filter_cb(bt_broadcast_scan_filter_cb cb)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_register_scan_filter_cb(cb);
#else
	return -1;
#endif
}


int btif_broadcast_set_sync_handle(btsrv_le_pa_sync_handle_t sync_handle)
{
#ifdef	CONFIG_BT_AUDIO_BROADCAST
	return btsrv_broadcast_set_sync_handle(sync_handle);
#else
	return -1;
#endif
}

int btif_broadcast_sink_sync_pa(void)	// TODO:
{
	return 0;
}

int btif_broadcast_assistant_xxx(void)
{
	return 0;
}

int btif_broadcast_assistant_scan_start(uint16_t handle)
{
	return 0;
}

int btif_broadcast_assistant_scan_stop(uint16_t handle)
{
	return 0;
}

// TODO: argv enough, what for recv_state???
int btif_broadcast_assistant_add_source(uint16_t handle, uint32_t handle2)
{
	return 0;
}

int btif_broadcast_assistant_modify_source(uint16_t handle, uint32_t handle2)
{
	return 0;
}

int btif_broadcast_assistant_release_source(uint16_t handle, uint32_t handle2)
{
	return 0;
}

int btif_broadcast_assistant_set_code(uint16_t handle, uint32_t handle2,
				uint8_t broadcast_code[16])
{
	return 0;
}



/**********************************************/
int btif_broadcast_delegator_xxx(void)
{
	return 0;
}

int btif_broadcast_stream_cb_register(struct bt_broadcast_stream_cb *cb)
{
	return btsrv_broadcast_stream_cb_register(cb);
}

bt_status_t btif_broadcast_stream_set_media_delay(struct bt_broadcast_chan *chan,
				int32_t delay_us)
{
	struct btsrv_broadcast_stream_op_set_media_delay op;
	op.chan.handle = chan->handle;
	op.chan.id = chan->id;
	op.delay_us = delay_us;

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_SET_MEDIA_DELAY, (uint8_t *)(&op), sizeof(op));
}

bt_status_t btif_broadcast_stream_set_tws_sync_cb_offset(struct bt_broadcast_chan *chan,
				int32_t offset_from_syncdelay)
{
	struct btsrv_broadcast_stream_op_set_offset op = {
		.chan = *chan,
		.offset_from_syncdelay = offset_from_syncdelay,
	};

	return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_SET_TWS_SYNC_CB_OFFSET, (uint8_t *)(&op), sizeof(op));
}

bt_status_t btif_broadcast_pa_set_info_transfer(uint32_t handle)
{
    return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_PA_SET_INFO_TRANSFER, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_broadcast_past_subscribe(uint16_t handle)
{
    return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_PAST_SUBSCRIBE, (uint8_t *)(&handle), sizeof(handle));
}

bt_status_t btif_broadcast_past_unsubscribe(uint16_t handle)
{
    return btsrv_audio_message_send(BTSRV_MSG_ID_LEA_BRDCST_PAST_UNSUBSCRIBE, (uint8_t *)(&handle), sizeof(handle));
}

int btif_cas_set_rank(uint8_t rank)
{
	return btsrv_cas_set_rank(rank);
}

int btif_cas_set_lock(struct bt_conn *conn, uint8_t val)
{
	return btsrv_cas_set_lock(conn, val);
}

int btif_cas_lock_notify(struct bt_conn *conn)
{
	return btsrv_cas_lock_notify(conn);
}

int btif_cas_set_size(uint8_t size)
{
	return btsrv_cas_set_size(size);
}

int btif_pacs_set_sink_loc(uint32_t locations)
{
	return pacs_srv_set_sink_loc(locations);
}

int btif_audio_set_sirk(uint8_t type, uint8_t *sirk_value)
{
	return btsrv_csis_set_sirk(type, sirk_value);
}

int btif_audio_update_rsi(uint8_t **rsi_out)
{
	return btsrv_audio_update_rsi(rsi_out);
}

struct bt_audio_config * btif_audio_get_cfg_param(void)
{
	return btsrv_audio_get_cfg_param();
}

int btif_audio_set_cis_link_background(bool set)
{
	int flags, ret;

	flags = bt_os_thread_set_negative_prio();
	ret = hostif_bt_vs_set_cis_link_background(set);
	bt_os_thread_revert_prio(flags);
	return ret;
}

