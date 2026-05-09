/*
 * Copyright (c) 2022, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <sys_manager.h>
#include <media_player.h>
#include <app_switch.h>
#include <app_manager.h>
#include <volume_manager.h>
#include <bt_manager.h>
#include "zero_stream.h"
#include <dsp_hal.h>
#include "app_message.h"
#ifdef CONFIG_DVFS
#include <dvfs.h>
#endif
#include <shell/shell.h>
#include "tool_app_inner.h"

#define ACT_LOG_MODEL_ID ALF_MODEL_TOOL_ASQT

#define ASQT_TEST

#ifdef ASQT_TEST
#undef SYS_LOG_LEVEL
#define SYS_LOG_LEVEL SYS_LOG_LEVEL_DEBUG
#undef ACT_LOG_ID_DBG
#define ACT_LOG_ID_DBG ACT_LOG_ID_INF
#endif

#define ASQT_PCM_DATA_EXCHANGE
#define ASQT_PARAM_UPDATE

#if (0 == CONFIG_DSP_HFP_VERSION)
#define ASQT_DSP_RESET
#endif

#define ASQT_LAZY_DELAY 1000
#define ASQT_WORK_DELAY 200
#define ASQT_BUSY_DELAY 1

extern void btcall_set_upload_stream_outer(io_stream_t s);
extern void btcall_set_codec_id(u8_t id);
extern void btcall_set_simulation(int active);
extern int hal_aout_set_pa_db(int pa_db_value);
extern unsigned int dsp_session_buf_length(struct dsp_session_buf *buf);
extern int dsp_session_buf_read(struct dsp_session_buf *buf, void *data,
				unsigned int size);

extern void bt_eg_stream_pool_lock(void);
extern void bt_eg_stream_pool_unlock(void);
extern io_stream_t bt_eg_get_stream(int type);
extern bool bt_eg_stream_is_enable(int type);
extern int bt_eg_get_tws_rev_ready(void);

extern int tts_stop(void);
extern void tts_play_disable(void);
extern void tts_play_enable(void);

#if (1 == CONFIG_DSP_HFP_VERSION)
#define ASQT_EFFECT_PBUF_SIZE (0x300)
#else
#define ASQT_EFFECT_PBUF_SIZE (81 * sizeof(int))
#endif

#define ASQT_DUMP_BUF_SIZE	(1024)
#define ASQT_DSPBUF_SIZE ASQT_DUMP_BUF_SIZE
#if (1 == CONFIG_DSP_HFP_VERSION)
#define ASQT_MAX_DUMP       (7)
#else
#define ASQT_MAX_DUMP		(6)
#endif
#define ASQT_STUB_BUF_SIZE	ROUND_UP(STUB_COMMAND_HEAD_SIZE + 1 + (512 + 1) * ASQT_MAX_DUMP, 2)
#define ASQT_BACKSTORE_BUF_SIZE	(ASQT_STUB_BUF_SIZE + ASQT_DUMP_BUF_SIZE * ASQT_MAX_DUMP)

#define CAPTURE_START_INDEX (2)

static const uint8_t asqt_tag_table[ASQT_MAX_DUMP] = {
	DATA_TAG_DECODE_OUTPUT,
	DATA_TAG_PLC_DATA,
	DATA_TAG_REF_DATA,
	DATA_TAG_MIC1_DATA,
	DATA_TAG_AEC1_DATA,
	DATA_TAG_FFVP_DATA,
#if (1 == CONFIG_DSP_HFP_VERSION)
	DATA_TAG_DRC_DATA,
#endif
};

struct ASQT_data {
	uint8_t has_effect_set:1;
	uint8_t in_simulation:1;

	uint8_t in_btcall:1;
	uint8_t last_in_btcall:1;

	uint8_t run_status:1;
	uint8_t last_run_status:1;

	uint8_t upload_status:1;
	uint8_t last_upload_status:1;

	uint8_t btcall_continue:1;

	uint8_t reset_dsp_flag;
	uint8_t codec_id;

	/* asqt para */
	void *hfp_para;

	/* asqt dump tag select */
	asqt_ST_ModuleSel modesel;
	struct dsp_session_buf *dump_bufs[ARRAY_SIZE(asqt_tag_table)];

	/* backstore memory for dump_bufs */
	char *dump_backstore;
	char *dump_backstore1;
	char *dump_backstore2;
	/* stub rw buffer */
	char *stub_buf;

	/* for simulation */
	io_stream_t zero_stream;
};

struct ASQT_data *asqt_data = NULL;
#ifdef ASQT_PCM_DATA_EXCHANGE
static int asqt_prepare_data_upload(struct ASQT_data *data);
static void asqt_unprepare_data_upload(struct ASQT_data *data);
#endif
static int asqt_prepare_simulation(struct ASQT_data *data);
static int asqt_unprepare_simulation(struct ASQT_data *data);

static void asqt_start_btcall(void)
{
	void *fg_app;
	struct app_msg msg = { 0 };

	app_switch(APP_ID_BTCALL, APP_SWITCH_FORCE);
	//app_switch_lock(1);

	// Wait until btcall app is started.
	while (1) {
		fg_app = app_manager_get_current_app();
		if (NULL != fg_app) {
			if (0 == strcmp(APP_ID_BTCALL, fg_app)) {
				break;
			}
		}
	}

	msg.type = MSG_BT_MEDIA_REQUEST;
	msg.cmd = MEDIA_REQUEST_START;
	msg.reserve = false;
	msg.callback = NULL;
	msg.ptr = (void *)NULL;

	send_async_msg(APP_ID_BTCALL, &msg);
}

#ifdef ASQT_DSP_RESET
static void stub_asqt_media_callback(struct app_msg *msg_ptr, int result,
				     void *ptr)
{
	if (asqt_data != NULL) {
		asqt_data->reset_dsp_flag--;
	}
	ACT_LOG_ID_INF(ALF_STR_stub_asqt_media_callback__DSP_RESET_DONE, 0);
}

static void stub_asqt_media_request(uint32_t is_avdtp_data,
				    uint32_t media_request, void *callback)
{
	void *fg_app;
	struct app_msg msg = { 0 };

	fg_app = app_manager_get_current_app();

	if (fg_app) {

		ACT_LOG_ID_DBG(ALF_STR_stub_asqt_media_request__D_DN, 2,
			       is_avdtp_data, media_request);

		msg.type = MSG_BT_MEDIA_REQUEST;
		msg.cmd = media_request;
		msg.reserve = is_avdtp_data;
		msg.callback = stub_asqt_media_callback;
		msg.ptr = callback;

		send_async_msg(fg_app, &msg);
	} else {
		SYS_LOG_WRN("discard msg: %d %d\n", is_avdtp_data,
			    media_request);
	}
}
#endif

#ifdef ASQT_PARAM_UPDATE
static int asqt_config_effect_mem(void *effect_mem)
{
	media_player_t *player = media_player_get_current_dumpable_player();
	if (!player) {
		ACT_LOG_ID_ERR
		    (ALF_STR_asqt_config_effect_mem__FAIL_TO_GET_MEDIA_DU, 0);
		return -EFAULT;
	}

	ACT_LOG_ID_DBG(ALF_STR_asqt_config_effect_mem__SET_EFFECT_ADDR__08X, 1,
		       effect_mem);
	media_player_set_effect_addr(player, effect_mem);
	return 0;
}
#endif

#if 0
#include <libbt_engine/bt_eg_config.h>
#else
typedef struct {
	uint16 pkt_status;
	uint16 seq_no;
	uint16 frame_len;
	uint16 padding_len;
} sco_dsp_pkt_t;
#endif

#ifdef ASQT_PCM_DATA_EXCHANGE
static int asqt_check_data(uint8_t type, uint8_t * data, uint16_t len)
{
	if (type == MSBC_TYPE) {
		if ((data[0] == 0 && data[1] == 0 && data[2] == 0xAD
		     && data[3] == 0x00)) {
		} else {
			ACT_LOG_ID_WRN
			    (ALF_STR__asqt_check_data__DATA_FORMAT_IS_WRONG, 0);
			return 0;
		}
		if (len == 60) {
		} else {
			ACT_LOG_ID_WRN(ALF_STR__asqt_check_data__DATA_LEN_ERROR,
				       0);
			return 0;
		}
	} else if (type == CVSD_TYPE) {
		if ((data[0] == 0 && data[1] == 0)) {
		} else {
			ACT_LOG_ID_WRN
			    (ALF_STR__asqt_check_data__DATA_FORMAT_IS_WRONG, 0);
			return 0;
		}
		if (len == 62) {
		} else {
			ACT_LOG_ID_WRN(ALF_STR__asqt_check_data__DATA_LEN_ERROR,
				       0);
			return 0;
		}
	} else {
		return 0;
	}

	return 1;

}

static int asqt_write_simulation_data(io_stream_t bt_stream, uint8_t * data,
				      uint16_t len)
{
	static u32_t seq_num = 0;
	sco_dsp_pkt_t sco_pkt;
	uint16 write_len;
	uint8 *buff;
	int ret;

	sco_pkt.pkt_status = 0;
	sco_pkt.frame_len = len;
	sco_pkt.seq_no = seq_num++;
	sco_pkt.padding_len = (4 - sco_pkt.frame_len % 4) % 4;

	write_len = sizeof(sco_pkt) + sco_pkt.frame_len + sco_pkt.padding_len;

	buff = app_mem_malloc(write_len);
	if (NULL == buff) {
		ACT_LOG_ID_WRN
		    (ALF_STR__asqt_write_simulation_data__MALLOC_FAILS, 0);
		return 0;
	}
	memcpy(buff, (void *)&sco_pkt, sizeof(sco_pkt));
	memcpy(buff + sizeof(sco_pkt), (void *)data, sco_pkt.frame_len);
	memset(buff + sizeof(sco_pkt) + sco_pkt.frame_len, 0,
	       sco_pkt.padding_len);
	ret = stream_write(bt_stream, buff, write_len);

	app_mem_free(buff);
	return ret;
}
#endif

static struct ASQT_data *asqt_data_alloc(void)
{
	struct ASQT_data *data = app_mem_malloc(sizeof(*data));
	if (!data)
		return NULL;

	memset(data, 0, sizeof(*data));

	data->stub_buf = global_mem_get_cache_pool(ASQT_STUB_BUFFER, 0);
	if (NULL == data->stub_buf) {
		app_mem_free(data);
		return NULL;
	}
	//Warning: try 6 data temporarily
	data->dump_backstore =
	    (char *)app_mem_malloc(ASQT_DSPBUF_SIZE * ASQT_MAX_DUMP);
	if (NULL == data->dump_backstore) {
		app_mem_free(data);
		ACT_LOG_ID_ERR(ALF_STR__asqt_data_alloc__BACK_STORE_MALLOC_FA,
			       0);
		return NULL;
	}

	data->hfp_para = app_mem_malloc(ASQT_EFFECT_PBUF_SIZE);

	if (NULL == data->hfp_para) {
		app_mem_free(data->dump_backstore);
		app_mem_free(data);
		ACT_LOG_ID_ERR(ALF_STR__asqt_data_alloc__ASQT_PARA_MALLOC_FAI,
			       0);
		return NULL;
	}

	return data;
}

static void asqt_data_free(struct ASQT_data *data)
{
	if (NULL == data) {
		return;
	}

	if (NULL != data->hfp_para) {
		app_mem_free(data->hfp_para);
		data->hfp_para = NULL;
	}

	if (NULL != data->dump_backstore) {
		app_mem_free(data->dump_backstore);
		data->dump_backstore = NULL;
	}

	data->stub_buf = NULL;
	app_mem_free(data);
}

static int asqt_stub_read_data(int opcode, void *buf, unsigned int size)
{
	int ret = 0;

	ACT_LOG_ID_DBG(ALF_STR__asqt_stub_read_data__OPCODE0XX, 1, opcode);
	ret = stub_get_data(tool_stub_dev_get(), opcode, buf, size);
	if (ret) {
		ACT_LOG_ID_WRN(ALF_STR__asqt_stub_read_data__FAILED, 0);
	}

	return ret;
}

static int asqt_stub_write_data(int opcode, void *buf, unsigned int size)
{
	int ret = 0;
	int err_cnt = 0;

 retry:
	ACT_LOG_ID_DBG(ALF_STR__asqt_stub_write_data__OPCODE0XX, 1, opcode);
	ret = stub_set_data(tool_stub_dev_get(), opcode, buf, size);
	if (ret) {
		ACT_LOG_ID_WRN(ALF_STR__asqt_stub_write_data__FAILED_COUNTD, 1,
			       err_cnt);
		if (++err_cnt < 10)
			goto retry;
	}

	return ret;
}

static int asqt_stub_upload_case_info(struct ASQT_data *data)
{
	asqt_interface_config_t *p_config_info =
	    (asqt_interface_config_t *) (data->stub_buf +
					 STUB_COMMAND_HEAD_SIZE);
	const char *fw_version = "283F102";

	ACT_LOG_ID_DBG(ALF_STR__asqt_stub_upload_case_info__CODEC_TYPE__D, 1,
		       data->codec_id);

	memset(p_config_info, 0, sizeof(asqt_interface_config_t));
	strncpy((char *)p_config_info->fw_version, fw_version,
		sizeof(p_config_info->fw_version));
	p_config_info->eq_point_nums = 20;
	p_config_info->eq_version = 0;
	p_config_info->sample_rate = (data->codec_id == CVSD_TYPE) ? 0 : 1;

	asqt_stub_write_data(STUB_CMD_ASQT_WRITE_CONFIG_INFO, data->stub_buf,
			     sizeof(asqt_interface_config_t));
	return 0;
}

static int asqt_stub_get_status(void)
{
	int32_t status = -1;
	asqt_stub_read_data(STUB_CMD_ASQT_READ_PC_TOOL_STATUS, &status, 4);
	return status;
}

#ifdef ASQT_PARAM_UPDATE
static int asqt_stub_get_dsp_param_status(void)
{
	int32_t status = -1;
	asqt_stub_read_data(STUB_CMD_ASQT_GET_PC_DSP_PARAM_STATUS, &status, 4);
	return status;
}

static int asqt_stub_dsp_param_deal(struct ASQT_data *data)
{
	int ret;

	ACT_LOG_ID_DBG(ALF_STR__asqt_stub_dsp_param_deal__ENTER, 0);

#ifdef ASQT_DSP_RESET
	int32_t flag = 0;
	asqt_stub_read_data(STUB_CMD_ASQT_GET_DSP_RESET_FLAG, &flag, 4);
	if (flag) {
		ACT_LOG_ID_DBG(ALF_STR__asqt_stub_dsp_param_deal__RESET_DSP_D,
			       1, flag);
		data->reset_dsp_flag = 2; //stop and start
		data->btcall_continue = 1;
		asqt_data->last_upload_status = 0;
#ifdef ASQT_PCM_DATA_EXCHANGE
		asqt_unprepare_data_upload(data);
		asqt_stub_write_data(STUB_CMD_ASQT_UPLOAD_DATA_OVER, NULL, 0);
#endif
		stub_asqt_media_request(false, MEDIA_REQUEST_STOP, NULL);
		stub_asqt_media_request(false, MEDIA_REQUEST_START, NULL);
		return 0;
	}
#endif

	ret =
	    asqt_stub_read_data(STUB_CMD_ASQT_GET_DSP_PARAM, data->hfp_para,
				ASQT_EFFECT_PBUF_SIZE);
	if (0 == ret) {
		media_player_t *player;
		player = media_player_get_current_dumpable_player();
		if (!player) {
			ACT_LOG_ID_ERR(
				ALF_STR__asqt_stub_dsp_param_deal__NO_PALYER,
				0);
			return -EFAULT;
		}

		ACT_LOG_ID_DBG(
			ALF_STR__asqt_stub_dsp_param_deal__TO_UPDATE_EFFECT_PAR,
			0);
		media_player_set_effect_param_update(player, NULL, 0);
	}

	return ret;
}
#endif

#ifdef ASQT_PARAM_UPDATE
static int asqt_stub_get_case_param_status(void)
{
	int32_t status = -1;
	asqt_stub_read_data(STUB_CMD_ASQT_GET_PC_CASE_PARAM_STATUS, &status, 4);
	return status;
}

static void asqt_update_control_praram(asqt_stControlParam * cp)
{
	ain_gain_t gain;

#if (1 == CONFIG_DSP_HFP_VERSION)
	gain.inputsrc_gain = cp->mic0_a_gain;
	gain.adc_gain = cp->mic0_d_gain;
	audio_system_volume_update_voice_table((u8_t *) cp->vol_table,
					       cp->volume_levels);
	if (cp->pa_sel == 2) {	//right
		audio_system_volume_update_voice_dec(0,
						     (u8_t) cp->pa_dec_right);
	} else if (cp->pa_sel == 1) {	//left
		audio_system_volume_update_voice_dec((u8_t) cp->pa_dec_left, 0);
	} else {
		audio_system_volume_update_voice_dec((u8_t) cp->pa_dec_left,
						     (u8_t) cp->pa_dec_right);
	}
	system_media_player_set_volume(AUDIO_STREAM_VOICE, cp->speaker_vol);
	SYS_LOG_INF("vol:%d, pa_sel:%d, levels:%d", cp->speaker_vol, cp->pa_sel, cp->volume_levels);
#else
	gain.inputsrc_gain = cp->sAnalogGain;
	gain.adc_gain = cp->sDigitalGain;
	hal_aout_set_pa_db(cp->sMaxVolume);
	SYS_LOG_INF("pa_db:%d", cp->sMaxVolume);
#endif
	SYS_LOG_INF("gain inputsrc:%d adc:%d", gain.inputsrc_gain,
		    gain.adc_gain);
	audio_system_set_microphone_gian(AUDIO_STREAM_VOICE, &gain);
}

static asqt_stControlParam case_param;
static int asqt_stub_case_param_deal(struct ASQT_data *data)
{
	media_player_t *player;
	int ret = 0;

	ACT_LOG_ID_DBG(ALF_STR__asqt_stub_case_param_deal__ENTER, 0);
	player = media_player_get_current_dumpable_player();
	if (!player) {
		ACT_LOG_ID_ERR(ALF_STR__asqt_stub_case_param_deal__NO_PLAYER,
			       0);
		return -EFAULT;
	}

	ret =
	    asqt_stub_read_data(STUB_CMD_ASQT_GET_CASE_PARAM, &case_param,
				sizeof(case_param));
	if (!ret) {
		asqt_update_control_praram(&case_param);
	}

	return ret;
}

static int asqt_update_params(struct ASQT_data *data)
{
	int ret = 0;

	if (asqt_stub_get_case_param_status() == 1) {
		asqt_stub_case_param_deal(data);
		ret |= 1;
	}

	if (asqt_stub_get_dsp_param_status() == 1) {
		asqt_stub_dsp_param_deal(data);
		ret |= 2;
	}

	return ret;
}
#endif

#ifdef ASQT_PCM_DATA_EXCHANGE
static int asqt_get_modsel(struct ASQT_data *data, asqt_ST_ModuleSel * modsel)
{
	return asqt_stub_read_data(STUB_CMD_ASQT_GET_MODESEL, modsel,
				   sizeof(*modsel));
}

static int asqt_prepare_data_upload(struct ASQT_data *data)
{
	char *dumpbuf = data->dump_backstore;
	int num_tags = 0;

	media_player_t *player = media_player_get_current_dumpable_player();
	if (!player) {
		ACT_LOG_ID_ERR(ALF_STR__asqt_prepare_data_upload__NO_PLAYER, 0);
		return -EFAULT;
	}

	if (asqt_get_modsel(data, &data->modesel)) {
		ACT_LOG_ID_ERR
		    (ALF_STR__asqt_prepare_data_upload__GET_MODSEL_FAILED, 0);
		return -EIO;
	}
#if 0
	ACT_LOG_ID_DBG(ALF_STR__asqt_prepare_data_upload__FORCELY_SELECT_DECOD,
		       0);
	data->modesel.bSelArray[0] = 1;
#endif

	for (int i = 0; i < ARRAY_SIZE(asqt_tag_table); i++) {
		if (!data->modesel.bSelArray[i]) {
			ACT_LOG_ID_DBG
			    (ALF_STR__asqt_prepare_data_upload__POINT_D_IS_NOT_SELEC,
			     1, i);
			continue;
		} else {
			ACT_LOG_ID_DBG
			    (ALF_STR__asqt_prepare_data_upload__POINT_D_IS_SELECTED,
			     1, i);
		}

		if (num_tags++ >= ASQT_MAX_DUMP) {
			ACT_LOG_ID_WRN
			    (ALF_STR__asqt_prepare_data_upload__EXCEED_MAX_D_TAGS,
			     1, ASQT_MAX_DUMP);
			break;
		}

		/* update to data tag */
		data->dump_bufs[i] =
		    (struct dsp_session_buf *)media_player_dump_data(player,
								     asqt_tag_table
								     [i], true,
								     dumpbuf,
								     ASQT_DUMP_BUF_SIZE);
		SYS_LOG_INF("dump for idx=%d, tag=%u, buf=%p", i,
			    asqt_tag_table[i], data->dump_bufs[i]);
		if (!data->dump_bufs[i]) {
			ACT_LOG_ID_WRN
			    (ALF_STR__asqt_prepare_data_upload__NO_DUMP_DATA_AT_POIN,
			     1, i);
			ACT_LOG_ID_ERR(
				ALF_STR__asqt_prepare_data_upload__FAILED, 0);
			asqt_unprepare_data_upload(data);
			return -ENOMEM;
		}

		dumpbuf += ASQT_DUMP_BUF_SIZE;
	}

	return 0;
}

static void asqt_unprepare_data_upload(struct ASQT_data *data)
{
	for (int i = 0; i < ARRAY_SIZE(data->dump_bufs); i++) {
		if (data->dump_bufs[i]) {
			SYS_LOG_DBG("stop idx=%d, tag=%u, buf=%p", i,
				    asqt_tag_table[i], data->dump_bufs[i]);
			media_player_dump_data(NULL, asqt_tag_table[i], false,
					       NULL, 0);
			data->dump_bufs[i] = NULL;
		}
	}
}

/* ASQT upload format*/
/* ------------------------------------------------------------------------------
 * | 1 bytes  | 1 bytes |  size   | 1 bytes |  size   | ... | 1 bytes |  size   |
 * ------------------------------------------------------------------------------
 * | num_tags |  tag_0  | data_0  |  tag_1  | data_1  | ... |  tag_n  | data_n  |
 * ------------------------------------------------------------------------------
 * data size is computed by formula:
 * 		size = (payload - 1 / num_tags) - 1
 * in which,
 * 		payload is the total size of the upload package.
 */
static int asqt_upload_data_range(struct ASQT_data *data, int start, int end,
				  int data_size)
{
	uint8_t *data_head = data->stub_buf + STUB_COMMAND_HEAD_SIZE;
	uint8_t *data_buff = data_head;
	uint8_t num_tags = 0, i;
	int len;

	for (i = start; i < end; i++) {
		if (NULL == data->dump_bufs[i]) {
			//ACT_LOG_ID_DBG(ALF_STR__asqt_upload_data_range__NO_DUMP_BUFFER_INDEX, 1, i);
			continue;
		}
		if (dsp_session_buf_length(data->dump_bufs[i]) < data_size) {
			//ACT_LOG_ID_DBG(ALF_STR__asqt_upload_data_range__DATA_NOT_ENOUGH_INDE, 1, i);
			return 0;
		}

		num_tags++;
	}

	if (num_tags == 0) {
		//ACT_LOG_ID_DBG(ALF_STR__asqt_upload_data_range__NO_POINT_TO_UPLOAD, 0);
		return 0;
	}

	/* fill number of tags */
	*data_buff++ = num_tags;

	for (i = start; i < end; i++) {
		if (!data->dump_bufs[i])
			continue;

		/* fill tag */
		*data_buff++ = i;
		/* fill data */
		len =
		    dsp_session_buf_read(data->dump_bufs[i], data_buff,
					 data_size);
		//ACT_LOG_ID_DBG(ALF_STR__asqt_upload_data_range__DSP_DUMP_DATA_INDEXD, 2, i, len);
		data_buff += data_size;
	}

	return asqt_stub_write_data(STUB_CMD_ASQT_UPLOAD_DATA_NEW,
				    data->stub_buf,
				    (unsigned int)(data_buff - data_head));
}

/* cvsd: 120 bytes per decoding output frame;
	*  msbc: 240 bytes per decoding output frame.
*/
#define DATA_UNIT1 (120*2)
#define DATA_UNIT2 (256)

static int asqt_upload_data(struct ASQT_data *data)
{
	int ret = 0;
	int len1 = DATA_UNIT1;
	int len2 = DATA_UNIT2;

	if (data->codec_id == MSBC_TYPE) {
		len1 *= 2;
		len2 *= 2;
	}

	ret = asqt_upload_data_range(data, 0, 1, len1);
	ret = asqt_upload_data_range(data, 1, 2, len2);
	ret = asqt_upload_data_range(data, 2, 3, len2);
	ret = asqt_upload_data_range(data, 3, 4, len2);
	ret = asqt_upload_data_range(data, 4, 5, len2);
	ret = asqt_upload_data_range(data, 5, 6, len1);
	ret = asqt_upload_data_range(data, 6, 7, len2);

	return ret;
}
#endif

static int asqt_get_simulation_mode(struct ASQT_data *data)
{
	int ret = 0;
	int mode;
	uint8_t analysis_mode = 1;

	mode = 1;
	ret =
	    asqt_stub_read_data(STUB_CMD_ASQT_GET_ANALYSIS_MODE, &analysis_mode,
				1);
	if (0 == ret) {
		ACT_LOG_ID_DBG
		    (ALF_STR__asqt_get_simulation_mode__SELECT_ANALYSIS_MODE, 1,
		     analysis_mode);
		mode = !analysis_mode;
	} else {
		ACT_LOG_ID_ERR
		    (ALF_STR__asqt_get_simulation_mode__FAIL_TO_GET_ANALYSIS,
		     0);
	}

	return mode;

}

static int asqt_prepare_simulation(struct ASQT_data *data)
{
	uint8_t hfp_freq = 0;
	int ret = 0;

	ret =
	    asqt_stub_read_data(STUB_CMD_ASQT_GET_HFP_FREQ, &hfp_freq,
				sizeof(hfp_freq));
	if (ret) {
		ACT_LOG_ID_ERR
		    (ALF_STR__asqt_prepare_simulation__FAIL_TO_GET_HFP_FREQ, 0);
		goto err_out;
	}
	ACT_LOG_ID_DBG(ALF_STR__asqt_prepare_simulation__GOT_HFP_FREQ__D, 1,
		       hfp_freq);
	data->codec_id = (hfp_freq == 0) ? CVSD_TYPE : MSBC_TYPE;
	asqt_stub_upload_case_info(data);
	btcall_set_codec_id(data->codec_id);

	ACT_LOG_ID_DBG(ALF_STR__asqt_prepare_simulation__TO_CREATE_ZERO_STREA,
		       0);
	data->zero_stream = zero_stream_create();
	if (!data->zero_stream) {
		ACT_LOG_ID_ERR
		    (ALF_STR__asqt_prepare_simulation__CAN_NOT_CREATE_ZERO_, 0);
		ret = -ENOMEM;
		goto err_out;
	}

	if (stream_open(data->zero_stream, MODE_OUT)) {
		stream_destroy(data->zero_stream);
		data->zero_stream = NULL;
		ACT_LOG_ID_ERR
		    (ALF_STR__asqt_prepare_simulation__CAN_NOT_OPEN_ZERO_ST, 0);
		ret = -EIO;
		goto err_out;
	}

	btcall_set_simulation(1);
	btcall_set_upload_stream_outer(data->zero_stream);
	asqt_start_btcall();
	//wait btcall to start.
	os_sleep(200);

	return 0;
 err_out:
	data->in_simulation = 0;
	return ret;
}

static int asqt_unprepare_simulation(struct ASQT_data *data)
{
	ACT_LOG_ID_DBG(ALF_STR__asqt_unprepare_simulation__ENTER, 0);

	ACT_LOG_ID_DBG(ALF_STR__asqt_unprepare_simulation__SWITCH_APP, 0);
	// app_switch_unlock(1);
	app_switch(NULL, APP_SWITCH_LAST);

	btcall_set_upload_stream_outer(NULL);
	btcall_set_simulation(0);

	if (data->zero_stream) {
		stream_close(data->zero_stream);
		stream_destroy(data->zero_stream);
		data->zero_stream = NULL;
	}

	return 0;
}

#ifdef ASQT_PCM_DATA_EXCHANGE
static int asqt_run_simulation(struct ASQT_data *data)
{
	uint16_t data_size;
	/* cvsd: 62 bytes per encoding frame; msbc: 60 bytes per encoding frame */
	int min_data_size;
	int data_space;
	io_stream_t bt_stream;
	int ret;

	bt_eg_stream_pool_lock();

	bt_stream = bt_eg_get_stream(STREAM_TYPE_SCO);

	if (NULL == bt_stream) {
		ACT_LOG_ID_WRN
		    (ALF_STR__asqt_run_simulation__CAN_NOT_GET_SCO_STRE, 0);
		goto out_unlock;
	}
	min_data_size = 68;	//CVSD: 60+8; mSBC: 58+8+2

	data_space = stream_get_space(bt_stream);
	if (data_space < min_data_size) {
		ACT_LOG_ID_DBG
		    (ALF_STR__asqt_run_simulation__NO_SPACE_IN_SCO_STRE, 0);
		goto out_unlock;
	}
	data_size = (data->codec_id == CVSD_TYPE) ? (62) : (60);

	SYS_LOG_DBG("To download phone, size=%d, space=%d, buf=%d.", data_size,
		    data_space, (int)ASQT_STUB_BUF_SIZE);
	ret =
	    asqt_stub_read_data(STUB_CMD_ASQT_DOWN_REMOTE_PHONE_DATA,
				data->stub_buf, data_size);
	if (ret != 0) {
		ACT_LOG_ID_INF
		    (ALF_STR__asqt_run_simulation__CAN_NOT_DO_STUB_READ, 1,
		     ret);
		goto out_unlock;
	}

	if (1 == asqt_check_data(data->codec_id, data->stub_buf, data_size)) {
		ret =
		    asqt_write_simulation_data(bt_stream, data->stub_buf + 2,
					       data_size - 2);
	}

 out_unlock:
	bt_eg_stream_pool_unlock();
	return 0;
}
#endif

static int asqt_btcall_is_on(void)
{
	void *fg_app;

	fg_app = app_manager_get_current_app();
	if (NULL != fg_app) {
		if (strcmp(APP_ID_BTCALL, fg_app)) {
			ACT_LOG_ID_DBG
			    (ALF_STR__btcall_is_ongoing__CURRENT_APP_IS_NOT_B,
			     0);
			return 0;
		}
	} else {
		ACT_LOG_ID_DBG(ALF_STR__btcall_is_ongoing__NO_CURRENT_APP, 0);
		return 0;
	}

	if (!media_player_get_current_dumpable_player()) {
		ACT_LOG_ID_DBG(ALF_STR__btcall_is_ongoing__NO_WORK_PLAYER, 0);
		return 0;
	}

	return 1;
}

static int asqt_init(void)
{
	ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__ENTER, 0);
#ifdef CONFIG_PLAYTTS
	tts_stop();
	tts_play_disable();
#endif

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
	soc_dvfs_set_level(SOC_DVFS_LEVEL_HIGH_PERFORMANCE, "tool");
#endif

	asqt_data = asqt_data_alloc();
	if (!asqt_data) {
		ACT_LOG_ID_ERR(ALF_STR_tool_asqt_loop___ASQT_DATA_ALLOC_FAI, 0);
		return -1;
	}
	//codec_id = bt_manager_sco_get_codecid();
	asqt_data->codec_id = MSBC_TYPE;

	return 0;

}

static void asqt_exit(void)
{

	if (NULL != asqt_data) {
#ifdef ASQT_PARAM_UPDATE
	/* cancel the effect, since memory will free */
	if (asqt_data->has_effect_set) {
		asqt_config_effect_mem(NULL);
	}
#endif

#ifdef ASQT_PCM_DATA_EXCHANGE
	asqt_unprepare_data_upload(asqt_data);
#endif

		asqt_data_free(asqt_data);
		asqt_data = NULL;
	}

#ifdef CONFIG_DVFS_DYNAMIC_LEVEL
	dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "tool");
#endif

	btcall_set_upload_stream_outer(NULL);
	btcall_set_simulation(0);

#ifdef CONFIG_PLAYTTS
	tts_play_enable();
#endif

	ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__EXIT, 0);
}

static void asqt_prepare_works(void)
{
	//btcall preparing work
	if (asqt_data->in_btcall != asqt_data->last_in_btcall) {
		if (asqt_data->in_btcall) {
			ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__ENTER_BTCALL, 0);
			asqt_data->in_simulation =
				asqt_get_simulation_mode(asqt_data);
			if (!asqt_data->in_simulation) {
				asqt_data->codec_id =
					(uint8_t)bt_manager_sco_get_codecid();
				SYS_LOG_DBG("Reset codec in btcall, codec=%d",
					    asqt_data->codec_id);
				ACT_LOG_ID_DBG(
					ALF_STR_tool_asqt_loop__UPLOAD_CASE_INFO_AGA,
					0);
				asqt_stub_upload_case_info(asqt_data);
			}
		} else {
			ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__EXIT_BTCALL, 0);
		}

		asqt_data->last_in_btcall = asqt_data->in_btcall;
	}

	// Simulation preparing work
	if (asqt_data->run_status != asqt_data->last_run_status) {
		ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__RUN_STATUS__D, 1,
			       asqt_data->run_status);
		asqt_data->in_simulation = asqt_get_simulation_mode(asqt_data);
		if (asqt_data->run_status) {
			if (asqt_data->in_simulation) {
				asqt_prepare_simulation(asqt_data);
			}
		} else {
			if (asqt_data->in_simulation) {
				asqt_unprepare_simulation(asqt_data);
			}
		}

		asqt_data->last_run_status = asqt_data->run_status;
	}

	//Upload preparing work
	if (asqt_data->upload_status != asqt_data->last_upload_status) {
		if (asqt_data->upload_status) {
			ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__UPLOAD_START, 0);
#ifdef ASQT_PCM_DATA_EXCHANGE
			asqt_prepare_data_upload(asqt_data);
#endif
#ifdef ASQT_PARAM_UPDATE
			asqt_config_effect_mem(asqt_data->hfp_para);
			asqt_data->has_effect_set = 1;
#endif
		} else {
			ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__UPLOAD_END, 0);
#ifdef ASQT_PCM_DATA_EXCHANGE
			asqt_unprepare_data_upload(asqt_data);
			asqt_stub_write_data(STUB_CMD_ASQT_UPLOAD_DATA_OVER,
					     NULL, 0);
#endif
		}

		asqt_data->last_upload_status = asqt_data->upload_status;
	}
}

void tool_asqt_loop(void)
{
	int status = sNotReady;

	if (asqt_init() != 0) {
		return;
	}

	ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__UPLOAD_CASE_INFO, 0);
	asqt_stub_upload_case_info(asqt_data);

	while (!tool_is_quitting()) {
		/* get tool status */
		status = asqt_stub_get_status();
		ACT_LOG_ID_INF(ALF_STR_tool_asqt_loop__PC_TOOL_STATUS__D, 1,
			       status);
		if (status < 0) {
			os_sleep(ASQT_LAZY_DELAY);
			continue;
		}

		switch (status) {
		case sUserStart:
			asqt_data->run_status = 1;
			break;
		case sUserStop:
		case sReady:
			asqt_data->run_status = 0;
			break;
		case sUserUpdate:
		default:
			break;
		}

#ifdef ASQT_DSP_RESET
		if (asqt_data->reset_dsp_flag > 0) {
			ACT_LOG_ID_DBG(ALF_STR_tool_asqt_loop__IN_DSP_RESETTING,
				       0);
			// Warning: Must wait enough time to get new btcall media player.
			os_sleep(ASQT_WORK_DELAY);
			continue;
		}
#endif

		/* get btcall status */
		asqt_data->in_btcall = asqt_btcall_is_on();

#ifdef ASQT_DSP_RESET
		// Do not quit btcall in resetting dsp.
		if (asqt_data->btcall_continue) {
			if (asqt_data->in_btcall) {
				asqt_data->btcall_continue = 0;
#ifdef ASQT_PARAM_UPDATE
				SYS_LOG_INF
				    ("Reload case param after reset btcall.");
				asqt_stub_case_param_deal(asqt_data);
#endif
			} else {
				ACT_LOG_ID_DBG
				    (ALF_STR_tool_asqt_loop__TO_WAIT_BTCALL_COMIN,
				     0);
				os_sleep(ASQT_WORK_DELAY);
				continue;
			}
		}
#endif

		//set upload status
		asqt_data->upload_status =
			(asqt_data->run_status && asqt_data->in_btcall);

		asqt_prepare_works();

		//Download, Upload, and tool setting update.
		if (asqt_data->upload_status) {
			//Need to feed and dumpout stream in time, so could not wait too long time.
#ifdef ASQT_PCM_DATA_EXCHANGE
			for (int i = 0; i < ASQT_WORK_DELAY/ASQT_BUSY_DELAY; i++) {
				if (asqt_data->in_simulation) {
					asqt_run_simulation(asqt_data);
				}
				asqt_upload_data(asqt_data);
				os_sleep(ASQT_BUSY_DELAY);
			}
#else
			os_sleep(ASQT_WORK_DELAY);
#endif
#ifdef ASQT_PARAM_UPDATE
			asqt_update_params(asqt_data);
#endif
		} else {
			SYS_LOG_INF("Not upload.");
			os_sleep(ASQT_LAZY_DELAY);
		}
	}

	asqt_exit();
}

static int shell_dump_hfp(int argc, char *argv[])
{
	SYS_LOG_INF("\n");
	if (NULL != asqt_data) {
		if (NULL != asqt_data->hfp_para) {
			print_buffer_lazy(asqt_data->hfp_para, ASQT_EFFECT_PBUF_SIZE);
		}
	}
	return 0;
}

static int shell_dump_case_param(int argc, char *argv[])
{
	SYS_LOG_INF("\n");
	if (NULL != asqt_data) {
		print_buffer_lazy(&case_param, sizeof(asqt_stControlParam));
	}
	return 0;
}

const struct shell_cmd asqt_commands[] = {
	{ "dumphfp", shell_dump_hfp, "dump hfp params" },
	{ "dumpcp", shell_dump_case_param, "dump case params" },
	{ NULL, NULL, NULL }
};

SHELL_REGISTER("asqt", asqt_commands);
