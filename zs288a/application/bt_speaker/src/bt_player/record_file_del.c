#include <zephyr/logging/log.h>
#include <mem_manager.h>
#include <srv_manager.h>
#include <msg_manager.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stream.h>
#include <file_stream.h>

#include "bt_player_private.h"
#include "sys_manager.h"
#include "app_defines.h"

#ifdef CONFIG_FS_MANAGER
#include <fs_manager.h>
#endif


#define MAX_RECORD_FILES (99999)
#define RECORD_DIR_LEN (16)
#define RECORD_FILE_PATH_LEN	(32)
#define RECORD_BPINFO_LEN	(64)

const char REC_BPINFO_FILE[] = "_record.log";
const char REC_COUNT_TAG[] = "file_count:";
const char REC_COUNT_END_TAG[] = ",";


struct record_del_info_t {
	char dir[RECORD_DIR_LEN + 1];
	char file_path[RECORD_FILE_PATH_LEN];
	u16_t file_count;
	u16_t max_seq;
};

static struct record_del_info_t *p_record_del_info = NULL;

static int _record_file_get_count_from_name(char *name)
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

static int _update_record_file_info(void)
{
	int res;
	u32_t count = 0, max_seq = 0;
	struct fs_dirent *entry = app_mem_malloc(sizeof(struct fs_dirent));
	struct fs_dir_t *dirp = app_mem_malloc(sizeof(struct fs_dir_t));

	if (!entry || !dirp)
		return -ENOMEM;

	/* Verify fs_opendir() */
	res = fs_opendir(dirp, p_record_del_info->dir);
	if (res) {
		SYS_LOG_ERR("Error opening dir %s [%d]\n", p_record_del_info->dir, res);
		app_mem_free(entry);
		app_mem_free(dirp);
		return -EINVAL;
	}

	u32_t begin = k_cycle_get_32();
	for (;;) {
		/* Verify fs_readdir() */
		res = fs_readdir(dirp, entry);

		/* entry.name[0] == 0 means end-of-dir */
		if (res || entry->name[0] == 0)
			break;

		if (entry->type != FS_DIR_ENTRY_FILE)
			continue;

		count = _record_file_get_count_from_name(entry->name);
//		printk("name:%s %d\n", entry->name, count);
		if (count > max_seq && count <= MAX_RECORD_FILES) {
			max_seq = count;
		}
	}
	/* Verify fs_closedir() */
	fs_closedir(dirp);
	SYS_LOG_INF("update time :%d us\n", (k_cycle_get_32() - begin) / 24);
	SYS_LOG_INF("max seq:%d", max_seq);
	p_record_del_info->max_seq = max_seq;
	app_mem_free(entry);
	app_mem_free(dirp);
	return 0;
}

static int _check_file_dir_exists(const char *path)
{
	int res = 0;
	struct fs_dirent *entry = NULL;

	/* Verify fs_stat() */
	entry = app_mem_malloc(sizeof(struct fs_dirent));
	if (entry) {
		res = fs_stat(path, entry);
		if (res) {
			SYS_LOG_INF("%s not found (res=%d)\n", path, res);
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

static int _get_record_file_count(void)
{
	char *bp_info_buffer = NULL;
	io_stream_t getbp_stream = NULL;
	char *tmp;
	char *tmp_end;
	int ret = 0;
	char file_name[sizeof(REC_BPINFO_FILE) + strlen(p_record_del_info->dir) + 1];

	memset(file_name, 0, sizeof(file_name));

	snprintf(file_name, sizeof(file_name), "%s/%s", p_record_del_info->dir, REC_BPINFO_FILE);
	/* check the wav_path record file exists  */
	if (_check_file_dir_exists(file_name)) {
		SYS_LOG_INF("%s is not exist\n", file_name);
		p_record_del_info->file_count = 0;
		goto exit;
	}

	bp_info_buffer = app_mem_malloc(RECORD_BPINFO_LEN);
	if (!bp_info_buffer) {
		SYS_LOG_ERR("malloc failed\n");
		goto exit;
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
		tmp = strstr(bp_info_buffer, REC_COUNT_TAG);
		if (!tmp) {
			SYS_LOG_WRN("count null\n");
			goto exit;
		}
		tmp += strlen(REC_COUNT_TAG);
		tmp_end = strstr(tmp, REC_COUNT_END_TAG);
		if (!tmp_end) {
			SYS_LOG_WRN("count not end flag\n");
			goto exit;
		}
		tmp_end[0] = 0;
		p_record_del_info->file_count = atoi(tmp);
		if (p_record_del_info->file_count > MAX_RECORD_FILES || p_record_del_info->file_count == 0){
			SYS_LOG_WRN("count invalid : %d\n", p_record_del_info->file_count);
			goto exit;
		}
	} else {
		SYS_LOG_WRN("file: %s is null\n", REC_BPINFO_FILE);
		goto exit;
	}
	stream_close(getbp_stream);
	stream_destroy(getbp_stream);
	getbp_stream = NULL;
	app_mem_free(bp_info_buffer);
	bp_info_buffer = NULL;
	SYS_LOG_INF("file_count:%d", p_record_del_info->file_count);
	return 0;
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
	
	return -1;
}

static int _get_record_file_latest(void)
{
	if (!_get_record_file_count()) {
		snprintf(p_record_del_info->file_path, sizeof(p_record_del_info->file_path), "%s/REC%05u%s", p_record_del_info->dir, p_record_del_info->file_count, RECORD_FILE_FORMAT);
		return 0;
	}
	return -1;
}

static int _record_file_storage_delete(void)
{
    struct fs_dirent finfo;
    int ret = 1;

    if (p_record_del_info->file_path == NULL) {
        ret = -1;
	goto exit;
    }

    SYS_LOG_INF("del %s", p_record_del_info->file_path);
    if (p_record_del_info->file_path[0] == '\0') {
        goto exit;
    }
    memset(&finfo, 0, sizeof(struct fs_dirent));

    ret = fs_stat(p_record_del_info->file_path, &finfo);
    if (ret == 0) {
        ret = fs_unlink(p_record_del_info->file_path);
    }else{
	SYS_LOG_ERR("fs stat err");
    }

exit:
    SYS_LOG_INF("%s(%d)\n", ret==0 ? "succ" : "fail", ret);
    return ret;
}

static void _record_file_update_count(u16_t update_file_count)
{  
	char file_name[sizeof(REC_BPINFO_FILE) + strlen(p_record_del_info->dir) + 1];
	char *bp_info_buffer = NULL;
	io_stream_t setbp_stream = NULL;
	int ret = 0;

	memset(file_name, 0, sizeof(file_name));
	snprintf(file_name, sizeof(file_name), "%s/%s", p_record_del_info->dir, REC_BPINFO_FILE);

	bp_info_buffer = app_mem_malloc(RECORD_BPINFO_LEN);
	if (!bp_info_buffer) {
		SYS_LOG_ERR("malloc failed\n");
		return;
	}
	SYS_LOG_DBG("file:%s\n", file_name);
	setbp_stream = file_stream_create((void *)file_name);
	if (setbp_stream) {
		ret = stream_open(setbp_stream, MODE_OUT);
		if (ret) {
			SYS_LOG_ERR("stream open failed %d\n", ret);
			stream_destroy(setbp_stream);
			setbp_stream = NULL;
			goto exit;
		}
	} else {
		SYS_LOG_ERR("stream create failed !!\n");
		goto exit;
	}
	

	p_record_del_info->file_count = update_file_count;

	SYS_LOG_INF("file_count:%d", p_record_del_info->file_count);
	memset(bp_info_buffer, 0, RECORD_BPINFO_LEN);
	snprintf(bp_info_buffer, RECORD_BPINFO_LEN, "%s%d,", REC_COUNT_TAG, p_record_del_info->file_count);
	stream_write(setbp_stream, bp_info_buffer, RECORD_BPINFO_LEN);

	stream_close(setbp_stream);
	stream_destroy(setbp_stream);
	setbp_stream = NULL;

	app_mem_free(bp_info_buffer);
	bp_info_buffer = NULL;
	return;
exit:
	if (setbp_stream) {
		stream_close(setbp_stream);
		stream_destroy(setbp_stream);
		setbp_stream = NULL;
	}
	if (bp_info_buffer) {
		app_mem_free(bp_info_buffer);
		bp_info_buffer = NULL;
	}
}

static void _record_file_del_latest(void)
{
	if (fs_manager_get_volume_state("/USB:") && !disk_access_status("USB")) {
		snprintf(p_record_del_info->dir, sizeof(p_record_del_info->dir), "%s", "/USB://RECORD");
	} else if (fs_manager_get_volume_state("/SD:") && !disk_access_status("SD")) {
		snprintf(p_record_del_info->dir, sizeof(p_record_del_info->dir), "%s", "/SD://RECORD");
	} else {
		SYS_LOG_INF("no disk");
	}

	if(_get_record_file_latest() == 0){
		_record_file_storage_delete();

//		if (_record_file_storage_delete() == 0) {
//			_record_file_update_count(p_record_del_info->file_count--);
//		}
	}else{
		SYS_LOG_WRN("del record file");
	}
	
	if(_update_record_file_info() == 0){
		if (p_record_del_info->file_count != p_record_del_info->max_seq) {
			_record_file_update_count(p_record_del_info->max_seq);
		}
	}else{
		SYS_LOG_ERR("update record info err");
	}
}

static int _record_file_del_by_path(char *filepath)
{
	//wait to do
	if (filepath && strlen(filepath) <= RECORD_FILE_PATH_LEN) {
		memcpy(p_record_del_info->file_path, filepath, strlen(filepath));
		printk("_record_del:%s\n", filepath);
	}else{
		SYS_LOG_ERR("err filepath");
		return -1;
	}

	if (!strncmp(filepath, "/USB:", strlen("/USB:"))) {
		snprintf(p_record_del_info->dir, sizeof(p_record_del_info->dir), "%s", "/USB://RECORD");
	}else if(!strncmp(filepath, "/SD:", strlen("/SD:"))){
		snprintf(p_record_del_info->dir, sizeof(p_record_del_info->dir), "%s", "/SD://RECORD");
	}else{
		SYS_LOG_ERR("path err:%s", filepath);
		return -1;
	}

	if (_get_record_file_count()) {
		SYS_LOG_INF("get file count err");
		return -1;
	}

//	if(_record_file_storage_delete() == 0){
//		if (_record_file_del_get_count_from_name(p_record_del_info->file_path) == p_record_del_info->file_count) {
//			_record_file_update_count(p_record_del_info->file_count--);
//		}
//	}
	_record_file_storage_delete();
	
	if(_update_record_file_info() == 0){
		if (p_record_del_info->file_count != p_record_del_info->max_seq) {
			_record_file_update_count(p_record_del_info->max_seq);
		}
	}else{
		SYS_LOG_INF("update record info err");
	}
	return 0;
}

int record_file_del(char *filepath, int del_from_record)
{
#ifdef CONFIG_RECORDER
	if (recorder_service_running()) {
		SYS_LOG_INF("recording...");
		return 0;
	}
#endif
	if (btplayer_get_mode() != BTPLAYER_MODE_RECORD) {
		SYS_LOG_INF("not record playing");
		return 0;
	}

	if (btplayer_get_mode() == BTPLAYER_MODE_RECORD && !del_from_record) {
		struct app_msg new_msg = { 0 };
		new_msg.type = MSG_MEDIA_EVENT;
		new_msg.cmd = BTPLAYER_CMD_REC_FILE_DEL;

		send_async_msg(APP_ID_BTPLAYER, &new_msg);
	} else {
		p_record_del_info = app_mem_malloc(sizeof(struct record_del_info_t));
		memset(p_record_del_info, 0, sizeof(struct record_del_info_t));

		if (filepath == NULL) {
			_record_file_del_latest();
		} else {
			_record_file_del_by_path(filepath);
		}
		app_mem_free(p_record_del_info);
	}
	
	return 0;
}
