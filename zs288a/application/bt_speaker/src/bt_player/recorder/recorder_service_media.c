
#include "recorder.h"
#include "bt_player_private.h"
#include "app_defines.h"
#include "ringbuff_stream.h"
#include "media_mem.h"
#ifdef CONFIG_DVFS
#include "drivers/dvfs.h"
#endif

#define CONFIG_RECORDER_SRV_CACHE


#define DISK_FREE_SPACE_MIN	(1)	/* 1MB */
#define RECORD_DISK_FREE_SPACE_MIN	(10)	/* 10MB */
#define RECORD_FILE_SIZE_MAX	(512)	/* 512MB */

#define SYNC_RECORD_DATA_PERIOD 10 //OS_MSEC(10)
#define RECORD_BPINFO_LEN	(64)
#define RECORDER_SRV_READ_CACHE_LEN (0x800)

#define WAV_HEADER_SIZE		(60)
#define WAV_FILE_SIZE_OFFSET	(4)
#define WAV_DATA_SIZE_OFFSET	(56)
#define WAV_SAMPLE_CNT_OFFSET	(48)

const char RECORDER_BPINFO_FILE[] = "_record.log";
const char RECORDER_COUNT_TAG[] = "file_count:";
const char RECORDER_COUNT_END_TAG[] = ",";

static struct recorder_service_t *p_recorder_service = NULL;

//static media_record_info_t g_record_info;
//static bool need_record = false;
OS_MUTEX_DEFINE(media_record_info_mutex);

#ifdef CONFIG_RECORDER_SRV_CACHE
static char recorder_srv_adpcm_cache[0x2000]  __aligned(4) __in_section_unique(bss.common.ram);

extern io_stream_t recorder_srv_stream_create_ext(void *ring_buff, u32_t ring_buff_size);
extern int recorder_srv_get_cache_addr(io_stream_t handle, unsigned char **buf, int len);
extern int record_srv_drop_consumed_data(io_stream_t handle, int len);
#endif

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

/* FIXME: Should sync when encoder library's behaviour changed ? */
int wav_repair_filhdr(u8_t format, io_stream_t fstream)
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
	
//	if (data_size > 128 * WAV_ENCODE_CHANNEL * 100) {
//		data_size -= 128 * WAV_ENCODE_CHANNEL * 20;
//		SYS_LOG_INF("drop wav end:%d", 128 * WAV_ENCODE_CHANNEL * 20);
//	}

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
#ifdef CONFIG_RECORDER_SRV_CACHE
static io_stream_t _recorder_srv_create_outputstream(void)
{
	int ret = 0;

	memset(recorder_srv_adpcm_cache, 0, sizeof(recorder_srv_adpcm_cache));
	io_stream_t output_stream = recorder_srv_stream_create_ext(recorder_srv_adpcm_cache, sizeof(recorder_srv_adpcm_cache));

	if (!output_stream) {
		goto exit;
	}

	ret = stream_open(output_stream, MODE_IN_OUT);
	if (ret) {
		stream_destroy(output_stream);
		output_stream = NULL;
		goto exit;
	}

exit:
	SYS_LOG_INF(" %p\n", output_stream);
	return output_stream;
}
#endif

int recorder_start_stop(int start);

static void _recorder_service_restart_record(void)
{
	/* stop service record */
//	recorder_start_stop(false);
	send_msg_to_btplayer(MSG_RECORDER_START_STOP, 0, NULL, 0);
	/* start service record */
//	recorder_start_stop(true);
	send_msg_to_btplayer(MSG_RECORDER_START_STOP, 1, NULL, 0);
}

static void _recorder_service_stop_record(void)
{
	/* stop service record */
//	recorder_start_stop(false);
	send_msg_to_btplayer(MSG_RECORDER_START_STOP, 0, NULL, 0);
}

static void _recorder_stream_observer_notify(void *observer, int readoff, int writeoff, int total_size,
    unsigned char *buf, int num, stream_notify_type type)
{
#ifndef CONFIG_RECORDER_SRV_CACHE
	int res = 0;
#endif
	/*record file more than 512M byte will start next*/
	if (writeoff >= RECORD_FILE_SIZE_MAX * 1024 * 1024) {
		SYS_LOG_INF("%d B more than 512M\n", writeoff);
		if (!p_recorder_service->file_is_full) {
			p_recorder_service->file_is_full = 1;
			_recorder_service_restart_record();
		}
	}

	if (p_recorder_service->disk_space_less) {
		if (writeoff >= (p_recorder_service->disk_space_size - DISK_FREE_SPACE_MIN) * 1024 * 1024) {
			SYS_LOG_WRN("no space\n");
			p_recorder_service->disk_space_less = 0;
			/* stop service record */
			_recorder_service_stop_record();
			bt_player_event_notify(BTPLAYER_EVENT_DISK_FULL, NULL, 0);
		}
	}
#ifndef CONFIG_RECORDER_SRV_CACHE
	if (++p_recorder_service->read_cache_times < 1000)
		return;

	p_recorder_service->read_cache_times = 0;

	res = stream_flush(p_recorder_service->output_stream);

	if (res) {
		SYS_LOG_ERR("sync fail\n");
	} else {
		printk("sync ok size:%d\n", writeoff);
	}
#endif
}

#ifdef CONFIG_RECORDER_SRV_CACHE
static u32_t cost = 0;
static u8_t write_abnormal = 0;

static void _recorder_srv_read_cache(void)
{
	int sum_len = 0;
	unsigned char *temp_cache_buf = NULL;
	u32_t begin = k_uptime_get_32();
	bool need_flush = false;
//	FATFS *fs = NULL;
	u32_t debug_begin = 0, debug_end = 0;

	if (begin - cost > (SYNC_RECORD_DATA_PERIOD + 10))
		printk("call timer cost %d ms\n", begin - cost);

	while (stream_get_length(p_recorder_service->cache_stream) >= RECORDER_SRV_READ_CACHE_LEN) {
		if (recorder_srv_get_cache_addr(p_recorder_service->cache_stream, &temp_cache_buf, RECORDER_SRV_READ_CACHE_LEN) < 0) {
			SYS_LOG_ERR("error\n");
			return;
		}
		debug_begin = k_uptime_get_32();
		if (stream_write(p_recorder_service->output_stream, temp_cache_buf, RECORDER_SRV_READ_CACHE_LEN) != RECORDER_SRV_READ_CACHE_LEN){
			SYS_LOG_ERR("write err\n");
			_recorder_service_stop_record();
			write_abnormal = 1;
			return ;
		}
		debug_end = k_uptime_get_32();
		if (debug_end - debug_begin > 100) {
			printk("--write %d bytes use %d ms--\n", RECORDER_SRV_READ_CACHE_LEN, debug_end - debug_begin);
			if (debug_end - debug_begin > 800) {
				_recorder_service_stop_record();
				write_abnormal = 1;
				return ;
			}
		}

		record_srv_drop_consumed_data(p_recorder_service->cache_stream, RECORDER_SRV_READ_CACHE_LEN);
		sum_len += RECORDER_SRV_READ_CACHE_LEN;
		need_flush = true;
		if (sum_len > RECORDER_SRV_READ_CACHE_LEN * 10) {
			SYS_LOG_WRN("write too long time");
			break;
		}
	}
	cost = k_uptime_get_32();

	if (cost - begin > 100)
		printk("write %d bytes use %d ms\n", sum_len, cost - begin);

//	if (need_flush) {
//		if (fs_manager_get_fsinfo(strncmp(p_recorder_service->dir, "/SD:", strlen("/SD:")) ? "/USB:" : "/SD:", &fs) == 0) {
//			disk_ioctl(fs->pdrv, CTRL_SYNC, 0);
//		}
//	}

}

static void _recorder_sync_data_timer_handle(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	int res = 0;

	if (!p_recorder_service || !p_recorder_service->output_stream || !p_recorder_service->cache_stream || write_abnormal)
		return;

	_recorder_srv_read_cache();

	if (++p_recorder_service->read_cache_times < 5000 / SYNC_RECORD_DATA_PERIOD) /*5s sync data to disk*/
		return;

	p_recorder_service->read_cache_times = 0;

	res = stream_flush(p_recorder_service->output_stream);

	if (res) {
		SYS_LOG_ERR("sync fail\n");
	} else {
		printk("sync ok\n");
	}
}
#endif

struct recorder_service_t* recorder_get_service(void)
{
	return p_recorder_service;
}

#ifdef RECORDER_FILE_BITMAP
static u32_t _recorder_service_get_count_from_name(char *name)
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

static void _recorder_service_set_file_bitmaps(u16_t file_count)
{
	if (file_count && file_count <= MAX_RECORD_FILES) {
		file_count--;
		p_recorder_service->file_bitmaps[file_count / 32] |= 1 << (file_count % 32);
	}
}

static int _recorder_service_update_file_bitmaps(void)
{
	int res;
	u32_t count = 0;
	struct fs_dirent *entry = app_mem_malloc(sizeof(struct fs_dirent));
	struct fs_dir_t *dirp = app_mem_malloc(sizeof(struct fs_dir_t));

	if (!entry || !dirp)
		return -ENOMEM;

	memset(p_recorder_service->file_bitmaps, 0, sizeof(p_recorder_service->file_bitmaps));
	/* Verify fs_opendir() */
	res = fs_opendir(dirp, p_recorder_service->dir);
	if (res) {
		SYS_LOG_ERR("Error opening dir %s [%d]\n", p_recorder_service->dir, res);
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

		count = _recorder_service_get_count_from_name(entry->name);
		if (count && count <= MAX_RECORD_FILES) {
			count--;
			p_recorder_service->file_bitmaps[count / 32] |= 1 << (count % 32);
		}
	}

	/* Verify fs_closedir() */
	fs_closedir(dirp);

	app_mem_free(entry);
	app_mem_free(dirp);
	return 0;
}
#endif

static int check_file_dir_exists(const char *path)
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

static char* _recorder_service_create_file_path(void)
{
#ifdef RECORDER_FILE_BITMAP
	int check_file_times = 1;

	while (check_file_times++ <= MAX_RECORD_FILES) {
		memset(p_recorder_service->file_path, 0, sizeof(p_recorder_service->file_path));
		if (p_recorder_service->file_count >= MAX_RECORD_FILES) {
			p_recorder_service->file_count = 0;
		}

		if ((1 << (p_recorder_service->file_count % 32)) & p_recorder_service->file_bitmaps[p_recorder_service->file_count / 32]) {
			p_recorder_service->file_count++;
			continue;
		}
		snprintf(p_recorder_service->file_path, sizeof(p_recorder_service->file_path), "%s/REC%05u%s", p_recorder_service->dir, ++p_recorder_service->file_count, RECORD_FILE_FORMAT);
		_recorder_service_set_file_bitmaps(p_recorder_service->file_count);
		return p_recorder_service->file_path;
	}
	SYS_LOG_WRN("file_count %d more than %d\n", p_recorder_service->file_count, MAX_RECORD_FILES);
	p_recorder_service->file_count = 0;
	return NULL;
#else
	memset(p_recorder_service->file_path, 0, sizeof(p_recorder_service->file_path));
	if (p_recorder_service->file_count >= MAX_RECORD_FILES) {
		SYS_LOG_WRN("file_count %d more than %d\n", p_recorder_service->file_count, MAX_RECORD_FILES);
		p_recorder_service->file_count = 0;
		return NULL;
	}
	snprintf(p_recorder_service->file_path, sizeof(p_recorder_service->file_path), "%s/REC%05u%s", p_recorder_service->dir, ++p_recorder_service->file_count, RECORD_FILE_FORMAT);
	return p_recorder_service->file_path;
#endif
}

static void _recorder_service_repair_file(void)
{
	char *file_path = NULL;
	io_stream_t stream_wav;
	int res = 0;

#ifdef CONFIG_PROPERTY
	property_get("RECORD_FILE_PATH", p_recorder_service->file_path, sizeof(p_recorder_service->file_path));
#endif
	snprintf(p_recorder_service->file_path, sizeof(p_recorder_service->file_path), "%s/REC%05u%s", p_recorder_service->dir, p_recorder_service->file_count, RECORD_FILE_FORMAT);
	
	file_path = strstr(p_recorder_service->file_path, RECORD_FILE_FORMAT);
	if (!file_path)
		return;
	if (check_file_dir_exists(p_recorder_service->file_path)) {
		SYS_LOG_WRN("file:%s not exist\n", p_recorder_service->file_path);
		return;
	}
	SYS_LOG_INF("path:%s\n", p_recorder_service->file_path);
	stream_wav = file_stream_create((void *)p_recorder_service->file_path);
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
	wav_repair_filhdr(RECORD_MEDIA_FORMAT, stream_wav);

	stream_close(stream_wav);
	stream_destroy(stream_wav);
}

void _recorder_service_get_file_count(void)
{
	char file_name[sizeof(RECORDER_BPINFO_FILE) + strlen(p_recorder_service->dir) + 1];
	char *bp_info_buffer = NULL;
	io_stream_t getbp_stream = NULL;
	char *tmp;
	char *tmp_end;
	int ret = 0;

	memset(file_name, 0, sizeof(file_name));
	snprintf(file_name, sizeof(file_name), "%s/%s", p_recorder_service->dir, RECORDER_BPINFO_FILE);
	/* check the wav_path record file exists  */
	if (check_file_dir_exists(file_name)) {
		SYS_LOG_INF("%s is not exist\n", file_name);
		p_recorder_service->file_count = 0;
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
		tmp = strstr(bp_info_buffer, RECORDER_COUNT_TAG);
		if (!tmp) {
			SYS_LOG_WRN("count null\n");
			goto exit;
		}
		tmp += strlen(RECORDER_COUNT_TAG);
		tmp_end = strstr(tmp, RECORDER_COUNT_END_TAG);
		if (!tmp_end) {
			SYS_LOG_WRN("count not end flag\n");
			goto exit;
		}
		tmp_end[0] = 0;
		p_recorder_service->file_count = atoi(tmp);
		if (p_recorder_service->file_count > MAX_RECORD_FILES)
			SYS_LOG_WRN("count invalid : %d\n", p_recorder_service->file_count);
	} else {
		SYS_LOG_WRN("file: %s is null\n", RECORDER_BPINFO_FILE);
		goto exit;
	}
	stream_close(getbp_stream);
	stream_destroy(getbp_stream);
	getbp_stream = NULL;

	app_mem_free(bp_info_buffer);
	bp_info_buffer = NULL;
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

static void _recorder_service_set_file_count(void)
{
	char file_name[sizeof(RECORDER_BPINFO_FILE) + strlen(p_recorder_service->dir) + 1];
	char *bp_info_buffer = NULL;
	io_stream_t setbp_stream = NULL;
	int ret = 0;

	memset(file_name, 0, sizeof(file_name));
	snprintf(file_name, sizeof(file_name), "%s/%s", p_recorder_service->dir, RECORDER_BPINFO_FILE);
	printk("dir:%s\n", p_recorder_service->dir);
	bp_info_buffer = app_mem_malloc(RECORD_BPINFO_LEN);
	if (!bp_info_buffer) {
		SYS_LOG_ERR("malloc failed\n");
		return;
	}
	SYS_LOG_INF("file:%s\n", file_name);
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
	memset(bp_info_buffer, 0, RECORD_BPINFO_LEN);
	snprintf(bp_info_buffer, RECORD_BPINFO_LEN, "%s%d,", RECORDER_COUNT_TAG, p_recorder_service->file_count);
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

static int _recorder_service_init(void)
{
	int ret = 0;

	if (p_recorder_service)
		return ret;

	p_recorder_service = app_mem_malloc(sizeof(struct recorder_service_t));
	if (!p_recorder_service) {
		SYS_LOG_ERR("malloc fail!\n");
		ret = -ENOMEM;
		goto exit;
	}
#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
  	dvfs_set_level(DVFS_LEVEL_PERFORMANCE, "recorder");
#endif
	memset(p_recorder_service, 0, sizeof(struct recorder_service_t));

	if (fs_manager_get_volume_state("/USB:") && !disk_access_status("USB")) {
		strncpy(p_recorder_service->dir, "/USB://RECORD", sizeof(p_recorder_service->dir));
	} else if (fs_manager_get_volume_state("/SD:") && !disk_access_status("SD")) {
		strncpy(p_recorder_service->dir, "/SD://RECORD", sizeof(p_recorder_service->dir));
	} else {
		SYS_LOG_ERR("no disk!\n");
		ret = -1;
		goto exit;
	}

	if (check_file_dir_exists(p_recorder_service->dir)) {
		int res = fs_mkdir(p_recorder_service->dir);

		if (res) {
			SYS_LOG_ERR("Error creating dir \"%s\" [%d]\n", p_recorder_service->dir, res);
			ret = -1;
			goto exit;
		}
	}

	_recorder_service_get_file_count();
	_recorder_service_repair_file();
#ifdef RECORDER_FILE_BITMAP
	u32_t begin = k_uptime_get_32();

	_recorder_service_update_file_bitmaps();
	SYS_LOG_INF("update bitmaps :%d ms\n", k_uptime_get_32() - begin);
#endif
	SYS_LOG_INF("ok\n");
	return ret;
exit:
	app_mem_free(p_recorder_service);
	p_recorder_service = NULL;
	return ret;
}

#ifdef CONFIG_RECORDER_SRV_CACHE
static void _recorder_srv_sync_cache_to_disk(void)
{
	int len = 0;
	unsigned char *temp_cache_buf = NULL;

	if (!p_recorder_service->output_stream || !p_recorder_service->cache_stream || write_abnormal)
		return;
	while ((len = stream_get_length(p_recorder_service->cache_stream)) > 0) {
		SYS_LOG_INF("sync cache len:%d\n", len);
		if (len > RECORDER_SRV_READ_CACHE_LEN)
			len = RECORDER_SRV_READ_CACHE_LEN;

		if (recorder_srv_get_cache_addr(p_recorder_service->cache_stream, &temp_cache_buf, len) < 0) {
			SYS_LOG_ERR("error\n");
			break;
		}

		stream_write(p_recorder_service->output_stream, temp_cache_buf, len);
		record_srv_drop_consumed_data(p_recorder_service->cache_stream, RECORDER_SRV_READ_CACHE_LEN);

		if (len != RECORDER_SRV_READ_CACHE_LEN) {
			SYS_LOG_INF("len:%d\n", len);
			break;
		}
	}
}
#endif

static void _recorder_service_stop(void)
{
	if (!p_recorder_service)
		return;

	if (thread_timer_is_running(&p_recorder_service->sync_data_timer))
		thread_timer_stop(&p_recorder_service->sync_data_timer);

	if (p_recorder_service->player) {
        media_player_fade_out(p_recorder_service->player, 20);

        for(int i=0; i<30; i++) {
            os_sleep(2);
            _recorder_sync_data_timer_handle(NULL, NULL);
        }

		media_player_stop(p_recorder_service->player);
		media_player_close(p_recorder_service->player);
	}

#ifdef CONFIG_RECORDER_SRV_CACHE
	_recorder_srv_sync_cache_to_disk();
#endif
	wav_repair_filhdr(RECORD_MEDIA_FORMAT, p_recorder_service->output_stream);

	p_recorder_service->player = NULL;

	if (p_recorder_service->input_stream) {
		stream_close(p_recorder_service->input_stream);
		stream_destroy(p_recorder_service->input_stream);
		p_recorder_service->input_stream = NULL;
	}

	if (p_recorder_service->cache_stream) {
		stream_close(p_recorder_service->cache_stream);
		stream_destroy(p_recorder_service->cache_stream);
		p_recorder_service->cache_stream = NULL;
	}

	if (p_recorder_service->output_stream) {
		stream_close(p_recorder_service->output_stream);
		stream_destroy(p_recorder_service->output_stream);
		p_recorder_service->output_stream = NULL;
	}
	p_recorder_service->recording = 0;

	SYS_LOG_INF("ok\n");

}

static io_stream_t _recorder_create_stream(int mem_type, int stream_type)
{
	int ret = 0;
	io_stream_t stream = ringbuff_stream_create_ext(
	    media_mem_get_cache_pool(mem_type, stream_type),
	    media_mem_get_cache_pool_size(mem_type, stream_type));

	if (!stream) {
		goto exit;
	}

	ret = stream_open(stream, MODE_IN_OUT);
	if (ret) {
		stream_destroy(stream);
		stream = NULL;
		goto exit;
	}

exit:
	SYS_LOG_INF(" %p\n", stream);
	return stream;
}

static int _recorder_service_start(void)
{
	char *file_path = NULL;

	io_stream_t file_stream = NULL;
	int res = 0;
	media_init_param_t init_param;
	media_capture_param_t capture;

	memset(&init_param, 0, sizeof(init_param));
	memset(&capture, 0, sizeof(capture));

	init_param.capture = &capture;

#ifdef CONFIG_MUTIPLE_VOLUME_MANAGER
	p_recorder_service->disk_space_size = fs_manager_get_free_capacity(strncmp(p_recorder_service->dir, "/SD:", strlen("/SD:")) ? "/USB:" : "/SD:");
#endif
	if (p_recorder_service->disk_space_size < RECORD_DISK_FREE_SPACE_MIN) {
		SYS_LOG_WRN("less than [%d]M byte,exit app\n", RECORD_DISK_FREE_SPACE_MIN);
		bt_player_event_notify(BTPLAYER_EVENT_DISK_FULL, NULL, 0);
		return -ENOSPC;
	}
	if (p_recorder_service->disk_space_size <= RECORD_FILE_SIZE_MAX) {
		SYS_LOG_WRN("less than [%d]M byte\n", RECORD_FILE_SIZE_MAX);
		p_recorder_service->disk_space_less = 1;
	} else {
		p_recorder_service->disk_space_less = 0;
	}
	p_recorder_service->file_is_full = 0;

	file_path = _recorder_service_create_file_path();
	if (!file_path) {
		_recorder_service_set_file_count();
		goto exit;
	}

	SYS_LOG_INF("file:%s\n", file_path);
	file_stream = file_stream_create((void *)file_path);
	if (file_stream) {
		res = stream_open(file_stream, MODE_OUT);
		if (res) {
			SYS_LOG_ERR("stream open failed %d\n", res);
			stream_destroy(file_stream);
			file_stream = NULL;
			goto exit;
		}
	} else {
		SYS_LOG_ERR("stream create failed !!\n");
		goto exit;
	}
	_recorder_service_set_file_count();

    if(RECORD_MEDIA_FORMAT == WAV_TYPE) {
    	p_recorder_service->input_stream = _recorder_create_stream(INPUT_CAPTURE, AUDIO_STREAM_LOCAL_RECORD);
    }

#ifdef CONFIG_RECORDER_SRV_CACHE
	p_recorder_service->cache_stream = _recorder_srv_create_outputstream();
	stream_set_observer(p_recorder_service->cache_stream, NULL, _recorder_stream_observer_notify, STREAM_NOTIFY_WRITE);
#else
	stream_set_observer(file_stream, NULL, _recorder_stream_observer_notify, STREAM_NOTIFY_WRITE);
#endif
	init_param.type = MEDIA_SRV_TYPE_CAPTURE;
	init_param.stream_type = AUDIO_STREAM_LOCAL_RECORD;
	capture.format = RECORD_MEDIA_FORMAT;
	capture.sample_rate_input = 48;
	capture.sample_rate_output = 48;
	capture.sample_bits = 16;
	capture.channels_input = RECORD_CHANNEL;
	capture.channels_output = RECORD_CHANNEL;
	capture.bit_rate = RECORD_BITRATE * RECORD_CHANNEL;
	capture.input_stream = p_recorder_service->input_stream;
#ifdef CONFIG_RECORDER_SRV_CACHE
	capture.output_stream = p_recorder_service->cache_stream;
#else
	capture.output_stream = file_stream;
#endif
	p_recorder_service->output_stream = file_stream;

	p_recorder_service->recording = 1;
	p_recorder_service->player = media_player_open(&init_param);
	if (!p_recorder_service->player) {
		goto exit;
	}

    media_player_fade_in(p_recorder_service->player, 350);
	media_player_play(p_recorder_service->player);
	SYS_LOG_INF("ok\n");

#ifdef CONFIG_PROPERTY
	property_set("RECORD_FILE_PATH", p_recorder_service->file_path, strlen(p_recorder_service->file_path) + 1);
#endif

#ifdef CONFIG_RECORDER_SRV_CACHE
	write_abnormal = 0;
	thread_timer_init(&p_recorder_service->sync_data_timer, _recorder_sync_data_timer_handle, NULL);
	thread_timer_start(&p_recorder_service->sync_data_timer, SYNC_RECORD_DATA_PERIOD, SYNC_RECORD_DATA_PERIOD);
#endif

	return 0;
exit:
	if (p_recorder_service->input_stream) {
		stream_close(p_recorder_service->input_stream);
		stream_destroy(p_recorder_service->input_stream);
		p_recorder_service->input_stream = NULL;
	}

	if (p_recorder_service->cache_stream) {
		stream_close(p_recorder_service->cache_stream);
		stream_destroy(p_recorder_service->cache_stream);
		p_recorder_service->cache_stream = NULL;
	}

	if (p_recorder_service->output_stream) {
		stream_close(p_recorder_service->output_stream);
		stream_destroy(p_recorder_service->output_stream);
		p_recorder_service->output_stream = NULL;
		/* delete the null file */
		fs_unlink(p_recorder_service->file_path);
	}
	return -1;
}

static void _recorder_service_exit(void)
{
	if (!p_recorder_service)
		return;
	_recorder_service_stop();

	app_mem_free(p_recorder_service);
#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
	dvfs_unset_level(DVFS_LEVEL_PERFORMANCE, "recorder");
#endif
	p_recorder_service = NULL;
}

#if 0
/*0 == start时该函数不做任何事*/
int recorder_start_stop(int start)
{
	int ret = 0;

	if (!p_recorder_service && !start) {
		goto exit;
	}

	if (!p_recorder_service) {
		//start record
		ret = _recorder_service_init();
		if (ret) {
			SYS_LOG_ERR("init fail!\n");
			goto exit;
		}

		ret = _recorder_service_start();
		if (ret) {
			SYS_LOG_ERR("start failed\n");
			_recorder_service_exit();
			goto exit;
		}
		SYS_LOG_INF("start finished\n");
	} else {
		//stop record
		_recorder_service_exit();
		SYS_LOG_INF("stop finished\n");
	}
exit:
	return ret;
}
#endif
int recorder_start_stop(int start)
{
	int ret = 0;

	if (start && !p_recorder_service) 
	{
		//start record
		ret = _recorder_service_init();
		if (ret) {
			SYS_LOG_ERR("init fail!\n");
			return ret;
		}

		ret = _recorder_service_start();
		if (ret) {
			SYS_LOG_ERR("start failed\n");
			_recorder_service_exit();
			return ret;
		}
		SYS_LOG_INF("start finished\n");
	} 
	else if(!start && p_recorder_service) 
	{
		//stop record
		_recorder_service_exit();
		SYS_LOG_INF("stop finished\n");
	}
	
	return ret;
}

void recorder_service_check_disk(const char *disk)
{
	if (p_recorder_service) {
		if (strncmp(p_recorder_service->dir, disk, strlen(disk)) == 0)
			_recorder_service_stop_record();
	}
}

bool recorder_service_running(void)
{
	return p_recorder_service ? true : false;
}

