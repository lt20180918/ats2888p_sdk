/*
 * Copyright (c) 2017 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt enging sco upload stream
 */
#include "bt_manager_internal.h"
#include "bt_manager_mem.h"
//#define DUMP_UPLOAD_DATA                       1

#define SCO_CVSD_TX_PAYLOAD_LEN                 (60)
/* Be carefull !
 * MSBC encode output for one frame, MUC 57byte, DSP 58byte.
 * is better process this diff by audio ??
 */
#define SCO_MSBC_TX_PAYLOAD_LEN                 (58)

#define BT_CONTROLER_KEEP_MAX_PKT			(20)

#define SCO_TX_PAYLOAD_LEN                  (124)

/** cace info ,used for cache stream */
typedef struct {
	uint16_t codec_type;
	uint16_t payload_size;
	uint8_t *payload;
	uint16_t payload_offset;
	uint8_t msbc_seq_num;
	uint8_t stop_flag;
	uint8_t drop_cnt;
#if DUMP_UPLOAD_DATA
	io_stream_t dump_stream;
#endif
} sco_upload_info_t;

static inline void _bt_manager_sco_upload_debug_data_rate(uint16_t acl_hdl, uint8_t len)
{
	static int start_time_stamp;
	static int received_data;
	static int frame_cnt;

	if (!start_time_stamp) {
		received_data = 0;
		start_time_stamp = k_cycle_get_32();
	}
	received_data += len;
	frame_cnt++;

	if ((k_cycle_get_32() - start_time_stamp) > 5 * sys_clock_hw_cycles_per_sec()) {
		if (start_time_stamp != 0) {
			SYS_LOG_INF("hdl 0x%x, sco upload data rate: %d b/s frame cnts: %d",acl_hdl, received_data / 5, frame_cnt);
		}
		frame_cnt = 0;
		received_data = 0;
		start_time_stamp = k_cycle_get_32();
	}
}



static uint8_t bt_manager_sco_stream_controler_pending_pkt(uint16_t acl_handle)
{
	#if 0
	btsrv_sco_pending_pkt_t pending_pkt = {0};

	btif_sco_get_pending_pkt(acl_handle, &pending_pkt);
	return (pending_pkt.host_pending + pending_pkt.controller_pending);
	#endif
	return 0;
}

static uint8_t _sco_upload_get_msbc_seq_num(sco_upload_info_t *info)
{
	static const uint8_t msbc_head_flag[4] = {0x08, 0x38, 0xc8, 0xf8};

	info->msbc_seq_num++;
	info->msbc_seq_num = (info->msbc_seq_num & 0x03);

	return msbc_head_flag[info->msbc_seq_num];
}

int sco_upload_stream_open(io_stream_t handle, stream_mode mode)
{
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;

	if (!info)
		return -EACCES;

	handle->mode = mode;
	info->stop_flag = 0;

	return 0;
}

static uint16_t bt_manager_sco_get_handle()
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();
	if (dev && dev->sco_connected) {
		return dev->hdl;
	}
	return 0;
}

static int sco_upload_stream_send_direct(io_stream_t handle, unsigned char *buf, int len)
{
	uint16_t acl_handle = bt_manager_sco_get_handle();
	if (!acl_handle) {
		SYS_LOG_ERR("NO SCO Device");
		return -ENXIO;
	}
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;
	int ret = 0;

	if (!info)
		return -EACCES;

	if (!acl_handle) {
		info->payload_offset = 0;
		return  len;
	}

	uint8_t *p_buf = info->payload;
	if (bt_manager_is_low_latency_mode()) {
		if(info->drop_cnt < 3) {
			info->drop_cnt++;
			return len;
		}
	}
	if (info->codec_type == BTSRV_HFP_CODEC_MASK_MSBC) {
		p_buf[info->payload_offset++] = 0x01;
		p_buf[info->payload_offset++] = _sco_upload_get_msbc_seq_num(info);

		bt_mem_cpy(&p_buf[info->payload_offset], buf, len);
		info->payload_offset += len;

		/**pending data*/
		p_buf[info->payload_offset] = 0;
	#if DUMP_UPLOAD_DATA
		if (info->dump_stream) {
			stream_write(info->dump_stream, p_buf, info->payload_offset);
		}
	#endif
		if (bt_manager_sco_stream_controler_pending_pkt(acl_handle) >= BT_CONTROLER_KEEP_MAX_PKT) {
			SYS_LOG_WRN("Sco controler pending!");
			info->payload_offset = 0;
			return -EBUSY;
		} else {
			ret = btif_hfp_audio_send_data(acl_handle, p_buf, info->payload_offset);
			if (ret) {
				SYS_LOG_WRN("sco send failed ret %d\n", ret);
			}
			_bt_manager_sco_upload_debug_data_rate(acl_handle, info->payload_offset);
		}
		info->payload_offset = 0;
	}
	else
	{
		if(info->payload_size >= info->payload_offset + len){
			bt_mem_cpy(&p_buf[info->payload_offset], buf, len);
			info->payload_offset += len;
		} else {
			SYS_LOG_WRN("buff overflow %d %d\n", info->payload_size,len);
		}

		if(info->payload_offset == info->payload_size) {
			if (bt_manager_sco_stream_controler_pending_pkt(acl_handle) >= BT_CONTROLER_KEEP_MAX_PKT) {
				SYS_LOG_WRN("Sco controler pending!");
				info->payload_offset = 0;
				return -EBUSY;
			} else {
				ret = btif_hfp_audio_send_data(acl_handle, p_buf, info->payload_offset);
				if (ret) {
					SYS_LOG_WRN("sco send failed ret %d\n", ret);
				}
				_bt_manager_sco_upload_debug_data_rate(acl_handle, info->payload_offset);
			}
			info->payload_offset = 0;
		}
	}

	return len;
}

int sco_upload_stream_write(io_stream_t handle, unsigned char *buf, int len)
{
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;
	int ret = 0;

	if (!info)
		return -EACCES;

	ret = sco_upload_stream_send_direct(handle, buf, len);

	return ret;
}

int sco_upload_stream_tell(io_stream_t handle)
{
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;

	if (!info)
		return -EACCES;

	return SCO_TX_PAYLOAD_LEN;
}

int sco_upload_stream_close(io_stream_t handle)
{
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;
	int res = 0;

	if (!info)
		return -EACCES;

	info->stop_flag = 1;

#if DUMP_UPLOAD_DATA
	if (info->dump_stream) {
		stream_close(info->dump_stream);
		stream_destroy(info->dump_stream);
	}
#endif
	return res;
}

int sco_upload_stream_destroy(io_stream_t handle)
{
	int res = 0;
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;

	if (!info){
		return -EACCES;
	}

	if (info->payload){
		bt_manager_mem_free(info->payload);
	}

	bt_manager_mem_free(info);
	handle->data = NULL;

	return res;
}
static int sco_upload_stream_get_space(io_stream_t handle)
{
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;

	if (!info)
		return -EACCES;

	return SCO_TX_PAYLOAD_LEN;
}

static int sco_upload_stream_get_length(io_stream_t handle)
{
	sco_upload_info_t *info = (sco_upload_info_t *)handle->data;
	uint16_t sco_hdl = bt_manager_sco_get_handle();
	uint32_t pending_data = 0;
	uint8_t pending_pkt = 0;

	if (!info) {
		return -EACCES;
	}

	if (sco_hdl) {
		pending_pkt = bt_manager_sco_stream_controler_pending_pkt(sco_hdl);
	}
	pending_data += (info->payload_size * pending_pkt);

	return pending_data;
}

int sco_upload_stream_init(io_stream_t handle, void *param)
{
	sco_upload_info_t *info = NULL;
	uint8_t hfp_codec_id = *(uint8_t *)param;

	info = bt_manager_mem_malloc(sizeof(sco_upload_info_t));
	if (!info) {
		SYS_LOG_ERR("cache stream info malloc failed\n");
		return -ENOMEM;
	}
	SYS_LOG_INF("\n");

	info->codec_type = hfp_codec_id;
	info->msbc_seq_num = 0;

	if (info->codec_type == BTSRV_HFP_CODEC_MASK_CVSD) {
		info->payload_size = SCO_CVSD_TX_PAYLOAD_LEN;
	} else {
		info->payload_size = SCO_MSBC_TX_PAYLOAD_LEN;
	}

	info->payload =  bt_manager_mem_malloc(SCO_TX_PAYLOAD_LEN);
	info->payload_offset = 0;
	info->drop_cnt = 0;

#if DUMP_UPLOAD_DATA
	info->dump_stream = file_stream_create("/SD:/sbc.msc");
	if (info->dump_stream) {
		stream_open(info->dump_stream, MODE_OUT);
	}
#endif
	handle->data = info;

	return 0;
}

const stream_ops_t sco_upload_stream_ops = {
	.init = sco_upload_stream_init,
	.open = sco_upload_stream_open,
	.read = NULL,
	.seek = NULL,
	.tell = sco_upload_stream_tell,
	.get_length = sco_upload_stream_get_length,
	.get_space = sco_upload_stream_get_space,
	.write = sco_upload_stream_write,
	.close = sco_upload_stream_close,
	.destroy = sco_upload_stream_destroy,
};

io_stream_t sco_upload_stream_create(uint8_t hfp_codec_id)
{
	return stream_create(&sco_upload_stream_ops, &hfp_codec_id);
}
