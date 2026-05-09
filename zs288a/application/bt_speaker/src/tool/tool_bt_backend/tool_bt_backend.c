
/*
 * Copyright (c) 2022 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief DAE tool bluetooth backend interface
 */
#include <kernel.h>
#include <string.h>
#include <stream.h>
#include <soc.h>
#include <stream.h>
#include <acts_ringbuf.h>

#define ACT_LOG_MODEL_ID ALF_MODEL_TOOL_BACKEND_BT
#include <mem_manager.h>
#include <tool_bt_inner_backend.h>
#include <tool_bt_backend.h>

#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#ifdef SYS_LOG_LEVEL
#undef SYS_LOG_LEVEL
#endif
#define SYS_LOG_LEVEL 4
#define SYS_LOG_DOMAIN "TM"
#include <logging/sys_log.h>

#if 1
#ifdef SYS_LOG_DBG
#undef SYS_LOG_DBG
#define SYS_LOG_DBG SYS_LOG_INF
#endif
#endif

#define TLV_TYPE_DAE_SUPPORT_FEATURES		0x09
#define SERVICE_ID_DAE		0xDA

#define DAE_SVC_SEND_BUFFER_SIZE	0x80
#define DAE_UNIT_SIZE			0x100

#define TLV_MAX_DATA_LENGTH	0x3fff
#define TLV_TYPE_ERROR_CODE	0x7f
#define TLV_TYPE_MAIN		0x80


#define ACK_BEFORE_RESPOND


enum svc_prot_state{
	PROT_STATE_IDLE,
	PROT_STATE_DATA,
};



struct tool_svc_prot_context {
	u8_t state;
	int send_buf_size;
	u8_t *send_buf;

	u8_t *read_buf;
	int read_len;
	int read_done_len;
	u8_t last_psn;
	u8_t host_features;
	u16_t dae_unit_size;

	io_stream_t sppble_stream;
	int sppble_stream_opened;
};

struct tool_svc_prot_head {
	u8_t svc_id;
	u16_t cmd;
	u16_t param_type;
	u16_t param_len;
} __attribute__((packed));

struct tool_tlv_head {
	u8_t type;
	u16_t len;
	u8_t value[0];
} __attribute__((packed));

struct tool_tlv_data {
	u8_t type;
	u16_t len;
	u16_t max_len;
	u8_t *value_ptr;
};

typedef int (*svc_prot_cmd_handler_t)(struct tool_svc_prot_context *ctx, u16_t param_len);
struct tool_svc_prot_cmd {
	u16_t cmd;
	u8_t need_ack;
	svc_prot_cmd_handler_t handler;
};

struct tool_backend_bt {
	struct tool_backend backend;
	struct tool_svc_prot_context svc_ctx;
    int sample_rate;
	char * dae_debug_buf;
	struct acts_ringbuf * ringbuf;
	dae_data_status_t dae_data_status;
	io_stream_t dae_debug_ring_stream;
};

/* for sppble_stream callback */
static struct tool_backend_bt *g_tool_backend_bt;

static int tool_svc_prot_get_rx_data(struct tool_svc_prot_context *ctx, u8_t *buf, int size)
{
	int read_size = 0;

	while (size > 0) {
		read_size = stream_read(ctx->sppble_stream, buf, size);
		if (read_size <= 0) {
//			SYS_LOG_ERR("need read %d bytes, but only got %d bytes",size, read_size);
			return -EIO;
		}

		int print_size = read_size;
		if(print_size > 32)
		{
			print_size = 32;
		}
		print_buffer(buf, 1, print_size, 16, 0);

		size -= read_size;
		buf += read_size;
	}


	return 0;
}

#if 0

static int tool_svc_prot_skip_rx_data(struct tool_svc_prot_context *ctx, int size)
{
	int err;
	u8_t c;

	while (size > 0) {
		err = tool_svc_prot_get_rx_data(ctx, &c, sizeof(u8_t));
		if (err) {
			ACT_LOG_ID_ERR(ALF_STR_svc_prot_skip_rx_data__FAILED_TO_GET_DATA, 0);
			return err;
		}

		size--;
	}

	return 0;
}

static int tool_svc_drop_all_rx_data(struct tool_svc_prot_context *ctx, int wait_ms)
{
	int err, data_len;

	while (wait_ms > 0) {
		data_len = stream_tell(ctx->sppble_stream);
		if (data_len > 0) {
			ACT_LOG_ID_INF(ALF_STR_svc_drop_all_rx_data__DROP_DATA_LEN_0XX, 1, data_len);

			err = tool_svc_prot_skip_rx_data(ctx, data_len);
			if (err)
				return err;
		}

		k_sleep(20);
		wait_ms -= 20;
	}

	return 0;
}


#endif

static u8_t *tool_tlv_pack(u8_t *buf, const struct tool_tlv_data *tlv)
{
	u16_t len;

	len = tlv->len;

	*buf++ = tlv->type;
	*buf++ = len & 0xff;
	*buf++ = len >> 8;

	if (tlv->value_ptr) {
		memcpy(buf, tlv->value_ptr, len);
		buf += len;
	}

	return buf;
}


static u8_t *tool_tlv_pack_data_from_ptr(u8_t *buf, u8_t type, u16_t len, u8_t * data_ptr)
{
	struct tool_tlv_data tlv;

	tlv.type = type;
	tlv.len = len;
	tlv.value_ptr = data_ptr;

	return tool_tlv_pack(buf, &tlv);
}

static int tool_tlv_unpack_head(struct tool_svc_prot_context *ctx, struct tool_tlv_data *tlv)
{
	int err, total_len;

	/* read type */
	err = tool_svc_prot_get_rx_data(ctx, &tlv->type, sizeof(tlv->type));
	if (err) {
		ACT_LOG_ID_ERR(ALF_STR_tlv_unpack_head__FAILED_TO_READ_TLV_T, 0);
		return err;
	}

	/* read length */
	err = tool_svc_prot_get_rx_data(ctx, (u8_t *)&tlv->len, sizeof(tlv->len));
	if (err) {
		ACT_LOG_ID_ERR(ALF_STR_tlv_unpack_head__FAILED_TO_READ_TLV_T, 0);
		return err;
	}

	total_len = sizeof(tlv->type) + sizeof(tlv->len);

	return total_len;
}

static int tool_tlv_unpack(struct tool_svc_prot_context *ctx, struct tool_tlv_data *tlv)
{
	u16_t data_len;
	int err, total_len;

	total_len = tool_tlv_unpack_head(ctx, tlv);
	if (tlv->len <= 0)
		return total_len;

	data_len = tlv->len;
	if (data_len > tlv->max_len) {
		data_len = tlv->max_len;
	}

	/* read value */
	if (tlv->value_ptr) {
		err = tool_svc_prot_get_rx_data(ctx, tlv->value_ptr, data_len);
		if (err) {
			ACT_LOG_ID_ERR(ALF_STR_tlv_unpack__FAILED_TO_READ_TLV_V, 0);
			return err;
		}

		total_len += data_len;
	}

	return total_len;
}

static int tool_tlv_unpack_data(struct tool_svc_prot_context *ctx, u8_t type, int *len,
		u8_t *value_ptr, int max_len)
{
	struct tool_tlv_data tlv;
	int rlen;

	tlv.value_ptr = value_ptr;
	tlv.max_len = max_len;

	rlen = tool_tlv_unpack(ctx, &tlv);
	if (rlen < 0) {
		ACT_LOG_ID_ERR(ALF_STR_tlv_unpack_data__TLV_UNPACK_FAILED_ER, 1, rlen);
		return rlen;
	}

	if (tlv.type != type) {
		ACT_LOG_ID_ERR(ALF_STR_tlv_unpack_data__UNMATCHED_TYPE_NEED_, 2, type, tlv.type);
		return -EIO;
	}

	if (len)
		*len = tlv.len;

	return rlen;
}

static int tool_svc_prot_send_data(struct tool_svc_prot_context *ctx, u8_t *buf, int size)
{
	int err;

	err = stream_write(ctx->sppble_stream, buf, size);
	if (err < 0) {
		ACT_LOG_ID_ERR(ALF_STR_svc_prot_send_data__FAILED_TO_SEND_DATA_, 2, size, err);
		return -EIO;
	}

	SYS_LOG_DBG("");
	print_buffer(buf, 1, err, 16, 0);

	return 0;
}



#define DAE_CMD_ACK                         (0X0000)

#define DAE_CMD_H2D_ACK						(DAE_CMD_ACK)
#define DAE_CMD_H2D_GET_IC_ID               (0X1F00)
#define DAE_CMD_H2D_GET_SAMPLE_RATE         (0X1F01)
#define DAE_CMD_H2D_GET_EFFECT_INFO         (0X1F02)
#define DAE_CMD_H2D_SET_EXC_EFFECT_NUM      (0X1F03)
#define DAE_CMD_H2D_SET_LOW_LATENCY         (0X1F04)
#define DAE_CMD_H2D_GET_LOW_LATENCY_STATUS  (0X1F05)
#define DAE_CMD_H2D_SET_MULTI_LINK          (0X1F06)
#define DAE_CMD_H2D_GET_TWS_TEAM_STATUS     (0X1F07)
#define DAE_CMD_H2D_SET_APT                 (0X1F08)
#define DAE_CMD_H2D_GET_APT_STATUS          (0X1F09)
#define DAE_CMD_H2D_GET_APPKEY_VALUE        (0X1F0A)
#define DAE_CMD_H2D_SET_APPKEY_VALUE        (0X1F0B)
#define DAE_CMD_H2D_TRANSMIT_START          (0X1F10)
#define DAE_CMD_H2D_TRANSMIT_DATA           (0X1F11)
#define DAE_CMD_H2D_TRANSMIT_FINISH         (0X1F12)
#define DAE_CMD_H2D_SET_DAC_GAIN            (0X1F13)
#define DAE_CMD_H2D_SET_CURRENT_VOL         (0X1F14)
#define DAE_CMD_H2D_SAVE_CURRENT_EFFECT     (0X1F15)
#define DAE_CMD_H2D_SAVE_CURRENT_APPKEY     (0X1F16)
#define DAE_CMD_H2D_SAVE_CURRENT_DAC_GAIN   (0X1F17)


#define DAE_CMD_D2H_SEND_IC_ID              (0X1A00)
#define DAE_CMD_D2H_SEND_SAMPLE_RATE        (0X1A01)
#define DAE_CMD_D2H_SEND_EFFECT_INFO		(0X1A02)
#define DAE_CMD_D2H_SEND_LOW_LATENCY_STATUS (0X1A05)
#define DAE_CMD_D2H_SEND_TWS_STATUS         (0X1A07)
#define DAE_CMD_D2H_SEND_APT_STATUS         (0X1A09)
#define DAE_CMD_D2H_SEND_APPKEY_INFO        (0X1A0A)
#define DAE_CMD_D2H_TRANSMIT_DATA_REQUEST   (0X1A11)
#define DAE_CMD_D2H_TRANSMIT_DATA_RESET     (0X1A12)
#define DAE_CMD_D2H_SEND_CURRENT_APP_TYPE   (0X1A13)


int dae_bt_send_cmd(struct tool_svc_prot_context *ctx, u16_t cmd, u16_t prarm_type, u8_t *buf, int size)
{
	struct tool_svc_prot_head *head;
	int err;

	head = (struct tool_svc_prot_head *)buf;
	head->svc_id = SERVICE_ID_DAE;
	head->cmd = cmd;
	head->param_type = prarm_type;
	head->param_len = size - sizeof(struct tool_svc_prot_head);

	SYS_LOG_DBG("cmd 0x%x\n", cmd);
	//print_buffer(buf, 1, 16, 16, 0);
	err = tool_svc_prot_send_data(ctx, buf, size);
	if (err) {
		SYS_LOG_DBG("send cmd 0x%x err %d\n", cmd, err);
		return err;
	}

	return 0;
}


int pack_cmd_param_and_send(struct tool_svc_prot_context *ctx, u16_t cmd, u8_t len, u8_t* param_ptr)
{
	u8_t *send_buf;
	int err, send_len;

	send_buf = ctx->send_buf + sizeof(struct tool_svc_prot_head);
	send_buf = tool_tlv_pack_data_from_ptr(send_buf, 0x00, len, param_ptr);
	send_len = send_buf - ctx->send_buf;

	err = dae_bt_send_cmd(ctx, cmd, 0, ctx->send_buf, send_len);

	if (err) {
		SYS_LOG_DBG("send  cmd 0x%x ack err\n", cmd);
	}

	return err;
}


int unpack_tlv_data_to_ptr(struct tool_svc_prot_context *ctx, u8_t data_len, u8_t* data_ptr, u8_t type)
{
	int rlen;
	int tlv_len;

	rlen = tool_tlv_unpack_data(ctx, type, &tlv_len, data_ptr, data_len);

	if (rlen < 0) {
		SYS_LOG_DBG("%s  unpack err  %d\n", __func__, rlen);
		goto out;
	}

	SYS_LOG_DBG("[%s]:tlv len %d,\n", __func__, tlv_len);


out:
	return rlen;

}


int dae_cmd_ack(struct tool_svc_prot_context *ctx, u16_t cmd, u16_t err_type)
{
	int err;
	u16_t param[2] = {0, 0};

	u16_t err_code = err_type?0xffff:0;

	param[0] = (cmd);

	param[1] = (err_code);

	err = pack_cmd_param_and_send(ctx, DAE_CMD_ACK, 4, (u8_t*)param);

	if (err) {
		SYS_LOG_DBG("send  cmd 0x%x ack err\n", cmd);
	}

	return err;
}

#if 0
int dae_bt_wait_ack(u16_t cmd, u16_t *ack )
{
	struct tool_svc_prot_head head;
	int err;
	int times = 5;
	struct tool_svc_prot_context *ctx = &g_tool_backend_bt->svc_ctx;

	if (ctx->state != PROT_STATE_IDLE) {
		SYS_LOG_DBG("[%s] svc state is not idle\n",__func__);
		err =  -EIO;
		goto out;
	}

	ctx->state = PROT_STATE_DATA;

retry:
	err = tool_svc_prot_get_rx_data(ctx, (u8_t *)&head, sizeof(struct tool_svc_prot_head));
	if (err) {
		err =  -EIO;
		goto err;
	}

	SYS_LOG_DBG("[%s]:svc head: svc_id 0x%x, cmd_id 0x%x, param type 0x%x, len 0x%x\n",
			__func__,head.svc_id, head.cmd, head.param_type, head.param_len);

	if (head.svc_id != SERVICE_ID_DAE) {
		SYS_LOG_ERR("svc id is not 0x%x\n", SERVICE_ID_DAE);
		err =  -EIO;
		goto err;
	}

	if (head.param_type != 0) {
		SYS_LOG_ERR("param_type is %d not 0\n", head.param_type);
		err =  -EIO;
		goto err;
	}

	if (head.cmd != DAE_CMD_ACK){
		SYS_LOG_ERR("cmd is 0x%x not 0x%x\n", head.cmd, DAE_CMD_ACK);
		err =  -EIO;
		goto err;
	}

	u16_t ack_data[2] = {0, 0};
	int unpack_ret = unpack_tlv_data_to_ptr(ctx, 4, (u8_t*)ack_data, 0);

	if(ack_data[0] != cmd)
	{
		SYS_LOG_ERR("ack cmd is 0x%x not 0x%x\n", ack_data[0], cmd);
	}

	*ack =  ack_data[1];

	if(unpack_ret != 2)
	{
		SYS_LOG_ERR("receive ack err ");
	}

out:
	SYS_LOG_DBG("receive ack cmd 0x%x ack, 0x%x\n",cmd, *ack);
	ctx->state = PROT_STATE_IDLE;
	return 0;

err:
	times --;
	if(times)
	{
		os_sleep(10);
		goto retry;
	}

	ctx->state = PROT_STATE_IDLE;
	return -1;
}
#endif

int dae_cmd_d2h_send_current_app_type(struct tool_svc_prot_context *ctx)
{
	u8_t app_type = 0x88;
	//TODO get current app and set app_type
	int err = pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_CURRENT_APP_TYPE, 1, &app_type);
	return err;
}

int dae_cmd_h2d_set_multi_link(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	int err = 0;
	u8_t multi_link;
	int rlen;

	SYS_LOG_DBG("param_len %d", param_len);
	rlen = unpack_tlv_data_to_ptr(ctx, 1, &multi_link, 0);

	if (rlen != param_len) {
		SYS_LOG_DBG("[%s] cmd is wrong %d\n",__func__, rlen);
		err = -1;
	}

	dae_tool_set_multi_link();

#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_SET_MULTI_LINK, err);
#endif

	if(!err)
		dae_cmd_d2h_send_current_app_type(ctx);

	ctx->state = PROT_STATE_IDLE;

	return err;
}


int dae_cmd_h2d_ack (struct tool_svc_prot_context *ctx, u16_t param_len)
{

	int err = 0;
	u16_t param[2] = {0};
	int rlen;

	SYS_LOG_DBG("param_len %d", param_len);
	rlen = unpack_tlv_data_to_ptr(ctx, 4, (char *)param, 0);

	if( param_len != rlen)
	{
		SYS_LOG_ERR("data len err %d, %d", param_len,rlen);
		err =  -1;
		goto out;
	}

	SYS_LOG_DBG("cmd 0x%x, err 0x%x", param[0], param[1]);

out:
	return err;
}

int dae_cmd_h2d_get_ic_id (struct tool_svc_prot_context *ctx, u16_t param_len)
{
	//TODO get chip id
	u16_t ic_id = 2833;

	SYS_LOG_DBG("param_len %d", param_len);
	unpack_tlv_data_to_ptr(ctx, 0, NULL, 0);
#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_IC_ID, 0);
#endif

	int err = pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_IC_ID, 2, (u8_t*)(&ic_id));

	/* reset state to idle anyway */
	ctx->state = PROT_STATE_IDLE;

	return err;
}

int dae_cmd_clean_param_len(struct tool_svc_prot_context *ctx,int param_len)
{
	if(param_len){
#define DATA_SIZE (32)
		int read_size = param_len;
		char temp[DATA_SIZE] = {0};

		while(read_size){
			int rlen,  read_len = 0;
			if(read_size  >=  DATA_SIZE)
			{
				read_len =  DATA_SIZE;
			}else{
				read_len =  read_size;
			}

			rlen = unpack_tlv_data_to_ptr(ctx, read_len, (u8_t*)(temp), 0);

			read_size -= rlen;

			if(rlen != read_len){
				SYS_LOG_DBG("pack err\n");
			}
		}
	}
	return 0;
}



int dae_cmd_h2d_get_sample_rate(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	//TODO get current_dsp input playback sample rate

	SYS_LOG_DBG("param_len %d", param_len);

	int sr = 0;
	int ret = dae_tool_get_audio_effect_input_sample_rate(&sr);

#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_SAMPLE_RATE, 0);
#endif

	//dae_cmd_clean_param_len(ctx, param_len);
	unpack_tlv_data_to_ptr(ctx, 0, NULL, 0);

	SYS_LOG_DBG("sample_rate %d", sr);

	if(!sr || ret){
		SYS_LOG_ERR("get sample_rate err");
		return -1;
	}

   g_tool_backend_bt->sample_rate = sr;

	return pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_SAMPLE_RATE, 2, ((u8_t*)(&sr)));
}


int dae_cmd_h2d_get_effect_info(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	u16_t param[2] = {0, 0};
	u16_t total_effect_num = 4;
	u16_t current_effect_index = 1;

#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_EFFECT_INFO, 0);
#endif

	SYS_LOG_DBG("param_len %d", param_len);
	unpack_tlv_data_to_ptr(ctx, 0, NULL, 0);

	param[0] = (total_effect_num);
	param[1] = (current_effect_index);

	return pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_EFFECT_INFO, 4, ((u8_t*)param));
}

int dae_cmd_h2d_set_exc_effect_num(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	u16_t effect_index = 0;
	int rlen =  unpack_tlv_data_to_ptr(ctx, 2, (u8_t*)(&effect_index), 0);
	if(rlen == param_len){
		effect_index = (effect_index);
		SYS_LOG_DBG("[%s] need to Change %d\n",__func__, effect_index);

		//TODO need to excute effect change
		rlen = 0;
	}

	SYS_LOG_DBG("param_len %d", param_len);
	return rlen;

}

int dae_cmd_h2d_set_low_latency(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	u8_t low_latency = 0;
	int rlen =  unpack_tlv_data_to_ptr(ctx, 1, (u8_t*)(&low_latency), 0);

	SYS_LOG_DBG("param_len %d", param_len);
	if(rlen == param_len){
		SYS_LOG_DBG("[%s] need to Change %d\n",__func__, low_latency);
		//TODO need to set low_latency
		rlen = 0;
	}

	return rlen;
}


int dae_cmd_h2d_get_low_latency_status(struct tool_svc_prot_context *ctx, u16_t param_len)
{

	//TODO get low_latency status
	u8_t param = 0;
#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_LOW_LATENCY_STATUS, 0);
#endif
	SYS_LOG_DBG("param_len %d", param_len);
	unpack_tlv_data_to_ptr(ctx, 0, NULL, 0);
	return pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_LOW_LATENCY_STATUS, 1, ((u8_t*)&param));
}

int dae_cmd_h2d_get_tws_team_status(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	//TODO get tws status
	u8_t param = 0;
#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_TWS_TEAM_STATUS, 0);
#endif
	SYS_LOG_DBG("param_len %d", param_len);
	return pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_TWS_STATUS, 1, ((u8_t*)&param));
}

int dae_cmd_h2d_set_apt(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	SYS_LOG_DBG("param_len %d", param_len);
	// TODO set apt ??
	return 0;
}


int dae_cmd_h2d_get_apt_status(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	//TODO get apt status
	u8_t param = 0;

#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_APT_STATUS, 0);
#endif
	unpack_tlv_data_to_ptr(ctx, 0, NULL, 0);

	SYS_LOG_DBG("param_len %d", param_len);
	return pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_APT_STATUS, 1, ((u8_t*)&param));
}



int dae_cmd_h2d_get_appkey_value(struct tool_svc_prot_context *ctx, u16_t param_len)
{

	u16_t data = 0;
	int rlen =  unpack_tlv_data_to_ptr(ctx, 2, (u8_t*)(&data), 0);

	if(rlen != param_len)
	{
#ifdef ACK_BEFORE_RESPOND
		dae_cmd_ack(ctx, DAE_CMD_H2D_GET_APPKEY_VALUE, 0);
#endif
		return -1;
	}

	u16_t index = (data);

	// TODO get appkey value from dsp/dae
	u16_t param = 0x1fff;
	param = (param);

	SYS_LOG_DBG("[%s] get appkey_val[%d]\n",__func__, index);

#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_GET_APPKEY_VALUE, 0);
#endif

	SYS_LOG_DBG("param_len %d", param_len);
	return pack_cmd_param_and_send(ctx, DAE_CMD_D2H_SEND_EFFECT_INFO, 2, ((u8_t*)&param));

}

int dae_cmd_h2d_set_appkey_value(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	u16_t data[2] ={0, 0};
	int rlen =  unpack_tlv_data_to_ptr(ctx, 4, (u8_t*)(&data), 0);
	if(rlen == param_len){
		u16_t appkey_index = (data[0]);
		u16_t appkey_value = (data[1]);
		SYS_LOG_DBG("[%s] appkey_val[%d]= 0x%x\n",__func__, appkey_index, appkey_value);

		rlen = 0;
	}
	SYS_LOG_DBG("param_len %d", param_len);
	return rlen;
}

typedef struct dae_transmit_data{
	u8_t	frame_index;
	u8_t	data_len;
	u16_t	data_offset;
}dae_transmit_data_t;


typedef struct dae_transmit_status{
	u8_t	next_index;
	u16_t	next_offset;
}dae_transmit_status_t;

static dae_transmit_status_t g_dae_transmit_status;

int dae_cmd_d2h_transmit_data_reset(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	g_dae_transmit_status.next_index = 0;
	g_dae_transmit_status.next_offset = 0;
	g_tool_backend_bt->dae_data_status = DAE_DATA_IDLE;

	io_stream_t stream = g_tool_backend_bt->dae_debug_ring_stream;
	stream_flush(stream);
	memset(g_tool_backend_bt->dae_debug_buf, 0, MALLEUS_DAE_PARAM_SIZE);

	SYS_LOG_DBG("param_len %d", param_len);
	pack_cmd_param_and_send(ctx, DAE_CMD_D2H_TRANSMIT_DATA_RESET, 0, NULL);

	return 0;
}

int dae_cmd_h2d_transmit_start(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	g_dae_transmit_status.next_index = 0;
	g_dae_transmit_status.next_offset = 0;

	g_tool_backend_bt->dae_data_status = DAE_DATA_TRANSMITTING;

	io_stream_t stream = g_tool_backend_bt->dae_debug_ring_stream;
	stream_flush(stream);
	memset(g_tool_backend_bt->dae_debug_buf, 0, MALLEUS_DAE_PARAM_SIZE);

	dae_cmd_clean_param_len(ctx, param_len);

	SYS_LOG_DBG("param_len %d", param_len);

#ifdef ACK_BEFORE_RESPOND
	dae_cmd_ack(ctx, DAE_CMD_H2D_TRANSMIT_START, 0);
#endif

	pack_cmd_param_and_send(ctx, DAE_CMD_D2H_TRANSMIT_DATA_REQUEST, 0, NULL);
	return 0;
}


int dae_cmd_h2d_transmit_data(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	int ret = 0;
#define BUFFER_SIZE 255
	char trans_data_buf[BUFFER_SIZE] = {0};
	dae_transmit_data_t dae_transmit;

	if(param_len > BUFFER_SIZE){

		SYS_LOG_ERR("data len err larger than %d", BUFFER_SIZE);
		return -1;
	}

	u16_t pack_len = param_len;

	SYS_LOG_DBG(" param_len %d",param_len);
	int rlen =  unpack_tlv_data_to_ptr(ctx, pack_len, (u8_t*)(trans_data_buf), 0);

	pack_len -= rlen;

	memcpy(&(dae_transmit.frame_index), trans_data_buf, sizeof(dae_transmit_data_t));
	SYS_LOG_DBG("frame_index %d, data_len %d. data_offset %d\n", dae_transmit.frame_index, dae_transmit.data_len, dae_transmit.data_offset);

	char * trans_data = trans_data_buf + sizeof(dae_transmit_data_t);

	if(dae_transmit.frame_index != g_dae_transmit_status.next_index ){
		SYS_LOG_ERR("index err, next_index %d\n", g_dae_transmit_status.next_index);
		ret = -1;
		goto out;
	}

	if(dae_transmit.data_offset != g_dae_transmit_status.next_offset){
		SYS_LOG_ERR("offset err, next_offset %d\n", g_dae_transmit_status.next_offset);
		ret = -2;
		goto out;
	}


	print_buffer(trans_data, 1, 16, 16, 0);

	if( !pack_len )
	{
		io_stream_t stream = g_tool_backend_bt->dae_debug_ring_stream;

		int space = stream_get_space(stream);
		int len = stream_get_length(stream);
		if(space >= dae_transmit.data_len && len == dae_transmit.data_offset){
			stream_write(stream, trans_data, dae_transmit.data_len);
		}else{
			SYS_LOG_ERR("stream: space %d, len %d \n", space, len);
			SYS_LOG_ERR("data: offset %d, len %d \n", dae_transmit.data_offset, dae_transmit.data_len);
			ret = -3;
			goto out;
		}

		g_dae_transmit_status.next_offset = dae_transmit.data_offset + dae_transmit.data_len;
		g_dae_transmit_status.next_index = ++dae_transmit.frame_index;

		dae_cmd_ack(ctx, DAE_CMD_H2D_TRANSMIT_DATA, 0);

		pack_cmd_param_and_send(ctx, DAE_CMD_D2H_TRANSMIT_DATA_REQUEST, 0, NULL);
		return 0;
	}else{
		SYS_LOG_ERR("unpack error left %d\n", pack_len);
		ret = -4;
		goto out;
	}


out:

	SYS_LOG_ERR("unpack error type %d\n", ret);
	dae_cmd_ack(ctx, DAE_CMD_H2D_TRANSMIT_DATA, ret);
	dae_cmd_d2h_transmit_data_reset(ctx, 0);
	return ret;
}

int dae_cmd_h2d_transmit_finish(struct tool_svc_prot_context *ctx, u16_t param_len)
{
	SYS_LOG_DBG("param_len %d", param_len);
	//TODO confirm data wether receive perfectly
	int flag_receive_unperfectly = 0;

	unpack_tlv_data_to_ptr(ctx, 0, NULL, 0);

	if(!flag_receive_unperfectly)
	{
		g_tool_backend_bt->dae_data_status = DAE_DATA_FISHED;
		//TODO start update dae param
	}else{

	}


	return flag_receive_unperfectly;
}

#if 0
	int dae_cmd_h2d_set_dac_gain            (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_h2d_set_current_vol         (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_h2d_save_current_effect     (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_h2d_save_current_appkey     (struct tool_svc_prot_context *ctx, u16_t param_len)
int dae_cmd_h2d_save_current_dac_gain   (struct tool_svc_prot_context *ctx, u16_t param_len)

	int dae_cmd_d2h_send_low_latency_status (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_d2h_send_tws_status         (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_d2h_send_apt_status         (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_d2h_send_appkey_info        (struct tool_svc_prot_context *ctx, u16_t param_len)
	int dae_cmd_d2h_transmit_data_request   (struct tool_svc_prot_context *ctx, u16_t param_len)

#endif

	static struct tool_svc_prot_cmd tool_svc_cmds[] = {
		{DAE_CMD_H2D_SET_MULTI_LINK, 0, dae_cmd_h2d_set_multi_link,},
		{DAE_CMD_H2D_GET_IC_ID, 0, dae_cmd_h2d_get_ic_id,},
		{DAE_CMD_H2D_GET_SAMPLE_RATE, 0, dae_cmd_h2d_get_sample_rate,},
		{DAE_CMD_H2D_GET_EFFECT_INFO, 0, dae_cmd_h2d_get_effect_info,},
		{DAE_CMD_H2D_SET_EXC_EFFECT_NUM, 1, dae_cmd_h2d_set_exc_effect_num,},
		{DAE_CMD_H2D_SET_LOW_LATENCY, 1, dae_cmd_h2d_set_low_latency,},
		{DAE_CMD_H2D_GET_LOW_LATENCY_STATUS, 0, dae_cmd_h2d_get_low_latency_status,},
		{DAE_CMD_H2D_GET_TWS_TEAM_STATUS, 0, dae_cmd_h2d_get_tws_team_status,},
		{DAE_CMD_H2D_SET_APT, 1, dae_cmd_h2d_set_apt,},
		{DAE_CMD_H2D_GET_APT_STATUS, 0, dae_cmd_h2d_get_apt_status,},
		{DAE_CMD_H2D_GET_APPKEY_VALUE, 0, dae_cmd_h2d_get_appkey_value,},
		{DAE_CMD_H2D_SET_APPKEY_VALUE, 1, dae_cmd_h2d_set_appkey_value,},
		{DAE_CMD_H2D_TRANSMIT_START, 0, dae_cmd_h2d_transmit_start,},
		{DAE_CMD_H2D_TRANSMIT_DATA, 0, dae_cmd_h2d_transmit_data,},
		{DAE_CMD_H2D_TRANSMIT_FINISH, 1, dae_cmd_h2d_transmit_finish,},
		{DAE_CMD_H2D_ACK, 0, dae_cmd_h2d_ack,},

	};


int dae_process_command(u32_t *processed_cmd)
{
	struct tool_svc_prot_head head;
	svc_prot_cmd_handler_t cmd_handler;
	int i, err;

	struct tool_svc_prot_context *ctx = &g_tool_backend_bt->svc_ctx;

	if (ctx->state != PROT_STATE_IDLE) {
		SYS_LOG_DBG("svc state is not idle\n");
		err =  -EIO;
		goto out;
	}

	err = tool_svc_prot_get_rx_data(ctx, (u8_t *)&head, sizeof(struct tool_svc_prot_head));
	if (err) {
		//SYS_LOG_DBG(" svc state is not idle\n");
		err =  -EIO;
		goto out;
	}

	SYS_LOG_DBG(":svc head: svc_id 0x%x, cmd_id 0x%x, param type 0x%x, len 0x%x\n"
		    ,head.svc_id, head.cmd, head.param_type, head.param_len);

	ctx->state = PROT_STATE_DATA;

	if (head.svc_id != SERVICE_ID_DAE) {
		SYS_LOG_ERR("svc id is not 0x%x\n", SERVICE_ID_DAE);
		err =  -EIO;
		goto out;
	}


	if (head.param_type != 0) {
		SYS_LOG_ERR("param_type is %d not 0\n", head.param_type);
		err =  -EIO;
		goto out;
	}


	for (i = 0; i < ARRAY_SIZE(tool_svc_cmds); i++) {
		if (tool_svc_cmds[i].cmd == head.cmd) {
			cmd_handler = tool_svc_cmds[i].handler;
			err = cmd_handler(ctx, head.param_len);
			if (processed_cmd){
				*processed_cmd = head.cmd;
			}

			if(tool_svc_cmds[i].need_ack){
				dae_cmd_ack(ctx, tool_svc_cmds[i].cmd, err?0xffff:0);
			}

			if (err) {
				SYS_LOG_ERR("cmd_handler %08x, err: %d",  (int)cmd_handler, err);
                goto out;
			}
		}
	}

	if (i > ARRAY_SIZE(tool_svc_cmds)) {
		SYS_LOG_ERR("invalid cmd: 0x%x",  head.cmd);
		err =  -2;
		goto out;
	}

out:

	ctx->state = PROT_STATE_IDLE;

	if (processed_cmd){
		*processed_cmd = 0;
	}

	return err;
}


int tool_backend_bt_ioctl(struct tool_backend *backend, int cmd, unsigned int param, int* data)
{

//	SYS_LOG_DBG(" cmd %d, param %d\n", cmd, param);

	switch (cmd) {

		case DAE_BACKEND_IOCTL_GET_BUFFER_ADDR:
			*data = (int)g_tool_backend_bt->dae_debug_buf;
			break;

		case DAE_BACKEND_IOCTL_GET_DATA_LEN:
		{
			 *data = stream_get_length(g_tool_backend_bt->dae_debug_ring_stream);
		}
			break;

		case DAE_BACKEND_IOCTL_GET_DATA_STATUS:
			*data = g_tool_backend_bt->dae_data_status;
			break;

		case DAE_BACKEND_IOCTL_SET_DATA_STATUS:
			g_tool_backend_bt->dae_data_status = param;
			break;
        case DAE_BACKEND_IOCTL_GET_SAMPLE_RATE:
            *data = g_tool_backend_bt->sample_rate;
            break;
		default:
			return -1;
			break;
	}

	return 0;
}

int tool_backend_bt_read(struct tool_backend *backend, int offset, void *buf, int size)
{
#if 0
	struct tool_backend_bt *backend_bt = CONTAINER_OF(backend,
			struct tool_backend_bt, backend);
	struct tool_svc_prot_context *svc_ctx = &backend_bt->svc_ctx;
	int err, retry_times = 0;
	u32_t processed_cmd;

	err = 0;
	ACT_LOG_ID_INF(ALF_STR_ota_backend_bt_read__OFFSET_0XX_SIZE_D_BU, 3, offset, size, buf);

try_again:


	while (svc_ctx->read_done_len != size) {
		err = dae_process_command(&processed_cmd);
		if (err) {
			ACT_LOG_ID_INF(ALF_STR_ota_backend_bt_read__RETRUN_ERR_D, 1, err);
			break;
		}
#if 0
		if(processed_cmd == OTA_CMD_H2D_NEGOTIATION_RESULT){
			offset += svc_ctx->read_done_len;
			buf += svc_ctx->read_done_len;
			size -= svc_ctx->read_done_len;

			goto try_again;
		}
#endif
		ACT_LOG_ID_DBG(ALF_STR_ota_backend_bt_read__READ_DONE_LEN_SIZE_D, 1, svc_ctx->read_done_len);
	}

	if (err && retry_times < 1) {
		/* wait 500ms and drop all data in stream buffer */
		tool_svc_drop_all_rx_data(svc_ctx, 500);

		svc_ctx->state = PROT_STATE_IDLE;
		retry_times++;

		ACT_LOG_ID_INF(ALF_STR_ota_backend_bt_read__REREAD_OFFSET_0XX_SI, 3, offset, size, buf);
		goto try_again;
	}


	return err;
#else
	return 0;
#endif
}

static io_stream_t dae_create_debug_stream_buf(struct acts_ringbuf * *ringbuf)
{

	struct acts_ringbuf * rbuf = acts_ringbuf_alloc(MALLEUS_DAE_PARAM_SIZE);
	if (!rbuf){
		SYS_LOG_ERR("alloc ringbuf failed\n");
		goto error;
	}

	*ringbuf = rbuf;
	io_stream_t rbuf_stream = stream_create(TYPE_RINGBUFF_STREAM, rbuf);
	if(!rbuf_stream){
		SYS_LOG_ERR("create ringbuf stream failed\n");
		goto error;
	}

	SYS_LOG_DBG("create ringbuf stream success %p\n", rbuf_stream);
	return rbuf_stream;
error:
	return NULL;

}


int tool_backend_bt_open(struct tool_backend *backend)
{
	struct tool_backend_bt *backend_bt = CONTAINER_OF(backend,
			struct tool_backend_bt, backend);
	struct tool_svc_prot_context *svc_ctx = &backend_bt->svc_ctx;
	int err;

	if (svc_ctx->sppble_stream) {
		err = stream_open(svc_ctx->sppble_stream, MODE_IN_OUT);
		if (err) {
			SYS_LOG_DBG("[%s] open stream failed", __func__);
			return err;
		} else {
			svc_ctx->sppble_stream_opened = 1;
		}
	}

	if( !backend_bt->dae_debug_ring_stream ){

		io_stream_t stream = dae_create_debug_stream_buf(&backend_bt->ringbuf);

		if(!stream){
			SYS_LOG_ERR("create debug stream failed\n");
			return -1;
		}

		stream_open(stream, MODE_IN_OUT);

		char * debug_buf = (char *)backend_bt->ringbuf->cpu_ptr;

		SYS_LOG_DBG("stream %p, debug_buf %p 0x%x\n", stream, debug_buf,backend_bt->ringbuf->cpu_ptr);

		backend_bt->dae_debug_buf =  debug_buf;
		backend_bt->dae_debug_ring_stream = stream;
	}

	return 0;
}

int tool_backend_bt_close(struct tool_backend *backend)
{
	struct tool_backend_bt *backend_bt = CONTAINER_OF(backend,
			struct tool_backend_bt, backend);
	struct tool_svc_prot_context *svc_ctx = &backend_bt->svc_ctx;
	int err;

	SYS_LOG_DBG("");
	if (svc_ctx->sppble_stream_opened) {
		err = stream_close(svc_ctx->sppble_stream);
		if (err) {
			ACT_LOG_ID_ERR(ALF_STR_ota_backend_bt_close__STREAM_CLOSE_FAILED, 0);
		} else {
			svc_ctx->sppble_stream_opened = 0;
		}

	}

	return 0;
}

void tool_backend_bt_exit(struct tool_backend *backend)
{
	struct tool_backend_bt *backend_bt = CONTAINER_OF(backend,
			struct tool_backend_bt, backend);
	struct tool_svc_prot_context *svc_ctx = &backend_bt->svc_ctx;



	if(backend_bt->dae_debug_ring_stream){
		acts_ringbuf_free(backend_bt->ringbuf);
		stream_close(backend_bt->dae_debug_ring_stream);
		stream_destroy(backend_bt->dae_debug_ring_stream);
		backend_bt->dae_debug_ring_stream = NULL;
		backend_bt->dae_debug_buf = NULL;
	}

	/* avoid connect again after exit */
	g_tool_backend_bt = NULL;

	if (svc_ctx->sppble_stream) {
		stream_destroy(svc_ctx->sppble_stream);
	}

	if (backend_bt->svc_ctx.send_buf)
		mem_free(backend_bt->svc_ctx.send_buf);

	mem_free(backend_bt);
}

static void sppble_connect_cb(int connected)
{
	struct tool_backend *backend;

	SYS_LOG_DBG("%d", connected);

	/* avoid connect again after exit */
	if (g_tool_backend_bt) {
		backend = &g_tool_backend_bt->backend;
		if (backend->cb) {
			ACT_LOG_ID_INF(ALF_STR_sppble_connect_cb__CALL_CB_08X, 1, backend->cb);
			backend->cb(backend, connected);
		}
	}
}


static struct tool_backend_api tool_backend_api_bt = {
	/* .init = tool_backend_bt_init, */
	.exit = tool_backend_bt_exit,
	.open = tool_backend_bt_open,
	.close = tool_backend_bt_close,
	.read = tool_backend_bt_read,
	.ioctl = tool_backend_bt_ioctl,
};

struct tool_backend *tool_backend_bt_init(tool_backend_notify_cb_t cb,
		struct dae_backend_bt_init_param *param)
{
	struct tool_backend_bt *backend_bt;
	struct tool_svc_prot_context *svc_ctx;
	struct sppble_stream_init_param init_param;


	backend_bt = mem_malloc(sizeof(struct tool_backend_bt));
	if (!backend_bt) {
		return NULL;
	}

	memset(backend_bt, 0x0, sizeof(struct tool_backend_bt));
	svc_ctx = &backend_bt->svc_ctx;

	init_param.spp_uuid = (u8_t *)param->spp_uuid;

	init_param.le_gatt_attr = param->le_gatt_attr;
	init_param.attr_size = 4;
	init_param.tx_attr = param->tx_attr;
	init_param.ccc_attr = param->ccc_attr;
	init_param.rx_attr = param->rx_attr;

	init_param.connect_cb = sppble_connect_cb;
	init_param.read_timeout = K_FOREVER;
	init_param.write_timeout = K_FOREVER;

	/* Just call stream_create once, for register spp/ble service
	 * not need call stream_destroy
	 */
	svc_ctx->sppble_stream = stream_create(TYPE_SPPBLE_STREAM, &init_param);
	if (!svc_ctx->sppble_stream) {
		SYS_LOG_ERR("create sppble_stream err\n");
	}

	svc_ctx->send_buf = mem_malloc(DAE_SVC_SEND_BUFFER_SIZE);
	svc_ctx->send_buf_size = DAE_SVC_SEND_BUFFER_SIZE;
	svc_ctx->dae_unit_size = DAE_UNIT_SIZE;
	svc_ctx->state = PROT_STATE_IDLE;

	g_tool_backend_bt = backend_bt;

	tool_backend_init(&backend_bt->backend, DAE_BACKEND_TYPE_MALLEUS,
			&tool_backend_api_bt, cb);

	return &backend_bt->backend;
}



