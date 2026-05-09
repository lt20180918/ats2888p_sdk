/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief record app main.
 */

#include "record.h"
#ifdef CONFIG_ESD_MANAGER
#include "esd_manager.h"
#endif
#ifdef CONFIG_PROPERTY
#include "property_manager.h"
#endif
#include <hotplug_manager.h>

//#define RECORD_BGM_RATIO	100
#define RECORD_PALY_NORMAL

#define WAV_HEADER_SIZE		(60)
#define WAV_FILE_SIZE_OFFSET	(4)
#define WAV_DATA_SIZE_OFFSET	(56)
#define WAV_SAMPLE_CNT_OFFSET	(48)

#define RECORD_BPINFO_LEN	(64)

const char RECORD_BPINFO_FILE[] = "_record.log";
const char COUNT_TAG[] = "file_count:";
const char COUNT_END_TAG[] = ",";

static struct record_app_t *p_record = NULL;
static u8_t record_init_state = RECFILE_STATUS_PLAYING;

static const u8_t wav_header[WAV_HEADER_SIZE] = {
    0x52, 0x49, 0x46, 0x46, 0x34, 0x00, 0x00, 0x00, 0x57, 0x41, 0x56, 0x45, 0x66, 0x6d, 0x74, 0x20,
    0x14, 0x00, 0x00, 0x00, 0x11, 0x00, 0x02, 0x00, 0x80, 0xbb, 0x00, 0x00, 0xc5, 0xc0, 0x00, 0x00,
    0x00, 0x01, 0x04, 0x00, 0x02, 0x00, 0xf9, 0x00, 0x66, 0x61, 0x63, 0x74, 0x04, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00, 0x00,
};

static const u8_t wav_header_mono[WAV_HEADER_SIZE] = {
    0x52, 0x49, 0x46, 0x46, 0x34, 0x00, 0x00, 0x00, 0x57, 0x41, 0x56, 0x45, 0x66, 0x6d, 0x74, 0x20,
    0x14, 0x00, 0x00, 0x00, 0x11, 0x00, 0x01, 0x00, 0x80, 0xbb, 0x00, 0x00, 0x62, 0x60, 0x00, 0x00,
    0x80, 0x00, 0x04, 0x00, 0x02, 0x00, 0xf9, 0x00, 0x66, 0x61, 0x63, 0x74, 0x04, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x64, 0x61, 0x74, 0x61, 0x00, 0x00, 0x00, 0x00,
};

void record_store_play_state(void)
{
	record_init_state = p_record->music_state;

#ifdef CONFIG_ESD_MANAGER
	u8_t playing = record_init_state;

	esd_manager_save_scene(TAG_PLAY_STATE, &playing, 1);
#endif
}

static int _record_get_prev_play_state(u8_t *init_play_state)
{
	int res = 0;
#ifdef CONFIG_ESD_MANAGER
	if (esd_manager_check_esd()) {
		SYS_LOG_INF("esd restart\n");
		esd_manager_restore_scene(TAG_PLAY_STATE, init_play_state, 1);

		if (*init_play_state == RECFILE_STATUS_PLAYING || *init_play_state == RECFILE_STATUS_STOP) {
			esd_manager_restore_scene(TAG_BP_INFO, (u8_t *)&p_record->recplayer_bp_info, sizeof(struct recplayer_bp_info_t));
			SYS_LOG_INF("file_path:%s\n", p_record->recplayer_bp_info.file_path);
		}
	} else
#endif
	{
		*init_play_state = record_init_state;
		SYS_LOG_INF("record_state = %d\n", *init_play_state);
		res = 1;
	}
	return res;
}

static int _record_get_latest_file(void)
{
	u32_t max_num = 0;
	if (max_file_num(p_record, &max_num))
		return -EINVAL;
	snprintf(p_record->recplayer_bp_info.file_path, sizeof(p_record->recplayer_bp_info.file_path), "%s/REC%05u%s", p_record->dir, max_num, RECORD_FILE_FORMAT);
	memset(&(p_record->recplayer_bp_info.bp_info), 0, sizeof(p_record->recplayer_bp_info.bp_info));

	return 0;
}

static void _record_restore_play_state(void)
{
	u8_t init_play_state = 0;

	if (_record_get_prev_play_state(&init_play_state))
		recplayer_bp_info_resume(p_record->dir, &p_record->recplayer_bp_info);

	p_record->is_init = 1;

	_record_get_latest_file();

	thread_timer_start(&p_record->monitor_timer, MONITOR_TIME_PERIOD, 0);
}

int check_file_dir_exists(const char *path)
{
	int res = 0;
	struct fs_dirent *entry = NULL;

	/* Verify fs_stat() */
	entry = app_mem_malloc(sizeof(struct fs_dirent));
	if (entry) {
		res = fs_stat(path, entry);
		if (res) {
			SYS_LOG_WRN("path %s not found (res=%d)\n", path, res);
			app_mem_free(entry);
			return -ENOENT;
		}
		app_mem_free(entry);
	} else {
		SYS_LOG_ERR("malloc faild\n");
		return -ENOENT;
	}
	return res;
}

/* FIXME: Should sync when encoder library's behaviour changed ? */
static int _record_repair_filhdr(u8_t format, io_stream_t fstream)
{
	u32_t data_size;
	u8_t *p_wav_header = NULL;
	int ret = 0;
	
	p_wav_header = app_mem_malloc(WAV_HEADER_SIZE);
	if (!p_wav_header) {
		SYS_LOG_ERR("malloc fail!\n");
		ret = -ENOMEM;
		goto err_exit;
	}

	switch (format) {
	case WAV_TYPE:
		break;
	case MP3_TYPE: /* MP2 actually, no header */
	case OPUS_TYPE:
	default:
		ret = -EINVAL;
		goto err_exit;
	}

	if (stream_seek(fstream, 0, SEEK_DIR_END)){
		ret = -EIO;
		goto err_exit;
	}

	data_size = stream_tell(fstream);
	if (data_size < WAV_HEADER_SIZE){
		ret = -EINVAL;
		goto err_exit;
	}

	/* lower byte first */
	data_size = sys_cpu_to_le32(data_size - WAV_HEADER_SIZE);

	/* override last 4 bytes of header */
	if (stream_seek(fstream, 0, SEEK_DIR_BEG)){
		ret = -EIO;
		goto err_exit;
	}

	if (RECORD_CHANNEL == 1) {
		memcpy(p_wav_header, wav_header_mono, WAV_HEADER_SIZE);
	}else{
		memcpy(p_wav_header, wav_header, WAV_HEADER_SIZE);
	}

	memcpy(&p_wav_header[WAV_DATA_SIZE_OFFSET], &data_size, 4);
	data_size = data_size + WAV_HEADER_SIZE - 8;
	memcpy(&p_wav_header[WAV_FILE_SIZE_OFFSET], &data_size, 4);
	data_size = data_size / (128 * RECORD_CHANNEL) * 249;
	memcpy(&p_wav_header[WAV_SAMPLE_CNT_OFFSET], &data_size, 4);

	stream_write(fstream, (void *)p_wav_header, WAV_HEADER_SIZE);

	app_mem_free(p_wav_header);
	return ret;
err_exit:
	SYS_LOG_ERR("ret:%d", ret);
	app_mem_free(p_wav_header);
	return ret;
}

static void _record_repair_file(struct record_app_t *record)
{
	char *file_path = NULL;
	io_stream_t stream_wav;
	int res = 0;

#ifdef CONFIG_PROPERTY
	property_get("RECORDER_BP_INFO", (char *)&record->recplayer_bp_info, sizeof(record->recplayer_bp_info));
#endif
	snprintf(record->recplayer_bp_info.file_path, sizeof(record->recplayer_bp_info.file_path), "%s/REC%05u%s", record->dir, record->file_count, RECORD_FILE_FORMAT);
	
	file_path = strstr(record->recplayer_bp_info.file_path, RECORD_FILE_FORMAT);
	if (!file_path)
		return;
	if (check_file_dir_exists(record->recplayer_bp_info.file_path)) {
		SYS_LOG_WRN("file:%s not exist\n", record->recplayer_bp_info.file_path);
		return;
	}
	SYS_LOG_INF("path:%s\n", record->recplayer_bp_info.file_path);
	stream_wav = file_stream_create((void *)record->recplayer_bp_info.file_path);
	if (stream_wav) {
		res = stream_open(stream_wav, MODE_OUT);
		if (res) {
			SYS_LOG_ERR("stream open failed %d\n", res);
			stream_destroy(stream_wav);
			stream_wav = NULL;
			return;
		}
	} else {
		SYS_LOG_ERR("create fail\n");
		return;
	}
	_record_repair_filhdr(RECORD_MEDIA_FORMAT, stream_wav);

	stream_close(stream_wav);
	stream_destroy(stream_wav);
}

static void _record_get_file_count(struct record_app_t *record)
{
	char file_name[sizeof(RECORD_BPINFO_FILE) + strlen(record->dir) + 1];
	char *bp_info_buffer = NULL;
	io_stream_t getbp_stream = NULL;
	char *tmp;
	char *tmp_end;
	int ret = 0;

	memset(file_name, 0, sizeof(file_name));
	snprintf(file_name, sizeof(file_name), "%s/%s", record->dir, RECORD_BPINFO_FILE);
	/* check the wav_path record file exists  */
	if (check_file_dir_exists(file_name)) {
		SYS_LOG_INF("%s not exist\n", file_name);
		record->file_count = 0;
		record->file_num = 0;
		return;
	}

	bp_info_buffer = app_mem_malloc(RECORD_BPINFO_LEN);
	if (!bp_info_buffer) {
		SYS_LOG_ERR("malloc failed\n");
		return;
	}
	SYS_LOG_DBG("file name:%s\n", file_name);
	getbp_stream = file_stream_create((void *)file_name);
	if (getbp_stream) {
		ret = stream_open(getbp_stream, MODE_IN);
		if (ret) {
			SYS_LOG_ERR("stream open failed %d\n", ret);
			stream_destroy(getbp_stream);
			getbp_stream = NULL;
			goto exit;
		}
	} else {
		SYS_LOG_ERR("stream create failed !!\n");
		goto exit;
	}
	stream_read(getbp_stream, bp_info_buffer, RECORD_BPINFO_LEN);
	SYS_LOG_DBG("bp_buffer :%s\n", bp_info_buffer);
	if (strlen(bp_info_buffer) > 0) {
		tmp = strstr(bp_info_buffer, COUNT_TAG);
		if (!tmp) {
			SYS_LOG_WRN("count null\n");
			goto exit;
		}
		tmp += strlen(COUNT_TAG);
		tmp_end = strstr(tmp, COUNT_END_TAG);
		if (!tmp_end) {
			SYS_LOG_WRN("count not end flag\n");
			goto exit;
		}
		tmp_end[0] = 0;
		record->file_count = atoi(tmp);
		record->file_num = record->file_count;
		if (record->file_count > MAX_RECORD_FILES)
			SYS_LOG_WRN("count invalid : %d\n", record->file_count);
	} else {
		SYS_LOG_WRN("file: %s is null\n", RECORD_BPINFO_FILE);
		goto exit;
	}
	stream_close(getbp_stream);
	stream_destroy(getbp_stream);
	getbp_stream = NULL;

	app_mem_free(bp_info_buffer);
	bp_info_buffer = NULL;
	SYS_LOG_INF("file_num:%d", record->file_num);
	return;
exit:
	if (getbp_stream) {
		stream_close(getbp_stream);
		stream_destroy(getbp_stream);
		getbp_stream = NULL;
	}
	if (bp_info_buffer) {
		app_mem_free(bp_info_buffer);
		bp_info_buffer = NULL;
	}
}

u32_t record_get_count_from_name(char *name)
{
	char *tmp;
	char *temp;

	tmp = strstr(name, "REC");
	if (!tmp) {
		return 0;
	} else {
		tmp += strlen("REC");
		temp = strstr(tmp, RECORD_FILE_FORMAT);
		if (!temp)
			return 0;

		temp[0] = 0;
		return atoi(tmp);
	}
}

#ifdef RECORD_FILE_BITMAP
static int _record_update_file_bitmaps(struct record_app_t *record, const char *dir)
{
	int res;
	u32_t count = 0;
	int files = 0;
	struct fs_dirent *entry = app_mem_malloc(sizeof(struct fs_dirent));
	struct fs_dir_t *dirp = app_mem_malloc(sizeof(struct fs_dir_t));

	if (!entry || !dirp)
		return -ENOMEM;

	memset(record->file_bitmaps, 0, sizeof(record->file_bitmaps));
	/* Verify fs_opendir() */
	res = fs_opendir(dirp, dir);
	if (res) {
		SYS_LOG_ERR("Error opening dir %s [%d]\n", dir, res);
		app_mem_free(entry);
		app_mem_free(dirp);
		return -EINVAL;
	}

	for (;;) {
		/* Verify fs_readdir() */
		res = fs_readdir(dirp, entry);

		/* entry.name[0] == 0 means end-of-dir */
		if (res || entry->name[0] == 0)
			break;

		if (entry->type != FS_DIR_ENTRY_FILE)
			continue;

		count = record_get_count_from_name(entry->name);
		if (count && count <= MAX_RECORD_FILES) {
			count--;
			record->file_bitmaps[count / 32] |= 1 << (count % 32);
			files++;
		}
	}

	/* Verify fs_closedir() */
	fs_closedir(dirp);

	app_mem_free(entry);
	app_mem_free(dirp);
	return files;
}
#endif

int record_prepare(char *dir)
{
	int res = 0;

	strncpy(p_record->dir, dir, sizeof(p_record->dir));
	if (check_file_dir_exists(p_record->dir)) {
		res = fs_mkdir(p_record->dir);

		if (res) {
			SYS_LOG_ERR("mkdir:%s [%d]\n", p_record->dir, res);
			return -ENOENT;
		}
	} else {
		_record_get_file_count(p_record);
		_record_repair_file(p_record);
#ifdef RECORD_FILE_BITMAP
		u32_t begin = k_cycle_get_32();

		res = _record_update_file_bitmaps(p_record, p_record->dir);
		if (res == 0) { /*no record file*/
			SYS_LOG_WRN("NO record file");
		}
		SYS_LOG_INF("update bitmaps :%d us,files :%d\n", (k_cycle_get_32() - begin) / 24, res);
#endif
	}
	SYS_LOG_INF("file count:%d", p_record->file_count);
	_record_restore_play_state();
	return 0;
}

static void _record_start_check_disk_timer(void)
{
#ifdef CONFIG_MUTIPLE_VOLUME_MANAGER
	thread_timer_start(&p_record->monitor_timer, 100, 0);
	p_record->is_disk_check = 1;
#else
	record_prepare("/USB://RECORD");
#endif
}

static void _record_auracast_switch_handler(struct thread_timer *ttimer,
				   void *expiry_fn_arg){
	if (!p_record) {
		return;
	}
	if(!p_record->lcplayer && auracast_bms_source_inited()){
		SYS_LOG_INF("notify record stop\n");
		btplayer_auracast_bms_to_bmr();
	}
}

static int _record_init(void)
{
	if (p_record)
		return 0;

	p_record = app_mem_malloc(sizeof(struct record_app_t));
	if (!p_record) {
		SYS_LOG_ERR("malloc fail!\n");
		return -ENOMEM;
	}
#ifdef CONFIG_RECORDER
	recorder_start_stop(0);
#endif
	memset(p_record, 0, sizeof(struct record_app_t));
#ifndef RECORD_PALY_NORMAL
	p_record->volume_backup = system_volume_get(AUDIO_STREAM_DEFAULT);
	system_volume_set(AUDIO_STREAM_DEFAULT, audio_policy_get_max_volume(AUDIO_STREAM_DEFAULT), false);
	media_player_set_effect_bypass(true);
#endif
	//fix record play mute
	if (karaoke_player_get_vocal_remove_state()) {
		btplayer_karaoke_set_mic_vocal_remove();
	}
#ifdef RECORD_BGM_RATIO
	mixer_param_t mic_mix;

	audio_effect_policy_get_mixer_param(1, &p_record->mic_mix, sizeof(p_record->mic_mix));
	mic_mix.mixer_position = p_record->mic_mix.mixer_position;
	mic_mix.m_percent = p_record->mic_mix.m_percent;
	mic_mix.s_percent = RECORD_BGM_RATIO;
	audio_effect_policy_set_mixer_param(1, (void *)&mic_mix, sizeof(mic_mix));

	media_player_set_mic_sub_effect(media_player_get_current_karaoke_player(), audio_effect_policy_get_mse_sub_type());
#endif
	record_init_timer(p_record);

	_record_start_check_disk_timer();
	
	thread_timer_init(&p_record->broadcast_switch_timer, _record_auracast_switch_handler, NULL);

	SYS_LOG_INF("ok\n");
	return 0;
}
static int _record_exit()
{
	if (!p_record)
		goto exit;

	recplayer_bp_save(p_record);
	recplayer_stop(p_record, false);
	record_deinit_timer(p_record);
	thread_timer_stop(&p_record->broadcast_switch_timer);
#ifndef RECORD_PALY_NORMAL
	system_volume_set(AUDIO_STREAM_DEFAULT, p_record->volume_backup, false);
	media_player_set_effect_bypass(false);
#endif

#ifdef RECORD_BGM_RATIO
	mixer_param_t mic_mix;
	//mix param not set; resume mix param
	audio_effect_policy_get_mixer_param(1, &mic_mix, sizeof(mic_mix));
	if (mic_mix.m_percent == p_record->mic_mix.m_percent
	    && mic_mix.s_percent == RECORD_BGM_RATIO) {
		audio_effect_policy_set_mixer_param(1, (void *)&p_record->mic_mix, sizeof(p_record->mic_mix));
		media_player_set_mic_sub_effect(media_player_get_current_karaoke_player(), audio_effect_policy_get_mse_sub_type());
	}
#endif
	app_mem_free(p_record);

	p_record = NULL;

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

exit:

	SYS_LOG_INF(" -- finish--\n");
	return 0;
}

struct record_app_t* record_get_app(void)
{
	return p_record;
}

static int _record_main_prc(struct app_msg *msg)
{
	SYS_LOG_INF("msg type %d, cmd %d", msg->type, msg->cmd);
	if (!p_record)
		return 0;

	switch (msg->type) {
	case MSG_MEDIA_EVENT:
		record_media_event_proc(msg);
		break;

	case MSG_RECORD_EVENT:
		record_event_proc(msg);
		break;

	case MSG_BT_EVENT:
		record_bt_event_proc(msg);
		break;

	default:
		SYS_LOG_ERR("error: 0x%x!\n", msg->type);
		break;
	}

	return 0;
}

static uint32_t _record_get_state(void)
{
	struct record_app_t *record = record_get_app();
	
	if (!record)
		return BTPLAYER_STATE_NONE;

	if (record->music_state != RECFILE_STATUS_STOP)
		return BTPLAYER_STATE_PLAYING;
	else
		return BTPLAYER_STATE_PAUSED;
}

void record_play_check_disk(const char *disk)
{
	struct record_app_t *record = record_get_app();
	if (record) {
		if (strncmp(record->dir, disk, strlen(disk)) == 0){
			struct app_msg msg = { 0 };

			msg.type = MSG_SWITCH_APP;
			/* exit record paly */
			msg.value = BTPLAYER_MODE_BR_MUSIC;
			send_async_msg(APP_ID_BTPLAYER, &msg);
		}
	}
}

BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_RECORD, BTPLAYER_RECORD_PRIORITY, _record_init, _record_exit,
    _record_main_prc, _record_get_state);
