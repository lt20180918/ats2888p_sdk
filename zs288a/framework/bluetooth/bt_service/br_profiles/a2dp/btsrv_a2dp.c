/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief btsrvice a2dp
 */
#include "btsrv_a2dp_internal.h"
#include "bt_os.h"
#include "bt_timer.h"
#include "btif_a2dp.h"
#include "btsrv_inner.h"
#include "btsrv_base.h"
#include "btsrv_avrcp.h"
#include "btsrv_message.h"
#include "btsrv_br_conn.h"

#define A2DP_CHECK_STATE_INTERVAL		50		/* 50ms */
#define A2DP_BREAK_BY_CALL_INTERVAL		500		/* 500ms */

#define BTSRV_A2DP_CONNECTION_NUM 2

typedef enum {
	BTSRV_A2DP_STATE_IDLE,
	BTSRV_A2DP_STATE_CONNECTING,
	BTSRV_A2DP_STATE_CONNECTED,
	BTSRV_A2DP_STATE_CONFIGURED,
	BTSRV_A2DP_STATE_OPEN,
	BTSRV_A2DP_STATE_STREAMING,
	BTSRV_A2DP_STATE_DISCONNECTING,
} btsrv_a2dp_state_t;

typedef enum {
	BTSRV_A2DP_FLAG_INIT      = 0x01,
	BTSRV_A2DP_FLAG_CONNECTED = 0x02,
	BTSRV_A2DP_FLAG_RECONFIGED = 0x04,
	BTSRV_A2DP_FLAG_CONN_USED  = 0x08,
} btsrv_a2dp_flag_t;


struct btsrv_a2dp_pkt_recv_info{
	int32_t recv_start_time_stamp;
	int32_t recv_data_len;

	uint16_t last_pkt_seq_no;
	uint32_t last_pkt_time;
};

typedef struct {
	uint8_t state;
	uint8_t cp_type;
	uint8_t flag;
	uint16_t acl_handle;
	uint16_t stream_cid;
	uint8_t cap_idx;
	uint8_t seid_num;
	struct bt_avdtp_seid_info* seid_list;
	struct bt_conn* conn;
	btsrv_a2dp_config_codec_t codec;

	struct btsrv_a2dp_pkt_recv_info debug_info;
} btsrv_a2dp_conn_t;

struct btsrv_a2dp_context_info {
	btsrv_a2dp_evt_callback cb;
	struct bt_a2dp_endpoint a2dp_sbc_endpoint[CONFIG_MAX_A2DP_ENDPOINT];
	struct bt_a2dp_endpoint a2dp_aac_endpoint[CONFIG_MAX_A2DP_ENDPOINT];
    struct bt_a2dp_endpoint a2dp_ldac_endpoint[CONFIG_MAX_A2DP_ENDPOINT];
	uint8_t a2dp_register_aac_num;
	uint8_t a2dp_register_ldac_num;
	uint16_t default_delay;
	bt_timer_handle_t check_state_timer;

	btsrv_a2dp_conn_t a2dp_conns[BTSRV_A2DP_CONNECTION_NUM];
};

static struct btsrv_a2dp_context_info s_btsrv_a2dp_ctx;
static struct bt_a2dp_media_codec s_btsrv_a2dp_codec[CONFIG_MAX_A2DP_ENDPOINT * 3] = {0};
static void btsrv_a2dp_handle_connected_evt(struct bt_conn *conn);
static bt_status_t btsrv_a2dp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len);
static void btsrv_a2dp_dump_conn()
{
	BT_LOG_INF("==>dump a2dp conn");
	for(uint8_t i = 0; i < BTSRV_A2DP_CONNECTION_NUM; i++) {
		btsrv_a2dp_conn_t* a2dp_conn = &s_btsrv_a2dp_ctx.a2dp_conns[i]; 
		BT_LOG_INF("conn:%x,hdl:%x,st:%d,flag:%d", a2dp_conn->conn, a2dp_conn->acl_handle, a2dp_conn->state, a2dp_conn->flag);
	}
}

btsrv_a2dp_conn_t* btsrv_a2dp_conn_malloc(uint16_t acl_handle)
{
	if (0 == acl_handle) {
		BT_LOG_ERR("Invalid Acl Handle 0");
		return NULL;
	}

	for(uint8_t i = 0; i < BTSRV_A2DP_CONNECTION_NUM; i++) {
		if (0 == s_btsrv_a2dp_ctx.a2dp_conns[i].acl_handle) {
			s_btsrv_a2dp_ctx.a2dp_conns[i].acl_handle = acl_handle;
			s_btsrv_a2dp_ctx.a2dp_conns[i].flag |= BTSRV_A2DP_FLAG_CONN_USED;
			return &s_btsrv_a2dp_ctx.a2dp_conns[i];
		}
	}
	BT_LOG_ERR("OOM");
	return NULL;
}

btsrv_a2dp_conn_t* btsrv_a2dp_conn_find_by_handle(uint16_t acl_handle)
{
	if (0 == acl_handle) {
		BT_LOG_ERR("Invalid Acl Handle 0");
		return NULL;
	}

	for(uint8_t i = 0; i < BTSRV_A2DP_CONNECTION_NUM; i++) {
		if (acl_handle == s_btsrv_a2dp_ctx.a2dp_conns[i].acl_handle) {
			return &s_btsrv_a2dp_ctx.a2dp_conns[i];
		}
	}
	return NULL;
}

btsrv_a2dp_conn_t* btsrv_a2dp_conn_find(struct bt_conn* conn)
{
	if (!conn) {
		BT_LOG_ERR("Invalid conn NULL");
		return NULL;
	}

	for(uint8_t i = 0; i < BTSRV_A2DP_CONNECTION_NUM; i++) {
		if (conn == s_btsrv_a2dp_ctx.a2dp_conns[i].conn) {
			return &s_btsrv_a2dp_ctx.a2dp_conns[i];
		}
	}
	return NULL;
}

void btsrv_a2dp_conn_free(btsrv_a2dp_conn_t* a2dp_conn) {
	if (a2dp_conn && !(a2dp_conn->flag & BTSRV_A2DP_FLAG_CONN_USED)) {
		bt_mem_set(a2dp_conn, 0, sizeof(btsrv_a2dp_conn_t));
	}
}

struct btsrv_a2dp_codec_cb {
	struct bt_conn *conn;
	uint8_t format;
	uint8_t sample_rate;
	uint8_t cp_type;
};

typedef struct {
	struct bt_conn* conn;
	bt_a2dp_evt_t evt;
	bt_status_t status;
	uint32_t data;
	union {
		bt_a2dp_evt_delayreport_cfm_t delayreport;
		struct bt_a2dp_media_codec codec;
		uint8_t value[0];
	};
} btsrv_a2dp_stack_info_t;


static void _btsrv_a2dp_connect_cb(struct bt_conn *conn,uint8_t session_type)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;

	if (BT_AVDTP_SIGNALING_SESSION != session_type) {
		return;
	}

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("connected:%s type:%d", addr_str, session_type);
	btsrv_base_set_system_performance(true);

	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn) {
		BT_LOG_INF("New Device Connected");
		uint16_t acl_handle = hostif_bt_conn_get_handle(conn);
		a2dp_conn = btsrv_a2dp_conn_malloc(acl_handle);
		if (!a2dp_conn) {
			BT_LOG_INF("OOM for %d", acl_handle);
			hostif_bt_a2dp_disconnect(conn);
			return;
		}
		a2dp_conn->conn = conn;
	}
	a2dp_conn->flag |= BTSRV_A2DP_FLAG_CONN_USED;

	btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_data->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_CONNECTED, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
}

static void _btsrv_a2dp_disconnected_cb(struct bt_conn *conn,uint8_t session_type)
{
	char addr_str[BT_ADDR_STR_LEN];
	bt_addr_t *bt_addr = NULL;

	bt_addr = (bt_addr_t *)GET_CONN_BT_ADDR(conn);
	hostif_bt_addr_to_str(bt_addr, addr_str, BT_ADDR_STR_LEN);
	BT_LOG_INF("disconnected:%s type:%d", addr_str,session_type);
	btsrv_base_set_system_performance(true);
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (a2dp_conn) {
		a2dp_conn->flag &= ~BTSRV_A2DP_FLAG_CONN_USED;
	}
	btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_data->conn = conn;
	btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_DISCONNECTED, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
}

#ifdef CONFIG_DEBUG_DATA_RATE
static inline void _btsrv_a2dp_debug_data_rate(struct bt_conn *conn, uint16_t len)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn){
		return;
	}

	if (!a2dp_conn->debug_info.recv_start_time_stamp) {
		a2dp_conn->debug_info.recv_data_len = 0;
		a2dp_conn->debug_info.recv_start_time_stamp = bt_os_get_hw_clock();
	}
	a2dp_conn->debug_info.recv_data_len += len;
	if ((bt_os_get_hw_clock() - a2dp_conn->debug_info.recv_start_time_stamp) > 5 * bt_os_get_hw_clock_frequency()) {
		if (a2dp_conn->debug_info.recv_start_time_stamp != 0) {
			BT_LOG_INF("hdl 0x%x, a2dp data rate: %d bytes/s", hostif_bt_conn_get_handle(conn), a2dp_conn->debug_info.recv_data_len / 5);
		}
		a2dp_conn->debug_info.recv_data_len = 0;
		a2dp_conn->debug_info.recv_start_time_stamp = bt_os_get_hw_clock();
	}
}

#endif

/* Pack stream header for bt earphone specsification */
struct avdtp_data_header_t
{
    uint16_t frame_cnt;
    uint16_t seq_no;
    uint16_t frame_len;  //stream len
    uint16_t padding_len;
} __packed;

uint8_t btsrv_a2dp_pack_date_header(struct bt_conn *conn, uint8_t *data, uint16_t media_len, uint8_t head_len, uint8_t format, uint8_t *padding_len)
{
	struct avdtp_data_header_t header;
	uint8_t pack_header_size = sizeof(struct avdtp_data_header_t);
	uint8_t start_pos;

	/* data start from RTTP */
	if (format == BT_A2DP_SBC || format == BT_A2DP_LDAC) {
		header.frame_cnt = (uint16_t)(data[head_len - 1]&0x0F);
	} else {
		header.frame_cnt = 1;
	}

	header.seq_no = data[3] | ((uint16_t)(data[2]) << 8);
	header.frame_len = media_len;
	header.padding_len = media_len % 2;

	*padding_len = header.padding_len;
	start_pos = head_len - pack_header_size;
	bt_mem_cpy(&data[start_pos], (uint8_t*)&header, pack_header_size);

#if 1
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn){
		return start_pos;
	}

	uint32_t curr_time;
	#define PACKET_RESET_TIME_MS (300)
	curr_time = bt_os_get_system_uptime();
	if ((curr_time - a2dp_conn->debug_info.last_pkt_time) > PACKET_RESET_TIME_MS) {
		if (a2dp_conn->debug_info.last_pkt_time){
			BT_LOG_WRN("hdl 0x%x, %dms later get pkt, (%d %d)\n", hostif_bt_conn_get_handle(conn), 
				(curr_time - a2dp_conn->debug_info.last_pkt_time), a2dp_conn->debug_info.last_pkt_seq_no, header.seq_no);
		}

		a2dp_conn->debug_info.last_pkt_seq_no = header.seq_no;

	} else {
		a2dp_conn->debug_info.last_pkt_seq_no += 1;
		if (a2dp_conn->debug_info.last_pkt_seq_no != header.seq_no) {
			BT_LOG_WRN("hdl 0x%x, pkt miss %d %d\n", hostif_bt_conn_get_handle(conn), header.seq_no, (a2dp_conn->debug_info.last_pkt_seq_no - 1));
		}
		a2dp_conn->debug_info.last_pkt_seq_no = header.seq_no;
	}

	a2dp_conn->debug_info.last_pkt_time = curr_time;
#endif

	return start_pos;
}


/** this callback dircty call to app, will in bt stack context */
static void _btsrv_a2dp_media_handler_cb(struct bt_conn *conn, uint8_t *data, uint16_t len)
{
	uint8_t head_len, format, sample_rate, cp_type, padding_len;
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);

	if (!a2dp_conn){
		return;
	}

#ifdef CONFIG_SUPPORT_TWS
	if (btsrv_tws_protocol_data_cb(conn, data, len)) {
		return;
	}
#endif

	/* Must get info after btsrv_tws_protocol_data_cb,
	 * tws slave update format in btsrv_tws_protocol_data_cb
	 */
	format = a2dp_conn->codec.type;
	sample_rate = a2dp_conn->codec.sample_rate;
	cp_type = a2dp_conn->cp_type;

	switch (format) {
	case BT_A2DP_SBC:
	case BT_A2DP_MPEG2:
	case BT_A2DP_LDAC:
		if (format == BT_A2DP_SBC) {
			head_len = AVDTP_SBC_HEADER_LEN;
		} else if (format == BT_A2DP_LDAC) {
			head_len = AVDTP_LDAC_HEADER_LEN;
		} else {
			head_len = AVDTP_AAC_HEADER_LEN;
		}

		if (cp_type == BT_AVDTP_AV_CP_TYPE_SCMS_T) {
			head_len++;
		}

#ifdef CONFIG_DEBUG_DATA_RATE
		_btsrv_a2dp_debug_data_rate(conn, len - head_len);
#endif

#if (CONFIG_A2DP_PACK_DATE_HEADER)
		head_len = btsrv_a2dp_pack_date_header(conn, data, (len - head_len), head_len, format, &padding_len);
#else
        padding_len = 0;
#endif
		btsrv_a2dp_evt_media_data_ind_t media_data;
		media_data.len = len - head_len + padding_len;
		media_data.data = data + head_len;
		btsrv_a2dp_user_callback(a2dp_conn->conn, BTSRV_A2DP_EVT_MEDIA_DATA_IND, &media_data, sizeof(media_data));
		break;
	default:
		BT_LOG_INF("A2dp not support type: 0x%x, 0x%x, %d", data[0], data[1], format);
		break;
	}

}

static int _btsrv_a2dp_media_state_req_cb(struct bt_conn *conn, uint8_t state)
{
	btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return -1;
	}
	p_data->conn = conn;
	p_data->data = state;
	btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_MEDIA_STATE_CB, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
	return 0;
}

#define A2DP_AAC_FREQ_NUM		12
const static uint8_t a2dp_aac_freq_table[A2DP_AAC_FREQ_NUM] = {96, 88, 64, 48, 44, 32, 24, 22, 16, 12, 11, 8};

static uint8_t btsrv_convert_sample_rate(struct bt_a2dp_media_codec *codec)
{
	uint8_t sample_rate = 44, i;
	uint16_t freq;

	if (codec->head.codec_type == BT_A2DP_SBC) {
		switch (codec->sbc.freq) {
		case BT_A2DP_SBC_48000:
			sample_rate = 48;
			break;
		case BT_A2DP_SBC_44100:
			sample_rate = 44;
			break;
		case BT_A2DP_SBC_32000:
			sample_rate = 32;
			break;
		case BT_A2DP_SBC_16000:
			sample_rate = 16;
			break;
		}
	} else if (codec->head.codec_type == BT_A2DP_MPEG2) {
		freq = (codec->aac.freq0 << 4) | codec->aac.freq1;
		for (i = 0; i < A2DP_AAC_FREQ_NUM; i++) {
			if (freq & (BT_A2DP_AAC_96000 << i)) {
				sample_rate = a2dp_aac_freq_table[i];
				break;
			}
		}
	} else if (codec->head.codec_type == BT_A2DP_VENDOR) {
		if(codec->vendor.vendor_id == BT_A2DP_VENDOR_LDAC && 
			codec->vendor.vendor_codec_id == BT_A2DP_CODEC_LDAC){
			BT_LOG_INF("%d\n",codec->vendor.spec_data[0]);
			switch (codec->vendor.spec_data[0]) {
			case BT_A2DP_LDAC_SF_44100:
				sample_rate = 44;
				break;
			case BT_A2DP_LDAC_SF_48000:
				sample_rate = 48;
				break;
			case BT_A2DP_LDAC_SF_88200:
				sample_rate = 88;
				break;
			case BT_A2DP_LDAC_SF_96000:
				sample_rate = 96;
				break;
			}
		}
	}


	return sample_rate;
}

static void _btsrv_a2dp_seted_codec_cb(struct bt_conn *conn, struct bt_a2dp_media_codec *codec, uint8_t cp_type)
{
	BT_LOG_INF("Config cp: %d, conn: %p, codec: %p", cp_type, conn, codec);

	btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
	if (!p_data) {
		BT_LOG_ERR("OOM");
		return;
	}
	p_data->conn = conn;
	if (codec) {
		p_data->status = BT_STATUS_SUCCESS;
		p_data->data = cp_type;
		bt_mem_cpy(&p_data->codec, codec, sizeof(struct bt_a2dp_media_codec));
	} else {
		p_data->status = BT_STATUS_DISALLOW;
	}
	btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_SET_CODEC_CB, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
}

static void _btsrv_a2dp_evt_callback(struct bt_conn *conn, bt_a2dp_evt_t evt, void* data)
{

	switch (evt) {
		case BT_A2DP_EVT_DEFLAY_REPORT_CFM:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
			if (p_data) {
				bt_mem_set(p_data, 0, sizeof(btsrv_a2dp_stack_info_t));
				p_data->conn = conn;
				p_data->evt = evt;
				p_data->delayreport.status = ((bt_a2dp_evt_delayreport_cfm_t*)data)->status;
				btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_HANDLE_STACK_EVT, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
			}
			break;
		}
		case BT_A2DP_EVT_DISCOVER_CFM:
		{
			uint8_t len = sizeof(btsrv_a2dp_stack_info_t);
			bt_a2dp_evt_discover_cfm_t* disc_cfm = (bt_a2dp_evt_discover_cfm_t*)data;
			len += disc_cfm->seid_num * sizeof(struct bt_avdtp_seid_info);
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(len);
			if (p_data) {
				bt_mem_set(p_data, 0, len);
				p_data->conn = conn;
				p_data->evt = evt;
				BT_LOG_INF("discover n: %d", disc_cfm->seid_num);
				p_data->status = disc_cfm->status;
				if (disc_cfm->seid_num) {
					p_data->data = disc_cfm->seid_num;
					bt_mem_cpy(p_data->value, disc_cfm->seid_list, disc_cfm->seid_num * sizeof(struct bt_avdtp_seid_info));
				}
				btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_HANDLE_STACK_EVT, (uint8_t*)p_data, len);
			}
			break;
		}
		case BT_A2DP_EVT_GET_CAPBAILITIES_CFM:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
			if (p_data) {
				bt_mem_set(p_data, 0, sizeof(btsrv_a2dp_stack_info_t));
				p_data->conn = conn;
				p_data->evt = evt;
				bt_a2dp_evt_get_capbailities_cfm_t* cap_cfm = (bt_a2dp_evt_get_capbailities_cfm_t*)data;
				p_data->status = cap_cfm->status;
				btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_HANDLE_STACK_EVT, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
			}
			break;
		}

		case BT_A2DP_EVT_CONNECT_CFM:
		{
			bt_a2dp_evt_connect_cfm_t* conn_cfm = (bt_a2dp_evt_connect_cfm_t*)data;
			if (conn_cfm->status != BT_STATUS_SUCCESS && conn_cfm->session_type == 0) {
				BT_LOG_WRN("Connect failed");
				btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
				if (a2dp_conn) {
					if (BTSRV_A2DP_STATE_CONNECTING == a2dp_conn->state) {
						a2dp_conn->flag &= ~BTSRV_A2DP_FLAG_CONN_USED;
					}
					btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)btsrv_message_alloc(sizeof(btsrv_a2dp_stack_info_t));
					if (p_data) {
						bt_mem_set(p_data, 0, sizeof(btsrv_a2dp_stack_info_t));
						p_data->evt = evt;
						p_data->status = BT_STATUS_FAIL;
						p_data->conn = conn;
						btsrv_message_send(BTSRV_MSG_MODULE_A2DP, BTSRV_MSG_ID_A2DP_HANDLE_STACK_EVT, (uint8_t*)p_data, sizeof(btsrv_a2dp_stack_info_t));
					}
				} else {
					BT_LOG_ERR("No Conn %x", (uint32_t)conn);
					btsrv_a2dp_dump_conn();
				}
			}
			break;
		}
		default:
			break;
	}
}

static const struct bt_a2dp_app_cb btsrv_a2dp_cb = {
	.connected = _btsrv_a2dp_connect_cb,
	.disconnected = _btsrv_a2dp_disconnected_cb,
	.media_handler = _btsrv_a2dp_media_handler_cb,
	.media_state_req = _btsrv_a2dp_media_state_req_cb,
	.seted_codec = _btsrv_a2dp_seted_codec_cb,
	.bt_a2dp_evt_callback = _btsrv_a2dp_evt_callback,
};

static void btsrv_a2dp_set_codec_available(btsrv_a2dp_codec_t codec, bool avaliable)
{
	int i;
	bool halt = !avaliable;
	btsrv_a2dp_evt_set_codec_available_cfm_t codec_evt;

	if (BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC == codec){
		for (i = 0; i < s_btsrv_a2dp_ctx.a2dp_register_aac_num; i++) {
			codec_evt.status = hostif_bt_a2dp_halt_endpoint(&s_btsrv_a2dp_ctx.a2dp_aac_endpoint[i], halt);
			BT_LOG_INF("%s AAC endpoint", (halt ? "Halt" : "Resume"));
		}
	} else if (BTSRV_A2DP_CODEC_TYPE_LDAC == codec){
		for (i = 0; i < s_btsrv_a2dp_ctx.a2dp_register_ldac_num; i++) {
			codec_evt.status = hostif_bt_a2dp_halt_endpoint(&s_btsrv_a2dp_ctx.a2dp_ldac_endpoint[i], halt);
			BT_LOG_INF("%s LDAC endpoint", (halt ? "Halt" : "Resume"));
		}
	} else {
		codec_evt.status = BT_STATUS_INVALID_PARAM;
	}

	if (s_btsrv_a2dp_ctx.cb) {
		s_btsrv_a2dp_ctx.cb(0, BTSRV_A2DP_EVT_SET_CODEC_AVAILABLE_CFM, &codec_evt);
	}
}

int btsrv_a2dp_media_state_change(struct bt_conn *conn, uint8_t state)
{
	return _btsrv_a2dp_media_state_req_cb(conn, state);
}

bool btsrv_a2dp_is_stream_start(void)
{
	for (int i = 0; i < BTSRV_A2DP_CONNECTION_NUM; i++) {
		if (s_btsrv_a2dp_ctx.a2dp_conns[i].state == BTSRV_A2DP_STATE_STREAMING) {
			return true;
		}
	}
	return false;
}

bool btsrv_a2dp_is_stream_start_by_conn(struct bt_conn *conn)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (a2dp_conn && a2dp_conn->state == BTSRV_A2DP_STATE_STREAMING) {
		return true;
	}
	return false;
}

int btsrv_a2dp_user_callback(struct bt_conn *conn, btsrv_a2dp_evt_t event,  void *param, int param_size)
{
	uint16_t hdl = hostif_bt_conn_get_handle(conn);

	switch (event) {
	case BTSRV_A2DP_EVT_MEDIA_DATA_IND:
		break;
	default:
		btsrv_tws_sync_info_type(conn, BTSRV_SYNC_TYPE_A2DP, event);
		break;
	}

	if (s_btsrv_a2dp_ctx.cb) {
		s_btsrv_a2dp_ctx.cb(hdl, event, param);
	}
	return 0;
}

bt_status_t btsrv_a2dp_init(btsrv_a2dp_init_t* param, btsrv_a2dp_evt_callback cb)
{
	int ret = 0;
	int i = 0, max_register;
	uint8_t index = 0;

	btsrv_message_handler_register(BTSRV_MSG_MODULE_A2DP, btsrv_a2dp_message_handler);

	if (param->sbc) {
		max_register = BT_MIN(CONFIG_MAX_A2DP_ENDPOINT, param->sbc->count);
		for (i = 0; i < max_register; i++) {
			s_btsrv_a2dp_codec[index].sbc.codec_type      = param->sbc->sbc[i].header.codec_type;
			s_btsrv_a2dp_codec[index].sbc.media_type      = param->sbc->sbc[i].header.media_type;
			s_btsrv_a2dp_codec[index].sbc.channel_mode    = param->sbc->sbc[i].chl_mode_mask;
			s_btsrv_a2dp_codec[index].sbc.freq            = param->sbc->sbc[i].freq_mask;
			s_btsrv_a2dp_codec[index].sbc.alloc_method    = param->sbc->sbc[i].alloc_method_mask;
			s_btsrv_a2dp_codec[index].sbc.subbands        = param->sbc->sbc[i].subbands_mask;
			s_btsrv_a2dp_codec[index].sbc.block_len       = param->sbc->sbc[i].block_len_mask;
			s_btsrv_a2dp_codec[index].sbc.min_bitpool     = param->sbc->sbc[i].min_bitpool;
			s_btsrv_a2dp_codec[index].sbc.max_bitpool     = param->sbc->sbc[i].max_bitpool;

			s_btsrv_a2dp_ctx.a2dp_sbc_endpoint[i].info.codec = (struct bt_a2dp_media_codec *)(&s_btsrv_a2dp_codec[index]);
			s_btsrv_a2dp_ctx.a2dp_sbc_endpoint[i].info.a2dp_cp_scms_t = param->content_protect_support;
			s_btsrv_a2dp_ctx.a2dp_sbc_endpoint[i].info.a2dp_delay_report = param->delayreport_support;
			ret |= hostif_bt_a2dp_register_endpoint(&s_btsrv_a2dp_ctx.a2dp_sbc_endpoint[i], BT_A2DP_AUDIO, BT_A2DP_EP_SINK);
			index++;
		}
	}

	if (param->aac) {
		max_register = BT_MIN(CONFIG_MAX_A2DP_ENDPOINT, param->aac->count);
		s_btsrv_a2dp_ctx.a2dp_register_aac_num = max_register;
		for (i = 0; i < max_register; i++) {
			s_btsrv_a2dp_codec[index].aac.media_type = param->aac->aac[i].header.media_type;
			s_btsrv_a2dp_codec[index].aac.codec_type = param->aac->aac[i].header.codec_type;
			s_btsrv_a2dp_codec[index].aac.obj_type = param->aac->aac[i].object_type_mask;
			s_btsrv_a2dp_codec[index].aac.channels = param->aac->aac[i].channels_mask;
			s_btsrv_a2dp_codec[index].aac.freq0 = (param->aac->aac[i].freq_mask & 0xFF);
			s_btsrv_a2dp_codec[index].aac.freq1 = ((param->aac->aac[i].freq_mask >> 8) & 0xFF);
			s_btsrv_a2dp_codec[index].aac.bit_rate0 = (param->aac->aac[i].bit_rate & 0x7F);
			s_btsrv_a2dp_codec[index].aac.bit_rate1 = ((param->aac->aac[i].bit_rate >> 8) & 0xFF);
			s_btsrv_a2dp_codec[index].aac.bit_rate2 = ((param->aac->aac[i].bit_rate >> 16) & 0xFF);
			s_btsrv_a2dp_codec[index].aac.vbr = 1;
			s_btsrv_a2dp_ctx.a2dp_aac_endpoint[i].info.codec = (struct bt_a2dp_media_codec *)&s_btsrv_a2dp_codec[index];
			s_btsrv_a2dp_ctx.a2dp_aac_endpoint[i].info.a2dp_cp_scms_t = param->content_protect_support;
			s_btsrv_a2dp_ctx.a2dp_aac_endpoint[i].info.a2dp_delay_report = param->delayreport_support;
			ret |= hostif_bt_a2dp_register_endpoint(&s_btsrv_a2dp_ctx.a2dp_aac_endpoint[i], BT_A2DP_AUDIO, BT_A2DP_EP_SINK);
			index++;
		}
	}

	if (param->vendor) {
		max_register = BT_MIN(CONFIG_MAX_A2DP_ENDPOINT, param->vendor->count);
		s_btsrv_a2dp_ctx.a2dp_register_ldac_num = max_register;
		for (i = 0; i < max_register; i++) {
			s_btsrv_a2dp_codec[index].vendor.media_type = param->vendor->vendor[i].header.media_type;
			s_btsrv_a2dp_codec[index].vendor.codec_type = param->vendor->vendor[i].header.codec_type;
			s_btsrv_a2dp_codec[index].vendor.vendor_id = param->vendor->vendor[i].verdor_id;
			s_btsrv_a2dp_codec[index].vendor.vendor_codec_id = param->vendor->vendor[i].vendor_codec_id;
			s_btsrv_a2dp_codec[index].vendor.spec_data[0] = param->vendor->vendor[i].spec_data[0];
			s_btsrv_a2dp_codec[index].vendor.spec_data[1] = param->vendor->vendor[i].spec_data[1];

			s_btsrv_a2dp_ctx.a2dp_ldac_endpoint[i].info.codec = (struct bt_a2dp_media_codec *)&s_btsrv_a2dp_codec[index];
			s_btsrv_a2dp_ctx.a2dp_ldac_endpoint[i].info.a2dp_cp_scms_t = 0;//to do 
			s_btsrv_a2dp_ctx.a2dp_ldac_endpoint[i].info.a2dp_delay_report = param->delayreport_support;
			ret |= hostif_bt_a2dp_register_endpoint(&s_btsrv_a2dp_ctx.a2dp_ldac_endpoint[i], BT_A2DP_AUDIO, BT_A2DP_EP_SINK);
			index++;
		}
	}

	s_btsrv_a2dp_ctx.cb = cb;
	s_btsrv_a2dp_ctx.default_delay = param->default_delay;
	ret = hostif_bt_a2dp_register_cb((struct bt_a2dp_app_cb *)&btsrv_a2dp_cb);
	if (ret) {
		BT_LOG_ERR("Err %d", ret);
		return BT_STATUS_FAIL;
	}

	return BT_STATUS_SUCCESS;
}


int btsrv_a2dp_deinit(void)
{
	hostif_bt_a2dp_register_cb(NULL);
	s_btsrv_a2dp_ctx.cb = NULL;
	return 0;
}

int btsrv_a2dp_connect(uint16_t acl_handle)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find_by_handle(acl_handle);
	btsrv_a2dp_evt_connect_cfm_t conn_cfm = {0};
	conn_cfm.status = BT_STATUS_FAIL;
	if (a2dp_conn) {
		conn_cfm.status = BT_STATUS_CONN_EXIST;
		BT_LOG_ERR("a2dp connection exist");
		goto CONN_FAIL;
	}

	a2dp_conn = btsrv_a2dp_conn_malloc(acl_handle);
	if (!a2dp_conn) {
		conn_cfm.status = BT_STATUS_OOM;
		BT_LOG_ERR("OOM");
		goto CONN_FAIL;
	}

	a2dp_conn->conn = hostif_bt_conn_lookup_by_handle(acl_handle);
	if (!a2dp_conn->conn) {
		conn_cfm.status = BT_STATUS_INVALID_PARAM;
		BT_LOG_ERR("ACL Is not exist");
		btsrv_a2dp_conn_free(a2dp_conn);
		goto CONN_FAIL;
	}

	if (!hostif_bt_a2dp_connect(a2dp_conn->conn, BT_A2DP_CH_SINK)) {
		BT_LOG_INF("Connect a2dp");
	} else {
		BT_LOG_ERR("Connect a2dp failed");
		btsrv_a2dp_conn_free(a2dp_conn);
		goto CONN_FAIL;
	}
	a2dp_conn->state = BTSRV_A2DP_STATE_CONNECTING;
	a2dp_conn->flag |= BTSRV_A2DP_FLAG_INIT;

	return 0;
CONN_FAIL:
	if (s_btsrv_a2dp_ctx.cb) {
		s_btsrv_a2dp_ctx.cb(acl_handle, BTSRV_A2DP_EVT_CONNECT_CFM, &conn_cfm);
	}
	return -1;
}

int btsrv_a2dp_disconnect(uint16_t acl_handle)
{
	btsrv_a2dp_evt_disconnect_ind_t disc_evt;
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find_by_handle(acl_handle);
	if (!a2dp_conn) {
		disc_evt.status = BT_STATUS_INVALID_PARAM;
		BT_LOG_ERR("No A2dp conn %x", acl_handle);

		struct bt_conn *conn = hostif_bt_conn_lookup_by_handle(acl_handle);
		if (conn){
			btsrv_a2dp_user_callback(conn, BTSRV_A2DP_EVT_DISCONNECT_IND, &disc_evt, sizeof(disc_evt));
		}
		return -1;
	}
	a2dp_conn->state = BTSRV_A2DP_STATE_DISCONNECTING;

	hostif_bt_a2dp_disconnect(a2dp_conn->conn);
	BT_LOG_INF("a2dp_disconnect");

	return 0;
}

static int btsrv_a2dp_media_state_req_proc(struct bt_conn *conn, uint8_t state)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);

	BT_LOG_INF("Hdl 0x%x a2dp state cb %d", hostif_bt_conn_get_handle(conn), state);
	BT_ASSERT(a2dp_conn);

	switch (state) {
	case BT_A2DP_MEDIA_STATE_OPEN:
		{
			btsrv_a2dp_evt_connect_cfm_t conn_evt;
			btsrv_a2dp_evt_reconfig_codec_ind_t reconf_ind;
			btsrv_a2dp_evt_t evt;
			if ((a2dp_conn->flag & BTSRV_A2DP_FLAG_RECONFIGED) && (a2dp_conn->flag & BTSRV_A2DP_FLAG_CONNECTED)) {
				evt = BTSRV_A2DP_EVT_RECONFIGED_CODEC_IND;
				a2dp_conn->flag &= ~BTSRV_A2DP_FLAG_RECONFIGED;
				reconf_ind.status = BT_STATUS_SUCCESS;
				bt_mem_cpy(&reconf_ind.codec, &a2dp_conn->codec, sizeof(btsrv_a2dp_config_codec_t));
				btsrv_a2dp_user_callback(a2dp_conn->conn, evt, &reconf_ind, sizeof(reconf_ind));
			} else {
				if (a2dp_conn->flag & BTSRV_A2DP_FLAG_INIT) {
					evt = BTSRV_A2DP_EVT_CONNECT_CFM;
					a2dp_conn->flag &= ~BTSRV_A2DP_FLAG_INIT;
					if (a2dp_conn->seid_list) {
						bt_mem_free(a2dp_conn->seid_list);
						a2dp_conn->seid_list = NULL;
						a2dp_conn->seid_num = 0;
						a2dp_conn->cap_idx = 0;
					}
				} else {
					evt = BTSRV_A2DP_EVT_CONNECT_IND;
				}
				a2dp_conn->flag |= BTSRV_A2DP_FLAG_CONNECTED;
				conn_evt.status = BT_STATUS_SUCCESS;
				bt_mem_cpy(&conn_evt.codec, &a2dp_conn->codec, sizeof(btsrv_a2dp_config_codec_t));
				btsrv_a2dp_user_callback(a2dp_conn->conn, evt, &conn_evt, sizeof(conn_evt));
			}

			a2dp_conn->state = BTSRV_A2DP_STATE_OPEN;
			if (s_btsrv_a2dp_ctx.a2dp_sbc_endpoint[0].info.a2dp_delay_report) {
				hostif_bt_a2dp_send_delay_report(a2dp_conn->conn, s_btsrv_a2dp_ctx.default_delay);
			}
			a2dp_conn->stream_cid = hostif_bt_a2dp_get_media_rx_cid(a2dp_conn->conn);
		}
		break;
	case BT_A2DP_MEDIA_STATE_START:
		{
			if ((a2dp_conn->flag & BTSRV_A2DP_FLAG_RECONFIGED) && (a2dp_conn->flag & BTSRV_A2DP_FLAG_CONNECTED)) {
				btsrv_a2dp_evt_reconfig_codec_ind_t reconf_ind;
				btsrv_a2dp_evt_t evt;
				evt = BTSRV_A2DP_EVT_RECONFIGED_CODEC_IND;
				a2dp_conn->flag &= ~BTSRV_A2DP_FLAG_RECONFIGED;
				reconf_ind.status = BT_STATUS_SUCCESS;
				bt_mem_cpy(&reconf_ind.codec, &a2dp_conn->codec, sizeof(btsrv_a2dp_config_codec_t));
				btsrv_a2dp_user_callback(a2dp_conn->conn, evt, &reconf_ind, sizeof(reconf_ind));
			}

			a2dp_conn->state = BTSRV_A2DP_STATE_STREAMING;
			btsrv_a2dp_evt_stream_start_ind_t start_ind;
			start_ind.status = BT_STATUS_SUCCESS;
			btsrv_a2dp_user_callback(conn, BTSRV_A2DP_EVT_STREAM_START_IND, &start_ind, sizeof(start_ind));
		}
		break;
	case BT_A2DP_MEDIA_STATE_CLOSE:
		{
			a2dp_conn->state = BTSRV_A2DP_STATE_CONFIGURED;
			btsrv_a2dp_evt_stream_suspend_ind_t suspend_ind;
			suspend_ind.status = BT_STATUS_SUCCESS;
			btsrv_a2dp_user_callback(conn, BTSRV_A2DP_EVT_STREAM_SUSPEND_IND, &suspend_ind, sizeof(suspend_ind));
		}
		break;
	case BT_A2DP_MEDIA_STATE_SUSPEND:
		{
			a2dp_conn->state = BTSRV_A2DP_STATE_OPEN;
			btsrv_a2dp_evt_stream_suspend_ind_t suspend_ind;
			suspend_ind.status = BT_STATUS_SUCCESS;
			btsrv_a2dp_user_callback(conn, BTSRV_A2DP_EVT_STREAM_SUSPEND_IND, &suspend_ind, sizeof(suspend_ind));
		}
		break;
	}

	return 0;
}

static void btsrv_a2dp_seted_codec_proc(struct bt_conn *conn, struct bt_a2dp_media_codec *codec, uint8_t cp_type)
{
	btsrv_a2dp_conn_t * a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn) {
		BT_LOG_WRN("No this conn: %p.", conn);
		return;
	}
	a2dp_conn->cp_type = cp_type;
	a2dp_conn->codec.type = codec->head.codec_type;
	a2dp_conn->codec.sample_rate = btsrv_convert_sample_rate(codec);
	if (BTSRV_A2DP_CODEC_TYPE_SBC == a2dp_conn->codec.type) {
		a2dp_conn->codec.sbc.chl_mode = codec->sbc.channel_mode;
		a2dp_conn->codec.sbc.alloc_method = codec->sbc.alloc_method;
		a2dp_conn->codec.sbc.subbands = codec->sbc.subbands;
		a2dp_conn->codec.sbc.block_len = codec->sbc.block_len;
		a2dp_conn->codec.sbc.max_bitpool = codec->sbc.max_bitpool;
	} else if (BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC == a2dp_conn->codec.type) {
		a2dp_conn->codec.aac.bit_rate = codec->aac.bit_rate0;
		a2dp_conn->codec.aac.bit_rate |= (codec->aac.bit_rate1 << 8);
		a2dp_conn->codec.aac.bit_rate |= (codec->aac.bit_rate2 << 16);
		a2dp_conn->codec.aac.channels = codec->aac.channels;
		a2dp_conn->codec.aac.object_type = codec->aac.obj_type;
	} else if (BTSRV_A2DP_CODEC_TYPE_VENDOR == a2dp_conn->codec.type){
		a2dp_conn->codec.vendor.vendor_id = codec->vendor.vendor_id;
		a2dp_conn->codec.vendor.vendor_codec_id = codec->vendor.vendor_codec_id;
		a2dp_conn->codec.vendor.spec_data[0] = codec->vendor.spec_data[0];
		a2dp_conn->codec.vendor.spec_data[1] = codec->vendor.spec_data[1];
		if(codec->vendor.vendor_id == BT_A2DP_VENDOR_LDAC && codec->vendor.vendor_codec_id == BT_A2DP_CODEC_LDAC){
			a2dp_conn->codec.type = BTSRV_A2DP_CODEC_TYPE_LDAC;
		}
	}
	BT_LOG_INF("hdl 0x%x codec %d freq %d cp %d", a2dp_conn->acl_handle, a2dp_conn->codec.type, a2dp_conn->codec.sample_rate, a2dp_conn->cp_type);
	if (a2dp_conn->state == BTSRV_A2DP_STATE_CONFIGURED ||
		a2dp_conn->state == BTSRV_A2DP_STATE_OPEN ||
		a2dp_conn->state ==BTSRV_A2DP_STATE_STREAMING) {
		a2dp_conn->flag |= BTSRV_A2DP_FLAG_RECONFIGED;
	}
	a2dp_conn->state = BTSRV_A2DP_STATE_CONFIGURED;
	if ((a2dp_conn->flag & BTSRV_A2DP_FLAG_INIT) && !(a2dp_conn->flag & BTSRV_A2DP_FLAG_RECONFIGED)) {
		hostif_bt_a2dp_open(a2dp_conn->conn);
	}
}


static void btsrv_a2dp_send_delay_report(uint16_t acl_handle, uint16_t delay_time)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find_by_handle(acl_handle);
	if (!a2dp_conn) {
		BT_LOG_ERR("No this device %x", acl_handle);
		btsrv_a2dp_evt_delayreport_cfm_t delayreport;
		delayreport.status = BT_STATUS_INVALID_PARAM;
		btsrv_a2dp_user_callback(a2dp_conn->conn, BTSRV_A2DP_EVT_SEND_DELAY_REPORT_CFM, &delayreport, sizeof(delayreport));
		return;
	}
	BT_LOG_INF("hdl: %x, delay: %d", acl_handle, delay_time);
	hostif_bt_a2dp_send_delay_report(a2dp_conn->conn, delay_time);
}

static void btsrv_a2dp_handle_connected_evt(struct bt_conn *conn)
{
	BT_LOG_INF("conn: %p", conn);
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn) {
		BT_LOG_ERR("No This Conn: 0x%x", (uint32_t)conn);
		return;
	}
	a2dp_conn->state = BTSRV_A2DP_STATE_CONNECTED;
	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_A2DP, BTSRV_BR_CONN_PROFILE_STATE_CONNECTED);

	if (a2dp_conn->flag & BTSRV_A2DP_FLAG_INIT) {
		hostif_bt_a2dp_discover(conn);
	}
}

static void btsrv_a2dp_get_capabilities(btsrv_a2dp_conn_t* a2dp_conn)
{
	if (!a2dp_conn->seid_list || !a2dp_conn->cap_idx) {
		BT_LOG_ERR("No sep list");
		return;
	}
	a2dp_conn->cap_idx--;
	while (a2dp_conn->cap_idx >= 0) {
		if (!a2dp_conn->seid_list[a2dp_conn->cap_idx].inuse &&
			a2dp_conn->seid_list[a2dp_conn->cap_idx].media_type == BT_AVDTP_MEDIA_TYPE_AUDIO &&
			a2dp_conn->seid_list[a2dp_conn->cap_idx].tsep == BT_A2DP_EP_SOURCE) {
			hostif_bt_a2dp_get_all_capabilities(a2dp_conn->conn, &a2dp_conn->seid_list[a2dp_conn->cap_idx]);
			return;
		}

		if (a2dp_conn->cap_idx == 0) {
			break;
		} else {
			a2dp_conn->cap_idx--;
		}
	}

	BT_LOG_ERR("No SEP can use");
}

static void btsrv_a2dp_handle_stack_evt(btsrv_a2dp_stack_info_t* info)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(info->conn);

	if (!a2dp_conn) {
		BT_LOG_ERR("con:%x", (uint32_t)info->conn);
		btsrv_a2dp_dump_conn();
		BT_ASSERT(a2dp_conn);
	}
	switch (info->evt) {
		case BT_A2DP_EVT_DEFLAY_REPORT_CFM:
		{
			if (a2dp_conn->state >= BTSRV_A2DP_STATE_OPEN) {
				btsrv_a2dp_evt_delayreport_cfm_t delayreport;
				delayreport.status = info->delayreport.status;
				btsrv_a2dp_user_callback(a2dp_conn->conn, BTSRV_A2DP_EVT_SEND_DELAY_REPORT_CFM, &delayreport, sizeof(delayreport));
			}
			break;
		}
		case BT_A2DP_EVT_DISCOVER_CFM:
		{
			if (info->status == BT_STATUS_SUCCESS && info->data > 0) {
				a2dp_conn->seid_num = info->data;
				a2dp_conn->seid_list = bt_mem_malloc(sizeof(struct bt_avdtp_seid_info) * a2dp_conn->seid_num);
				BT_ASSERT(a2dp_conn->seid_list);
				bt_mem_cpy(a2dp_conn->seid_list, info->value, sizeof(struct bt_avdtp_seid_info) * a2dp_conn->seid_num);
				a2dp_conn->cap_idx = a2dp_conn->seid_num;
				if (a2dp_conn->flag & BTSRV_A2DP_FLAG_INIT) {
					btsrv_a2dp_get_capabilities(a2dp_conn);
				}
			} else {
				BT_LOG_WRN("discover failed, wait peer init");
			}
			break;
		}
		case BT_A2DP_EVT_GET_CAPBAILITIES_CFM:
		{
			BT_LOG_INF("flag: %d, statue: %d", a2dp_conn->flag, info->status);
			if (a2dp_conn->flag & BTSRV_A2DP_FLAG_INIT) {
				if (info->status == BT_STATUS_SUCCESS) {
					hostif_bt_a2dp_set_configuration(a2dp_conn->conn);
				} else if (info->status == BT_STATUS_UNSUPPORT) {
					btsrv_a2dp_get_capabilities(a2dp_conn);
				}
			} 
			break;
		}
		case BT_A2DP_EVT_CONNECT_CFM:
		{
			if (info->status != BT_STATUS_SUCCESS) {
				btsrv_a2dp_evt_connect_cfm_t conn_cfm = {0};
				conn_cfm.status = BT_STATUS_FAIL;
				btsrv_a2dp_user_callback(a2dp_conn->conn, BTSRV_A2DP_EVT_CONNECT_CFM, &conn_cfm, sizeof(conn_cfm));
				btsrv_a2dp_conn_free(a2dp_conn);
			}
			break;
		}
		default:
			break;
	}
}

uint16_t btsrv_a2dp_get_stream_channel_cid(uint16_t hdl)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find_by_handle(hdl);
	if (!a2dp_conn) {
		BT_LOG_ERR("No this conn");
		return 0;
	}
	if (a2dp_conn->state < BTSRV_A2DP_STATE_OPEN) {
		return 0;
	}
	return a2dp_conn->stream_cid;
}

static void btsrv_a2dp_handle_disconnect_evt(struct bt_conn* conn)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn) {
		BT_LOG_ERR("No this conn");
		return;
	}
	btsrv_a2dp_evt_disconnect_ind_t disconn;
	disconn.status = BT_STATUS_SUCCESS;
	#ifdef CONFIG_TWS
	btsrv_event_notify(MSG_BTSRV_TWS, MSG_BTSRV_TWS_PHONE_ACTIVE_CHANGE, NULL);
	#endif
	btsrv_a2dp_user_callback(conn, BTSRV_A2DP_EVT_DISCONNECT_IND, &disconn, sizeof(disconn));
	btsrv_a2dp_conn_free(a2dp_conn);
	btsrv_br_conn_set_profile_state(conn, BTSRV_BR_CONN_PROFILE_ID_A2DP, BTSRV_BR_CONN_PROFILE_STATE_DISCONNECTED);
}

bool btsrv_a2dp_is_connected(struct bt_conn* conn)
{
	btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find(conn);
	if (!a2dp_conn) {
		BT_LOG_ERR("No this conn");
		return false;
	}
	return a2dp_conn->state == BTSRV_A2DP_STATE_CONNECTED ? true : false;
}

static bt_status_t btsrv_a2dp_message_handler(btsrv_message_id_t id, uint8_t* data, uint8_t len)
{
	switch (id) {
		case BTSRV_MSG_ID_A2DP_STOP:
			BT_LOG_INF("BA2DP stop");
			btsrv_a2dp_deinit();
			break;
		case BTSRV_MSG_ID_A2DP_CONNECT_TO:{
			BT_LOG_INF("BA2DP connect");
			uint16_t* handle = (uint16_t*)data;
			btsrv_a2dp_connect(*handle);
			break;
		}
		case BTSRV_MSG_ID_A2DP_DISCONNECT:
		{
			BT_LOG_INF("BA2DP disconnect");
			uint16_t* handle = (uint16_t*)data;
			btsrv_a2dp_disconnect(*handle);
			break;
		}
		case BTSRV_MSG_ID_A2DP_SEND_DELAY_REPORT:
		{
			uint16_t* p_data = (uint16_t*)data;
			uint16_t acl_handle = p_data[0];
			uint16_t delay = p_data[1];
			btsrv_a2dp_send_delay_report(acl_handle, delay);
			break;
		}

		case BTSRV_MSG_ID_A2DP_SET_CODEC_AVALIABLE:
		{
			uint32_t* p_data = (uint32_t*)data;
			btsrv_a2dp_codec_t codec = ((*p_data) >> 16) & 0xFFFF;
			bool available = (*p_data) & 0xFFFF ? true : false;
			btsrv_a2dp_set_codec_available(codec, available);
			break;
		}
		case BTSRV_MSG_ID_A2DP_CONNECTED:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)data;
			btsrv_a2dp_handle_connected_evt(p_data->conn);
			break;
		}
		case BTSRV_MSG_ID_A2DP_DISCONNECTED:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)data;
			btsrv_a2dp_handle_disconnect_evt(p_data->conn);
			break;
		}
		case BTSRV_MSG_ID_A2DP_MEDIA_STATE_CB:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)data;
			btsrv_a2dp_media_state_req_proc(p_data->conn, p_data->data);
			break;
		}
		case BTSRV_MSG_ID_A2DP_SET_CODEC_CB:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)data;
			if (p_data->status != BT_STATUS_SUCCESS) {
				BT_LOG_ERR("Config failed");
				break;
			}
			btsrv_a2dp_seted_codec_proc(p_data->conn, &p_data->codec, p_data->data);
		}
		case BTSRV_MSG_ID_A2DP_HANDLE_STACK_EVT:
		{
			btsrv_a2dp_stack_info_t* p_data = (btsrv_a2dp_stack_info_t*)data;
			btsrv_a2dp_handle_stack_evt(p_data);
			break;
		}

		case BTSRV_MSG_ID_A2DP_USER_STREAM_START:
		{
			BT_LOG_INF("BA2DP USER_STREAM_START");
			uint16_t* handle = (uint16_t*)data;
			btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find_by_handle(*handle);
			if (!a2dp_conn) {
				BT_LOG_ERR("No A2dp conn %x", *handle);
				return BT_STATUS_SUCCESS;
			}

			if (a2dp_conn->state != BTSRV_A2DP_STATE_STREAMING){
				BT_LOG_ERR("A2dp state %x", a2dp_conn->state);
				return BT_STATUS_SUCCESS;
			}

			btsrv_a2dp_evt_stream_start_ind_t start_ind;
			start_ind.status = BT_STATUS_LOCAL_HOST_PLAY;
			btsrv_a2dp_user_callback(a2dp_conn->conn, BTSRV_A2DP_EVT_STREAM_START_IND, &start_ind, sizeof(start_ind));
			break;
		}

		case BTSRV_MSG_ID_A2DP_USER_STREAM_SUSPEND:
		{
			BT_LOG_INF("BA2DP USER_STREAM_SUSPEND");
			uint16_t* handle = (uint16_t*)data;
			btsrv_a2dp_conn_t* a2dp_conn = btsrv_a2dp_conn_find_by_handle(*handle);
			if (!a2dp_conn) {
				BT_LOG_ERR("No A2dp conn %x", *handle);
				return BT_STATUS_SUCCESS;
			}
			btsrv_a2dp_evt_stream_suspend_ind_t suspend_ind;
			suspend_ind.status = BT_STATUS_LOCAL_HOST_TERM;
			btsrv_a2dp_user_callback(a2dp_conn->conn, BTSRV_A2DP_EVT_STREAM_SUSPEND_IND, &suspend_ind, sizeof(suspend_ind));
			break;
		}

		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

