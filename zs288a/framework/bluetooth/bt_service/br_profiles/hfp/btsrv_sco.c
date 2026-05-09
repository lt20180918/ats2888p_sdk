/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice sco
 */
#include "btsrv_inner.h"
#include "btsrv_hfp_internal.h"
#include "btsrv_timer.h"

//#define DECODE_PLAYBACK_MCU 1
#define BTSPEECH_SCO_PACKET_SIZE             	(60)   /* bytes  */
#define SCO_EXCEPT_CACHE_SIZE                   (60)
#define SCO_DISCONNECT_TIMER_INTERVAL			(50)	/* 50ms */
#define SCO_MIN_DISCONNECT_INTERVAL_TIME		(300)	/* 300ms */
#define SCO_MAX_RECORD							2
#define SCO_CHECK_DROP_MUTE_FRAME_CNT			(0)
#define BT_INVALID_BT_CLOCK						(0xFFFFFFFF)
#define SCO_RX_CACHE_SIZE                   	(240)
#define SCO_MAX_CONN                            SCO_MAX_RECORD

struct sco_info_record {
	uint16_t frame_cnt;
	uint8_t frame_cached_len;
	uint8_t mute_frame : 1;
	uint8_t check_mute_finish : 1;
	uint32_t first_pkt_clk;
};

typedef struct {
	struct bt_conn *sco_conn;
	struct bt_conn *acl_conn;
	uint8_t wait_disconnect:1;
	uint8_t is_hfp:1;
	uint8_t last_seq_no : 3;
	uint8_t first_frame : 1;
	uint8_t drop_flag : 1;
	uint8_t sco_rx_last_pkg_status_flag;
	uint16_t sco_rx_pkt_cache_len;
	uint8_t *sco_rx_cache;
	uint16_t frame_cnt;
	uint16_t drop_frame;
	uint32_t create_time;
	struct sco_info_record record;
	uint16_t sco_except_cache_len;
	uint8_t *sco_except_cache;
} btsrv_sco_conn_t;

struct btsrv_sco_context_info {
	bt_timer_handle_t sco_disconnect_timer;
	btsrv_sco_conn_t sco_conns[SCO_MAX_CONN];
};

static struct btsrv_sco_context_info sco_context_info;
static struct btsrv_sco_context_info *sco_context;

static void btsrv_sco_handle_audio_data(btsrv_sco_conn_t *srv_sco_conn,  uint8_t* data, uint16_t len)
{
	if (!srv_sco_conn) {
		return;
	}
	if (srv_sco_conn->is_hfp) {
		btsrv_hfp_handle_evt_audio_data(srv_sco_conn->sco_conn, data, len);
	} else {
		//btsrv_hfg_handle_evt_audio_data(srv_sco_conn->sco_conn, data, len);
	}
}

static struct sco_info_record *btsrv_sco_find_record_by_conn(struct bt_conn *conn)
{
	int i;

	if (!sco_context) {
		return NULL;
	}

	for (i = 0; i < SCO_MAX_RECORD; i++) {
		if (sco_context->sco_conns[i].sco_conn == conn) {
			return &sco_context->sco_conns[i].record;
		}
	}

	return NULL;
}

static btsrv_sco_conn_t *btsrv_sco_find_sco_conn(struct bt_conn *sco_conn)
{
	int i;

	if (!sco_context) {
		return NULL;
	}

	for (i = 0; i < SCO_MAX_RECORD; i++) {
		if (sco_context->sco_conns[i].sco_conn == sco_conn) {
			return &sco_context->sco_conns[i];
		}
	}

	return NULL;
}

struct bt_conn* btsrv_hfp_find_acl_conn_by_sco(struct bt_conn* sco_conn)
{
	int i;

	if (!sco_context) {
		return NULL;
	}

	for (i = 0; i < SCO_MAX_RECORD; i++) {
		if (sco_context->sco_conns[i].sco_conn == sco_conn) {
			return sco_context->sco_conns[i].acl_conn;
		}
	}
	return NULL;
}

struct bt_conn* btsrv_hfp_find_sco_conn_by_acl_conn(struct bt_conn* acl_conn)
{
	int i;

	if (!sco_context) {
		return NULL;
	}

	for (i = 0; i < SCO_MAX_RECORD; i++) {
		if (sco_context->sco_conns[i].acl_conn == acl_conn) {
			return sco_context->sco_conns[i].sco_conn;
		}
	}
	return NULL;
}



static btsrv_sco_conn_t *btsrv_sco_free_sco_conn(struct bt_conn *sco_conn)
{
	if (!sco_context) {
		return 0;
	}

	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(sco_conn);

	if (!srv_sco_conn) {
		BT_LOG_ERR("SCO FREE");
		return 0;
	}

	srv_sco_conn->sco_conn = NULL;

	srv_sco_conn->acl_conn = NULL;
	srv_sco_conn->wait_disconnect = 0;
	srv_sco_conn->is_hfp = 0;
	srv_sco_conn->last_seq_no = 0;
	srv_sco_conn->first_frame = 0;
	srv_sco_conn->drop_flag = 0;
	srv_sco_conn->sco_rx_last_pkg_status_flag = 0;
	srv_sco_conn->sco_rx_pkt_cache_len = 0;
	srv_sco_conn->frame_cnt = 0;
	srv_sco_conn->drop_frame = 0;
	srv_sco_conn->create_time = 0;
	srv_sco_conn->sco_except_cache_len = 0;

	return 0;
}



static void _btsrv_sco_connected_cb(struct bt_conn *conn, uint8_t err)
{
	uint8_t type;
	type = hostif_bt_conn_get_type(conn);
	if (type != BT_CONN_TYPE_SCO && type != BT_CONN_TYPE_SCO_SNOOP) {
		return;
	}

	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(NULL);
	if (!srv_sco_conn) {
		BT_LOG_ERR("SCO OOM");
		return;
	}
	BT_LOG_INF("SCO Connected, conn %p, sco_conn: %p", conn, srv_sco_conn);
	srv_sco_conn->sco_conn = conn;
	struct sco_info_record *record = &srv_sco_conn->record;

	if (record) {
		record->frame_cnt = 0;
		record->frame_cached_len = 0;
		record->mute_frame = 0;
		record->check_mute_finish = 0;
		record->first_pkt_clk = BT_INVALID_BT_CLOCK;
	} else {
		BT_LOG_ERR("Not more sco record");
	}

	/* ref for bt servcie process MSG_BTSRV_SCO_CONNECTED,
	 * need unref conn after process MSG_BTSRV_SCO_CONNECTED.
	 */
	hostif_bt_conn_ref(conn);

	uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
	p_conn[0] = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_SCO, BTSRV_MSG_ID_SCO_CONNECTED, (uint8_t *)p_conn, sizeof(void*));
}

static void _btsrv_sco_disconnected_cb(struct bt_conn *conn, uint8_t reason)
{
	uint8_t type;
	struct sco_info_record *record = btsrv_sco_find_record_by_conn(conn);

	type = hostif_bt_conn_get_type(conn);
	if (type != BT_CONN_TYPE_SCO && type != BT_CONN_TYPE_SCO_SNOOP) {
		return;
	}

	if (record) {
		record->frame_cnt = 0;
		record->frame_cached_len = 0;
		record->mute_frame = 0;
		record->check_mute_finish = 0;
		record->first_pkt_clk = BT_INVALID_BT_CLOCK;
	} else {
		BT_LOG_ERR("Sco record not exist");
	}

	BT_LOG_INF("SCO Disconnected, conn %p, sco_conn: %p", conn, btsrv_sco_find_sco_conn(conn));
	/* ref for bt servcie process MSG_BTSRV_SCO_DISCONNECTED,
	 * need unref conn after process MSG_BTSRV_SCO_DISCONNECTED.
	 */
	hostif_bt_conn_ref(conn);
	uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
	p_conn[0] = (uint32_t)conn;
	btsrv_message_send(BTSRV_MSG_MODULE_SCO, BTSRV_MSG_ID_SCO_DISCONNECTED, (uint8_t *)p_conn, sizeof(void*));
}

static int _btsrv_sco_mscb_seq_convert(uint8_t seq)
{
	const uint8_t msbc_head_flag[4] = {0x08, 0x38, 0xc8, 0xf8};
	int i;

	for (i = 0; i < BT_ARRAY_SIZE(msbc_head_flag); i++) {
		if (seq == msbc_head_flag[i]) {
			return i;
		}
	}
	return -1;
}

#ifdef DECODE_PLAYBACK_MCU
static int _btsrv_sco_insert_package(struct bt_conn *conn, uint8_t *data, uint8_t len, int num)
{
	BT_LOG_INF("lost %d packages", num);
	btsrv_sco_conn_t* sco_conn = btsrv_sco_find_sco_conn(conn);
	while (num > 0) {
		data[0] = 0;
		data[1] = 1;
		btsrv_sco_handle_audio_data(conn, data, len);
		if (sco_conn) {
			sco_conn->last_seq_no = (sco_conn->last_seq_no & 0x03) + 1;
		}
		num--;
	}
	return 0;
}
#endif

static int _btsrv_find_really_msbc_pkt(btsrv_sco_conn_t* sco_conn, uint8_t *data_buf, uint16_t pkt_length)
{
    uint8_t i;
    uint8_t valid_len;
    uint8_t remain_len;

    for(i=3; i < (pkt_length - 2); i++)
    {
        if((data_buf[i] == 0xad) && (data_buf[i+1] == 0x00) && (data_buf[i+2] == 0x00))
        {
            remain_len = i - 2;
            valid_len = pkt_length - i + 2;
            bt_mem_cpy(sco_conn->sco_except_cache + sco_conn->sco_except_cache_len, (uint8_t *)&data_buf[i-2], valid_len);
			sco_conn->sco_except_cache_len += valid_len;
            //bt_printf("get flag:%d_%d\n", remain_len, valid_len);
            return 0;
        }
    }

    return -1;
}

static int _btsrv_read_msbc_pkt(btsrv_sco_conn_t* sco_conn, uint8_t *data, uint16_t pkt_length)
{
    int ret = -1;
	if((data[2] == 0xad) && (data[3] == 0x00) && (data[4] == 0x00))
	{
		sco_conn->sco_except_cache_len = 0;
		ret = 0;
		goto exit;
	}

	//bt_printf("wrong head:%d_%d\n", pkt_length, sco_context->sco_except_cache_len);
	if (sco_conn->sco_except_cache_len > 0) {
		uint8_t remain_len;
		uint8_t start_len;
		uint8_t temp_buf[120];

		bt_mem_set(temp_buf, 0, 120);
		start_len = sco_conn->sco_except_cache_len;
		remain_len = pkt_length - sco_conn->sco_except_cache_len;

		bt_mem_cpy(temp_buf, sco_conn->sco_except_cache, sco_conn->sco_except_cache_len);
		sco_conn->sco_except_cache_len = 0;

		bt_mem_cpy(&temp_buf[start_len], data, remain_len);
		//printf("get pkt:%d_%d\n", remain_len, start_len);
		_btsrv_find_really_msbc_pkt(sco_conn, data, pkt_length);
		bt_mem_cpy(data, temp_buf, pkt_length);
		ret = 0;

		goto exit;
	}

	if (_btsrv_find_really_msbc_pkt(sco_conn, data, pkt_length) < 0) {
		//bt_printf("wrong pkt:%d\n", pkt_length);
		bt_mem_set(data, 0, pkt_length);
		ret = 0;
	}

exit:
	return ret;
}

static void _btsrv_sco_convert_data_to_media(struct bt_conn *conn, uint8_t *data, uint8_t len, uint8_t pkg_flag, uint8_t codec_id)
{
	uint16_t seq_no = 0;
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);

	if (len != BTSPEECH_SCO_PACKET_SIZE) {
		BT_LOG_ERR("len error %d codec_id %d\n", len, codec_id);
		return;
	}

	if (codec_id == BT_CODEC_ID_MSBC) {
		if (pkg_flag) {
			seq_no = (srv_sco_conn->last_seq_no & 0x03) + 1;
		} else if (data[1] == 0) {
			pkg_flag = 1;
		} else {
			seq_no = _btsrv_sco_mscb_seq_convert(data[1]) + 1;
		}
	} else {
		seq_no = (srv_sco_conn->last_seq_no & 0x03) + 1;
	}

#ifdef DECODE_PLAYBACK_MCU
	if (codec_id == BT_CODEC_ID_MSBC) {
		if (audiolcy_is_low_latency_mode()) {
			if (srv_sco_conn->first_frame) {
				_btsrv_sco_insert_package(conn, data, len, 2);
				srv_sco_conn->first_frame = 0;
				srv_sco_conn->drop_frame = 2;
			} else if(srv_sco_conn->drop_frame != 0){
				if(srv_sco_conn->drop_flag) {
					srv_sco_conn->drop_frame--;
					srv_sco_conn->drop_flag = 0;
					return;
				} else {
					srv_sco_conn->drop_flag = 1;
				}
			}
		}
		data[0] = 0;
		data[1] = pkg_flag;
		btsrv_sco_handle_audio_data(srv_sco_conn, data, BTSPEECH_SCO_PACKET_SIZE);
	} else {
		uint8_t send_data[62];

		send_data[0] = 0;
		send_data[1] = pkg_flag;
		bt_mem_cpy(&send_data[2], data, BTSPEECH_SCO_PACKET_SIZE);
		btsrv_sco_handle_audio_data(srv_sco_conn, send_data, sizeof(send_data));
	}
#else
	if (codec_id == BT_CODEC_ID_MSBC) {
		uint8_t send_data[68];
		uint16_t offset = 0;

		*(uint16_t *)&send_data[offset] = pkg_flag;
		offset += 2;

		*(uint16_t *)&send_data[offset] = srv_sco_conn->frame_cnt;
		offset += 2;

		*(uint16_t *)&send_data[offset]= len - 2;
		offset += 2;

		*(uint16_t *)&send_data[offset]= 2;
		offset += 2;

		bt_mem_cpy(&send_data[offset], &data[2], len - 2);
		btsrv_sco_handle_audio_data(srv_sco_conn, send_data, sizeof(send_data));
	} else {
		uint8_t send_data[68];
		uint16_t offset = 0;

		*(uint16_t *)&send_data[offset] = pkg_flag;
		offset += 2;

		*(uint16_t *)&send_data[offset] = srv_sco_conn->frame_cnt;
		offset += 2;

		*(uint16_t *)&send_data[offset]= len;
		offset += 2;

		*(uint16_t *)&send_data[offset]= 0;
		offset += 2;

		bt_mem_cpy(&send_data[offset], data, len);
		/* print_buffer((void *)send_data, 1, sizeof(send_data), 16, -1); */
		btsrv_sco_handle_audio_data(srv_sco_conn, send_data, sizeof(send_data));
	}
#endif
	srv_sco_conn->last_seq_no = seq_no;
}

static void _btsrv_sco_save_data_to_cache(struct bt_conn *conn, uint8_t *data, uint8_t len, uint8_t pkg_status_flag, uint8_t codec_id)
{
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);
	if (!srv_sco_conn->sco_rx_cache) {
		BT_LOG_ERR("Drop sco data");
		return;
	}

#if 0
	if (codec_id == BT_CODEC_ID_MSBC) {
		if (sco_context->sco_rx_pkt_cache_len != 0 && _btsrv_sco_mscb_seq_convert(data[1]) >= 0) {
			sco_context->sco_rx_pkt_cache_len = 0;
		} else if (sco_context->sco_rx_pkt_cache_len == 0 &&  _btsrv_sco_mscb_seq_convert(data[1]) < 0) {
			return;
		}
	}
#endif

	if (srv_sco_conn->sco_rx_pkt_cache_len != 0) {
		if (pkg_status_flag == 0 && srv_sco_conn->sco_rx_last_pkg_status_flag == 0) {
			bt_mem_cpy(srv_sco_conn->sco_rx_cache + srv_sco_conn->sco_rx_pkt_cache_len, data, len);
			srv_sco_conn->sco_rx_last_pkg_status_flag = pkg_status_flag;
		} else {
			if (srv_sco_conn->sco_rx_last_pkg_status_flag == 0) {
				bt_mem_set(srv_sco_conn->sco_rx_cache, 0, srv_sco_conn->sco_rx_pkt_cache_len);
			}
			bt_mem_set(srv_sco_conn->sco_rx_cache + srv_sco_conn->sco_rx_pkt_cache_len, 0, len);
			srv_sco_conn->sco_rx_last_pkg_status_flag = pkg_status_flag;
			pkg_status_flag = 1;
		}
	} else {
		if (pkg_status_flag == 0) {
			bt_mem_cpy(srv_sco_conn->sco_rx_cache + srv_sco_conn->sco_rx_pkt_cache_len, data, len);
		} else {
			bt_mem_set(srv_sco_conn->sco_rx_cache, 0, len);
		}
		srv_sco_conn->sco_rx_last_pkg_status_flag = pkg_status_flag;
	}

	srv_sco_conn->sco_rx_pkt_cache_len += len;

	while (srv_sco_conn->sco_rx_pkt_cache_len >= BTSPEECH_SCO_PACKET_SIZE) {
	    int ret = 0;
		if (codec_id == BT_CODEC_ID_MSBC) {
			ret = _btsrv_read_msbc_pkt(srv_sco_conn, srv_sco_conn->sco_rx_cache, BTSPEECH_SCO_PACKET_SIZE);
			if (ret) {
				bt_mem_set(srv_sco_conn->sco_rx_cache, 0, BTSPEECH_SCO_PACKET_SIZE);
				pkg_status_flag = 1;
				ret = 0;
			}
		}

		if (ret == 0) {
			_btsrv_sco_convert_data_to_media(conn, srv_sco_conn->sco_rx_cache, BTSPEECH_SCO_PACKET_SIZE, pkg_status_flag, codec_id);
		}
		srv_sco_conn->sco_rx_pkt_cache_len -= BTSPEECH_SCO_PACKET_SIZE;
		bt_mem_cpy(srv_sco_conn->sco_rx_cache, srv_sco_conn->sco_rx_cache + BTSPEECH_SCO_PACKET_SIZE, srv_sco_conn->sco_rx_pkt_cache_len);
	}
}

#ifdef CONFIG_DEBUG_DATA_RATE
static inline void _btsrv_sco_debug_data_rate(struct bt_conn *conn, uint8_t len, uint8_t pkg_flag)
{
	static int start_time_stamp;
	static int received_data;
	static int frame_cnt;
	static int err_frame_cnt;

	if (!start_time_stamp) {
		received_data = 0;
		start_time_stamp = bt_os_get_hw_clock();
	}
	received_data += len;
	frame_cnt++;
	if (pkg_flag) {
		err_frame_cnt++;
	}
	if ((bt_os_get_hw_clock() - start_time_stamp) > 5 * bt_os_get_hw_clock_frequency()) {
		if (start_time_stamp != 0) {
			BT_LOG_INF("hdl 0x%x, sco data rate: %d b/s frame cnt (%d / %d) error rate %d %%",
					hostif_bt_conn_get_handle(conn),
					received_data / 5, err_frame_cnt, frame_cnt, err_frame_cnt * 100 / frame_cnt);
		}
		frame_cnt = 0;
		err_frame_cnt = 0;
		received_data = 0;
		start_time_stamp = bt_os_get_hw_clock();
	}
}
#endif

static bool _btsrv_sco_check_mute_frame(uint8_t *data, uint8_t len)
{
	if (data[6] == 0 && data[7] == 0 && data[8] == 0 && data[9] == 0) {
		return true;
	}
	return false;
}

static void _btsrv_sco_data_avaliable_cb(struct bt_conn *conn, uint8_t *data, uint8_t len, uint8_t pkg_flag)
{
	uint8_t codec_id = 0;
	struct bt_conn *base_conn = NULL;
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);
	if (!srv_sco_conn) {
		BT_LOG_ERR("No this sco");
		return;
	}
	base_conn = srv_sco_conn->acl_conn;
	struct sco_info_record *record = &srv_sco_conn->record;

	if (record) {
		record->frame_cached_len += len;
		if (record->frame_cached_len >= BTSPEECH_SCO_PACKET_SIZE) {
			record->frame_cnt++;
			record->frame_cached_len -= BTSPEECH_SCO_PACKET_SIZE;
		}

		if (record->frame_cnt < SCO_CHECK_DROP_MUTE_FRAME_CNT && !record->check_mute_finish) {
			if (!record->mute_frame) {
				if (_btsrv_sco_check_mute_frame(data, len)) {
					record->mute_frame = 1;
				} else {
					BT_LOG_DBG("drop frame %d", record->frame_cnt);
					return;
				}
			} else {
				if (!_btsrv_sco_check_mute_frame(data, len)) {
					pkg_flag = 1;
					BT_LOG_INF("fill zero  %d", record->frame_cnt);
				}
			}
		} else {
			record->check_mute_finish = 1;
		}
	} else {
		BT_LOG_ERR("Can't find Sco record for conn 0x%x", hostif_bt_conn_get_handle(conn));
	}

	if (!base_conn /*|| (base_conn != btsrv_rdm_get_tws_by_role(BTSRV_TWS_MASTER)
		 && base_conn != btsrv_rdm_get_tws_by_role(BTSRV_TWS_SLAVE))*/) {
		return;
	}

#ifdef CONFIG_SUPPORT_SNOOP_LINK_TWS
	if (srv_sco_conn->sco_conn != conn) {
		return;
	}
#else
	if(base_conn == btsrv_rdm_get_tws_by_role(BTSRV_TWS_MASTER) && srv_sco_conn->sco_conn){
		#ifdef CONFIG_TWS
		btsrv_event_notify_malloc(MSG_BTSRV_TWS, MSG_BTSRV_TWS_SCO_DATA, data, len, len);
		#endif
		return;
	}
#endif
	if (btsrv_hfp_is_hfp_role(base_conn)) {
		codec_id = btsrv_hfp_get_codec_id(base_conn);
	} else {
		//TODO
		//codec_id = btsrv_hfg_get_codec_id(base_conn);
	}
	if (codec_id != BT_CODEC_ID_MSBC && codec_id != BT_CODEC_ID_CVSD && codec_id != BT_CODEC_ID_LC3_SWB) {
		BT_LOG_ERR("error codec id %d\n", codec_id);
		return;
	}

	if (record) {
		srv_sco_conn->frame_cnt = record->frame_cnt;
	} else {
		srv_sco_conn->frame_cnt++;
	}

#ifdef CONFIG_DEBUG_DATA_RATE
	_btsrv_sco_debug_data_rate(conn, len, pkg_flag);
#endif

	if (len == BTSPEECH_SCO_PACKET_SIZE) {
		int ret = 0;

		if (codec_id == BT_CODEC_ID_MSBC) {
			ret = _btsrv_read_msbc_pkt(srv_sco_conn, data, len);
			if (ret) {
				bt_mem_set(data, 0, len);
				pkg_flag = 1;
				ret = 0;
			}
		}

		if (ret == 0) {
			_btsrv_sco_convert_data_to_media(conn, data, len, pkg_flag, codec_id);
		}
	} else {
		_btsrv_sco_save_data_to_cache(conn, data, len, pkg_flag, codec_id);
	}
}

static struct bt_conn_cb sco_conn_callbacks = {
	.connected = _btsrv_sco_connected_cb,
	.disconnected = _btsrv_sco_disconnected_cb,
	.rx_sco_data = _btsrv_sco_data_avaliable_cb,
};

/* The reason used sco_disconnect_timer
 * In btcall state, fast switch on/off phone audio(hfp profile) on phone,
 * when sco create less than 300ms, and do disconnect sco, will failed to disconnect sco,
 * add sco_disconnect_timer do disconnect sco when sco connected large than 300ms.
 */
static void btsrv_sco_start_stop_disconnect_timer(uint8_t start)
{
	if (start) {
		if (!bt_timer_is_exist(sco_context->sco_disconnect_timer)) {
			bt_timer_start(sco_context->sco_disconnect_timer, SCO_DISCONNECT_TIMER_INTERVAL, true);
		}
	} else {
		if (bt_timer_is_exist(sco_context->sco_disconnect_timer)) {
			bt_timer_stop(sco_context->sco_disconnect_timer);
		}
	}
}

static void btsrv_sco_disconnect_timer_handler(void* user_data)
{
	int need_timer = 0;

	uint32_t creat_time;
	struct bt_conn *sco_conn;
	int err;

	for (uint8_t i = 0; i < SCO_MAX_RECORD; i++) {
		if (!sco_context->sco_conns[i].sco_conn) {
			continue;
		}
		btsrv_sco_conn_t* srv_sco_conn = &sco_context->sco_conns[i];
		if (srv_sco_conn->wait_disconnect) {
			need_timer = 1;

			/*sco snoop disconneted, disconnect sco*/
			if (btsrv_rdm_get_sco_snoop_disconnecting(srv_sco_conn->acl_conn)){
				srv_sco_conn->wait_disconnect = 0;
				btsrv_rdm_set_sco_snoop_disconnecting(srv_sco_conn->acl_conn, 0);
				sco_conn = srv_sco_conn->sco_conn;

				if (sco_conn) {
					err = hostif_bt_conn_disconnect(sco_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
					if (!err) {
						BT_LOG_ERR("disconn sco failed %d", err);
					}
				}
				return;
			}
			creat_time = srv_sco_conn->create_time;
			if ((bt_os_get_system_uptime() - creat_time) > SCO_MIN_DISCONNECT_INTERVAL_TIME) {
				srv_sco_conn->wait_disconnect = 0;
				sco_conn = srv_sco_conn->sco_conn;

				if (sco_conn) {
					err = hostif_bt_conn_disconnect(sco_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
					BT_LOG_INF("Timeout do disconnect sco err %d", err);
				}
			}
		}
	}
	if (!need_timer) {
		btsrv_sco_start_stop_disconnect_timer(0);
	}
}

void btsrv_sco_disconnect(struct bt_conn *sco_conn)
{
	uint32_t creat_time, diff;
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(sco_conn);
	if (srv_sco_conn) {
		creat_time = srv_sco_conn->create_time;
		diff = bt_os_get_system_uptime() - creat_time;

		if (creat_time > 0 && diff > SCO_MIN_DISCONNECT_INTERVAL_TIME) {

#ifdef CONFIG_SUPPORT_SNOOP_LINK_TWS
			/*first disconnect sco snoop*/
			if (btsrv_tws_delete_sync_snoop_link(sco_conn) == 0){
				BT_LOG_INF("Disconnect sco snoop");
				btsrv_rdm_set_sco_snoop_disconnecting(br_conn, 1);
				srv_sco_conn->wait_disconnect = 1;
				btsrv_sco_start_stop_disconnect_timer(1);
				return;
			}
#endif
			srv_sco_conn->wait_disconnect = 0;
			int err = hostif_bt_conn_disconnect(sco_conn, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
			BT_LOG_INF("Disconnect sco err %d", err);
		} else {
			BT_LOG_INF("Delay disconnect sco");
			srv_sco_conn->wait_disconnect = 1;
			btsrv_sco_start_stop_disconnect_timer(1);
		}
	}
}

static void _btsrv_sco_connected(struct bt_conn *conn)
{
	struct bt_conn *acl_conn;
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);

	if (srv_sco_conn == NULL) {
		BT_LOG_WRN("Not br conn for sco");
		return;
	}

	if (sco_context) {
		acl_conn = hostif_bt_conn_get_acl_conn_by_sco(conn);
		if (!acl_conn) {
			BT_LOG_WRN("ACL Conn is null, disconnected in stack!");
			btsrv_sco_free_sco_conn(srv_sco_conn->sco_conn);
			return;
		}
		srv_sco_conn->sco_conn = hostif_bt_conn_ref(conn);
		srv_sco_conn->acl_conn = acl_conn;
		srv_sco_conn->create_time = bt_os_get_system_uptime();

		if (btsrv_hfp_is_hfp_role(acl_conn)) {
			srv_sco_conn->is_hfp = 1;
			btsrv_hfp_handle_evt_audio_connected(acl_conn, srv_sco_conn->sco_conn);
		} else {
			//btsrv_hfp_ag_proc_event(acl_conn, BTSRV_HFP_EVENT_SCO_ESTABLISHED);
		}

		BT_LOG_INF("sco_conn 0x%x", hostif_bt_conn_get_handle(conn));

		btsrv_tws_active_sco_disconnected();
		BT_LOG_INF("New sco_conn 0x%x", hostif_bt_conn_get_handle(conn));

		srv_sco_conn->sco_rx_last_pkg_status_flag = 0;
		srv_sco_conn->sco_rx_pkt_cache_len = 0;
		srv_sco_conn->first_frame = 1;
		srv_sco_conn->drop_flag = 0;
		srv_sco_conn->frame_cnt = 0;
		srv_sco_conn->last_seq_no = 0;
		srv_sco_conn->sco_except_cache_len = 0;

		if (btsrv_rdm_get_snoop_role(acl_conn) == BTSRV_SNOOP_MASTER) {
#ifdef CONFIG_SNOOP_SYNC_LINK
			uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
			p_conn[0] = (uint32_t)conn;
			btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_CREATE_SCO_SNOOP, (uint8_t *)p_conn, sizeof(void*));
#endif
		} 

			/* disconnect sco for deactive dev */
#ifdef CONFIG_SUPPORT_SNOOP_LINK_TWS
		btsrv_sco_disconnect(conn);
#else
#if 0
		if (acl_conn != btsrv_rdm_get_tws_by_role(BTSRV_TWS_MASTER)) {
			btsrv_sco_disconnect(conn);
		} else {
			uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
			p_conn[0] = (uint32_t)conn;
			btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_CONNECTED, (uint8_t *)p_conn, sizeof(void*));
		}
#endif
#endif
	}
}

static void _btsrv_snoop_sco_connected(struct bt_conn *conn)
{
	struct bt_conn *br_conn = hostif_bt_conn_get_acl_conn_by_sco(conn);
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);
	if (sco_context) {
		if (!srv_sco_conn || !br_conn) {
			BT_LOG_WRN("Rdm sco connected failed!");
			return;
		}

		BT_LOG_INF("sco_conn 0x%x", hostif_bt_conn_get_handle(conn));
		srv_sco_conn->sco_conn = conn;
		srv_sco_conn->sco_rx_last_pkg_status_flag = 0;
		srv_sco_conn->sco_rx_pkt_cache_len = 0;
		srv_sco_conn->first_frame = 1;
		srv_sco_conn->drop_flag = 0;
		srv_sco_conn->frame_cnt = 0;
		srv_sco_conn->last_seq_no = 0;
		srv_sco_conn->sco_except_cache_len = 0;
	}
}

static void _btsrv_sco_disconnected(struct bt_conn *conn)
{
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);
	struct bt_conn *br_conn;

	if (srv_sco_conn == NULL) {
		BT_LOG_WRN("Not br conn for sco");
		return;
	}
	if (!srv_sco_conn->acl_conn) {
		BT_LOG_WRN("Acl conn is null, no store this conn");
		return;
	}
	br_conn = srv_sco_conn->acl_conn;
	srv_sco_conn->wait_disconnect = 0;
	btsrv_rdm_set_sco_snoop_disconnecting(br_conn, 0);

	if (srv_sco_conn->is_hfp) {
		btsrv_hfp_handle_evt_audio_disconnected(srv_sco_conn->sco_conn);
	} else {
		//btsrv_hfp_ag_proc_event(br_conn, BTSRV_HFP_EVENT_SCO_RELEASED);
	}

#ifndef CONFIG_SUPPORT_SNOOP_LINK_TWS
	if (br_conn == btsrv_rdm_get_tws_by_role(BTSRV_TWS_MASTER)) {
		uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
		p_conn[0] = (uint32_t)conn;
		btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_SCO_DISCONNECTED, (uint8_t *)p_conn, sizeof(void*));
	}
#endif

	BT_LOG_INF("sco_conn diconnected 0x%x", hostif_bt_conn_get_handle(conn));
	hostif_bt_conn_unref(srv_sco_conn->sco_conn);
	btsrv_sco_free_sco_conn(srv_sco_conn->sco_conn);
	btsrv_tws_active_sco_disconnected();

#if 0
			if (btsrv_rdm_get_snoop_role(active_br_conn) == BTSRV_SNOOP_MASTER) {
#ifdef CONFIG_SNOOP_SYNC_LINK
				uint32_t* p_conn = (uint32_t*)btsrv_message_alloc(sizeof(void*));
				p_conn[0] = (uint32_t)conn;
				btsrv_message_send(BTSRV_MSG_MODULE_TWS, BTSRV_MSG_ID_CREATE_SCO_SNOOP, (uint8_t *)p_conn, sizeof(void*));
#endif
			}
#endif

}

static void _btsrv_snoop_sco_disconnected(struct bt_conn *conn)
{
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(conn);
	if (srv_sco_conn) {
		srv_sco_conn->sco_conn = NULL;
		btsrv_tws_active_sco_disconnected();
		BT_LOG_INF("sco_conn diconnected 0x%x", hostif_bt_conn_get_handle(conn));
	} else {
		BT_LOG_INF("Unactive sco conn 0x%x", hostif_bt_conn_get_handle(conn));
	}
}

bool btsrv_sco_connect_req(struct bt_conn* conn)
{
	if (btsrv_hfp_is_hfp_role(conn)) {
		return btsrv_hfp_handle_evt_audio_connect_req(conn);
	} else {
		//return btsrv_hfg_handle_evt_audio_connect_req(conn);
	}
	return false;
}

int btsrv_sco_init()
{
	if (sco_context) {
		BT_LOG_WRN("Sco inited");
		return -1;
	}
	sco_context = &sco_context_info;
	bt_mem_set(sco_context, 0, sizeof(struct btsrv_sco_context_info));
	for (uint8_t i = 0; i < SCO_MAX_CONN; i++) {
		btsrv_sco_conn_t* sco_conn = &sco_context->sco_conns[i];
		sco_conn->sco_rx_cache = bt_mem_malloc(SCO_RX_CACHE_SIZE); 
		sco_conn->sco_except_cache = bt_mem_malloc(SCO_EXCEPT_CACHE_SIZE);
		if(!sco_conn->sco_except_cache){
			return -1;
		}
	}
	static btsrv_timer_param_t s_sco_disconn_timer_data = {.handler = btsrv_sco_disconnect_timer_handler, .user_data = NULL};
	sco_context->sco_disconnect_timer = btsrv_timer_create(&s_sco_disconn_timer_data);
	if (!sco_context->sco_disconnect_timer) {
		BT_LOG_ERR("Create timer failed");
		return -1;
	}
	hostif_bt_conn_cb_register((struct bt_conn_cb *)&sco_conn_callbacks);

	return 0;
}

int btsrv_sco_deinit(void)
{
	if (sco_context) {
		btsrv_sco_start_stop_disconnect_timer(0);
		if (bt_timer_is_exist(sco_context->sco_disconnect_timer)) {
			bt_timer_stop(sco_context->sco_disconnect_timer);
		}
		bt_timer_destroy(sco_context->sco_disconnect_timer);

		for (uint8_t i = 0; i < SCO_MAX_CONN; i++) {
			btsrv_sco_conn_t* sco_conn = &sco_context->sco_conns[i];
			if (sco_conn->sco_rx_cache) {
				bt_mem_free(sco_conn->sco_rx_cache);
			}

			if (sco_conn->sco_except_cache) {
				bt_mem_free(sco_conn->sco_except_cache);
			}
		}
		sco_context = NULL;
	}

	return 0;
}

void btsrv_sco_do_disconnect(struct bt_conn* sco_conn)
{
	if (!sco_conn) {
		BT_LOG_INF("sco conn not exist");
		return;
	}
	BT_LOG_INF("BSCO disconnect");

	btsrv_sco_disconnect(sco_conn);
}

void btsrv_sco_acl_disconnect_clear_sco_conn(struct bt_conn *sco_conn)
{
	btsrv_sco_conn_t* srv_sco_conn = btsrv_sco_find_sco_conn(sco_conn);
	if (srv_sco_conn) {
		btsrv_tws_active_sco_disconnected();
		srv_sco_conn->sco_conn = NULL;
	}
}

struct bt_conn *btsrv_sco_get_conn(void)
{
#if 0
	return (sco_context) ? sco_context->sco_conn : NULL;

#else
	return NULL;
#endif
}

void btsrv_sco_set_first_pkt_clk(struct bt_conn *sco_conn, uint32_t clock)
{
	struct sco_info_record *record = btsrv_sco_find_record_by_conn(sco_conn);

	if (record) {
		record->first_pkt_clk = clock;
		BT_LOG_INF("Set sco 0x%x sync_1st_pkt 0x%x", hostif_bt_conn_get_handle(sco_conn), clock);
	} else {
		BT_LOG_INF("sco 0x%x record not exit", hostif_bt_conn_get_handle(sco_conn));
	}
}

uint32_t btsrv_sco_get_first_pkt_clk(struct bt_conn *sco_conn)
{
	struct sco_info_record *record;

	if (!sco_conn) {
		return BT_INVALID_BT_CLOCK;
	}

	record = btsrv_sco_find_record_by_conn(sco_conn);
	if (record) {
		return record->first_pkt_clk;
	} else {
		return BT_INVALID_BT_CLOCK;
	}
}


int btsrv_sco_send_data(struct bt_conn *sco_conn, uint8_t* data, uint16_t data_len)
{
	return hostif_bt_conn_send_sco_data(sco_conn, data, data_len);
}

#if 0
int btsrv_sco_get_pending_pkt(uint16_t acl_handle, btsrv_sco_pending_pkt_t* pending_ptk /*Out Param*/)
{
	struct bt_conn *acl_conn, *sco_conn;

	acl_conn = btsrv_rdm_find_conn_by_hdl(acl_handle);
	if (!acl_conn) {
		BT_LOG_ERR("Acl conn not exist");
		return -1;
	}

	sco_conn = btsrv_rdm_get_sco_by_base_conn(acl_conn);
	if (!sco_conn) {
		BT_LOG_ERR("Sco conn not exist");
		return -1;
	}

	if (!pending_ptk) {
		BT_LOG_ERR("out buff is null");
		return -1;
	}

	return hostif_bt_br_conn_pending_pkt(sco_conn, &pending_ptk->host_pending, &pending_ptk->controller_pending);
}
#endif

bool btsrv_sco_is_connected(void)
{
	if (!sco_context) {
		return NULL;
	}

	for (uint8_t i = 0; i < SCO_MAX_RECORD; i++) {
		if (sco_context->sco_conns[i].sco_conn) {
			return true;
		}
	}
	return false;
}


bt_status_t btsrv_sco_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_SCO_CONNECTED:
		{
			struct bt_conn* p_conn = (struct bt_conn*)(((uint32_t*)data)[0]);
			struct bt_conn* acl_conn = hostif_bt_conn_get_acl_conn_by_sco(p_conn);
			BT_LOG_INF("BSCO connected type 0x%x hdl 0x%x acl_hdl 0x%x",
						hostif_bt_conn_get_type(p_conn),
						hostif_bt_conn_get_handle(p_conn),
						hostif_bt_conn_get_handle(acl_conn));
			/* Master sco type is BT_CONN_TYPE_SCO, slave sco type is BT_CONN_TYPE_SCO_SNOOP */
			if (hostif_bt_conn_get_type(p_conn) == BT_CONN_TYPE_SCO) {
				_btsrv_sco_connected(p_conn);
			} else if (hostif_bt_conn_get_type(p_conn) == BT_CONN_TYPE_SCO_SNOOP) {
				btsrv_tws_update_sco_codec(p_conn);
				_btsrv_snoop_sco_connected(p_conn);
			}
			hostif_bt_conn_unref(p_conn);
			break;
		}
		case BTSRV_MSG_ID_SCO_DISCONNECTED:
		{
			struct bt_conn* p_conn =  (struct bt_conn*)(((uint32_t*)data)[0]);
			BT_LOG_INF("BSCO disconnected type 0x%x hdl 0x%x",
						hostif_bt_conn_get_type(p_conn),
						hostif_bt_conn_get_handle(p_conn));
			/* Master sco type is BT_CONN_TYPE_SCO, slave sco type is BT_CONN_TYPE_SCO_SNOOP */
			if (hostif_bt_conn_get_type(p_conn) == BT_CONN_TYPE_SCO) {
				_btsrv_sco_disconnected(p_conn);
			} else if (hostif_bt_conn_get_type(p_conn) == BT_CONN_TYPE_SCO_SNOOP) {
				_btsrv_snoop_sco_disconnected(p_conn);
			}
			hostif_bt_conn_unref(p_conn);		/* unref conn for ref in _btsrv_sco_disconnected_cb */

			break;
		}
		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

