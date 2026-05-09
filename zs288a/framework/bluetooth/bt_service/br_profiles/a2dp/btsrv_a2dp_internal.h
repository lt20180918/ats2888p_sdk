#ifndef __BTSRV_A2DP_INTERNAL_H__
#define __BTSRV_A2DP_INTERNAL_H__

#include "btif_a2dp.h"
#include "btsrv_inner.h"
#include "btsrv_a2dp.h"

#define MEDIA_RTP_HEAD_LEN		12
#define AVDTP_SBC_HEADER_LEN	13
#define AVDTP_AAC_HEADER_LEN	16
#define AVDTP_LDAC_HEADER_LEN	13

enum {
	MEDIA_RTP_HEAD	   = 0x80,
	MEDIA_RTP_TYPE_SBC = 0x60,
	MEDIA_RTP_TYPE_AAC = 0x80,		/* 0x80 or 0x62 ?? */
};


bool btsrv_a2dp_is_stream_start(void);

bt_status_t btsrv_a2dp_init(btsrv_a2dp_init_t* param, btsrv_a2dp_evt_callback cb);

int btsrv_a2dp_deinit(void);
int btsrv_a2dp_connect(uint16_t handle);
int btsrv_a2dp_user_callback(struct bt_conn *conn, btsrv_a2dp_evt_t event,  void *param, int param_size);

int btsrv_a2dp_media_state_change(struct bt_conn *conn, uint8_t state);
int btsrv_a2dp_media_parser_frame_info(uint8_t codec_id, uint8_t *data, uint32_t data_len, uint16_t *frame_cnt, uint16_t *frame_len);
uint32_t btsrv_a2dp_media_cal_frame_time_us(uint8_t codec_id, uint8_t *data);
uint16_t btsrv_a2dp_media_cal_frame_samples(uint8_t codec_id, uint8_t *data);
uint8_t btsrv_a2dp_media_get_samples_rate(uint8_t codec_id, uint8_t *data);
uint8_t *btsrv_a2dp_media_get_zero_frame(uint8_t codec_id, uint16_t *len, uint8_t sample_rate);

uint16_t btsrv_a2dp_get_stream_channel_cid(uint16_t hdl);


#endif
