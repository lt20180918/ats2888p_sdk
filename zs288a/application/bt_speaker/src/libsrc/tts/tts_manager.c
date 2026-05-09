/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file tts manager interface
 */


#define SYS_LOG_DOMAIN "TTS"
#include <os_common_api.h>
#include <audio_system.h>
#include <media_player.h>
#include <buffer_stream.h>
#include <file_stream.h>
#include <app_manager.h>
#include <app_defines.h>
#include <volume_manager.h>

#include <mem_manager.h>
#include <tts_manager.h>
#include "tts_manager_private.h"

#ifdef CONFIG_SD_FS
#include <sdfs.h>
#endif

#ifdef FADEOUT_DURATION
#undef FADEOUT_DURATION
#endif
#define FADEOUT_DURATION 10


static struct tts_manager_ctx global_tts_manager_ctx;

static const tts_config_t tts_config = {
	.tts_storage_media = TTS_STORAGE_SDFS,
};

extern io_stream_t mfile_stream_create(struct buffer_t *param);
static int _tts_manager_play_process(void);

tts_manager_ctx_t *tts_manager_get_context(void)
{
	return &global_tts_manager_ctx;
}

static io_stream_t _tts_create_stream(const uint8_t *filename, bool tele_num)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();
	io_stream_t stream = NULL;

	/*SDFS*/  /* /SD:/ */
	if(strncmp(filename, "/SD:/", strlen("/SD:/")) && strncmp(filename, "/NOR:", strlen("/NOR:")))
	{
		SYS_LOG_INF("TTS SDFS\n");
		SYS_LOG_INF("file_name: %s\n", filename);
		struct buffer_t buffer = {0};
#ifdef CONFIG_SD_FS
		if (sd_fmap(filename, (void **)&buffer.base, &buffer.length) != 0) {
            SYS_LOG_ERR("file no exist\n");
			return NULL;
		}
#endif
		buffer.cache_size = 0;
        if(tele_num) {
            stream = mfile_stream_create(&buffer);
        } else {
            stream = buffer_stream_create(&buffer);
        }
	}
	else /*SD CARD*/
	{
		SYS_LOG_INF("TTS SD CARD\n");
#ifdef CONFIG_FILE_STREAM
		stream = file_stream_create(filename);  /*现有的fstream无法实现号码播报*/
#endif
	}

	if (!stream) 
	{
		SYS_LOG_ERR("create failed\n");
		return NULL;
	}

	if (stream_open(stream, MODE_IN) != 0) 
	{
		SYS_LOG_ERR("open failed\n");
		stream_destroy(stream);
		stream = NULL;
	}

	if(stream)
		SYS_LOG_INF("tts stream %p tts_item %s tts_path %s\n", stream, filename, tts_ctx->tts_config->tts_def_path);

	return stream;
}

static void _tts_remove_current_node(struct tts_manager_ctx *tts_ctx, tts_item_t *tts_item, bool fadeout)
{
	if (!tts_item)
		return;

	tts_ctx->tts_current_item = NULL;

	if (tts_ctx->player_handle) {
        if(fadeout) {
            media_player_fade_out(tts_ctx->player_handle, FADEOUT_DURATION);
            os_sleep(FADEOUT_DURATION + 5);
        }
		
		media_player_stop(tts_ctx->player_handle);
		media_player_close(tts_ctx->player_handle);
		tts_ctx->player_handle = NULL;
	}

	if (tts_ctx->tts_stream) {
		stream_close(tts_ctx->tts_stream);
		stream_destroy(tts_ctx->tts_stream);
		tts_ctx->tts_stream = NULL;
	}

	if(tts_item->callback)
		tts_item->callback(TTS_EVENT_STOP_PLAY_TTS, &tts_item->cb_argument);
	
	if(tts_item->cb_argument){
		mem_free(tts_item->cb_argument);
		tts_item->cb_argument = NULL;
	}
	mem_free(tts_item);
	
	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);
	
	if(tts_ctx->tts_item_num != 0 && !tts_ctx->tts_manager_locked)
		_tts_manager_play_process();
	
	os_mutex_unlock(&tts_ctx->tts_mutex);
}

static void _tts_manager_play_event_notify(uint32_t event, void *data, uint32_t len, void *user_data)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	SYS_LOG_DBG("event %d , data %p , len %d\n", event, data, len);

	switch (event) {
	case PLAYBACK_EVENT_STOP_COMPLETE:
		SYS_LOG_INF("tts %s play finished\n", tts_ctx->tts_current_item->tts_file_name);
		os_delayed_work_submit(&tts_ctx->stop_work, OS_NO_WAIT);
		break;
	}
}

static int _tts_start_play(tts_item_t *tts_item, const char *file_name)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();
	int ret = 0;
    media_playback_param_t playback;
	media_init_param_t init_param;

	memset(&init_param, 0, sizeof(media_init_param_t));
    memset(&playback, 0, sizeof(playback));
    init_param.playback = &playback;

    tts_ctx->tts_current_item = tts_item;
    tts_ctx->tts_stream = _tts_create_stream(file_name, tts_item->is_num_string);
	if (!tts_ctx->tts_stream) {
        ret = -EEXIST;
        goto ERROUT;
	}

    if(strstr(file_name, ".act")) {
        playback.format = ACT_TYPE;
    } else {
        playback.format = MP3_MCU_TYPE;
    }

    init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AUDIO_STREAM_TTS;
	init_param.event_notify_handle = _tts_manager_play_event_notify;
    init_param.support_tws = (tts_item->bt_clk_sync_time == UINT64_MAX) ? 0:1;
	playback.sample_rate = 48;
    playback.sample_bits = 16;
    playback.channels = 1;
	playback.input_stream = tts_ctx->tts_stream;
	playback.output_stream = NULL;

	tts_ctx->player_handle = media_player_open(&init_param);
	if (!tts_ctx->player_handle) {
		_tts_remove_current_node(tts_ctx, tts_item, false);
        ret = -1;
		goto exit;
	}

    if(init_param.support_tws) {
        media_player_set_sync_play_time(tts_ctx->player_handle, tts_item->bt_clk_sync_time);
    }

	media_player_play(tts_ctx->player_handle);

exit:
	return ret;

ERROUT:
    _tts_remove_current_node(tts_ctx, tts_item, false);
    SYS_LOG_ERR("TTS play error\n");
    return ret;
}

static int _tts_manager_play_process(void)
{
	sys_snode_t *head = NULL;
	tts_item_t *tts_item = NULL;
	char tele_name[14] = {0};
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();
    int res = 0;

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);
	if (sys_slist_is_empty(&tts_ctx->tts_list)) {
        res = -ENOENT;
		goto exit;
	}

	SYS_LOG_INF("tts_current_item %p, locked: %d\n", tts_ctx->tts_current_item, tts_ctx->tts_manager_locked);
	if (tts_ctx->tts_current_item || tts_ctx->tts_manager_locked) {  /*有tts正在播放，或tts被锁定*/
        res = -ENOLCK;
		goto exit;
	}

	head  = sys_slist_peek_head(&tts_ctx->tts_list);	/*从list中取出头结点*/
	tts_item = CONTAINER_OF(head, tts_item_t, node);
	sys_slist_find_and_remove(&tts_ctx->tts_list, head);
	tts_ctx->tts_item_num--;

	if(tts_item->callback)
		tts_item->callback(TTS_EVENT_START_PLAY_TTS, &tts_item->cb_argument);
	
    if(tts_item->is_num_string) {	/*播报手机号*/
		sprintf(tele_name, tts_item->pattern, tts_item->tts_file_name[tts_item->tele_num_index++]);
		SYS_LOG_INF("is_num_string: %d, pattern: %s, file_name: %s\n",tts_item->is_num_string, tts_item->pattern, tele_name);
    	_tts_start_play(tts_item, tele_name);
    } else {
		SYS_LOG_INF("is_num_string: %d, file_name: %s\n",tts_item->is_num_string, tts_item->tts_file_name);
        _tts_start_play(tts_item, tts_item->tts_file_name);
    }

exit:
	os_mutex_unlock(&tts_ctx->tts_mutex);
    return res;
}

static void _tts_manager_stop_work(os_work *work)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	_tts_remove_current_node(tts_ctx, tts_ctx->tts_current_item, false);

	os_mutex_unlock(&tts_ctx->tts_mutex);
}

static tts_item_t *_tts_create_item(const uint8_t *tts_name, bool is_num_string, uint64_t sync_time, char *pattern, tts_player_callback cb, void *cb_arg)
{
	tts_item_t *item;
    int size;

    size = sizeof(tts_item_t) + strlen(tts_name) + 1 + (pattern ? (strlen(pattern) + 1) : 0);
    item = mem_malloc(size);
	if (!item) {
		goto exit;
	}

	memset(item, 0, size);
    item->bt_clk_sync_time = sync_time;
	item->is_num_string = is_num_string;
	item->callback = cb;
	item->cb_argument = cb_arg;
	strcpy(item->tts_file_name, tts_name);

    if(pattern) {
        item->pattern = (char*)item + sizeof(tts_item_t) + strlen(tts_name) + 1;
        strcpy(item->pattern, pattern);
		SYS_LOG_INF("name: %s\n", item->tts_file_name);
		SYS_LOG_INF("pattern: %s, item->pattern: %s\n",pattern, item->pattern);
		SYS_LOG_INF("tts_item addr: %p, item->pattern addr: %p, item->file_name addr: %p\n", item, item->pattern, item->tts_file_name);
    }

exit:
	return item;
}

static void _tts_manager_wait_finished(bool clean_all)
{
	int try_cnt = 10000;
	tts_item_t *temp, *tts_item;
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	/**avoid tts wait finished death loop*/
	while (tts_ctx->tts_current_item && --try_cnt > 0) {    //tts_current_item
		os_sleep(4);
	}

	if (try_cnt == 0) {
		SYS_LOG_WRN("timeout\n");
	}

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	if (!sys_slist_is_empty(&tts_ctx->tts_list) && clean_all) {
		SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&tts_ctx->tts_list, tts_item, temp, node) {
			if (tts_item) {
				sys_slist_find_and_remove(&tts_ctx->tts_list, &tts_item->node);
				if(tts_item->cb_argument)
					mem_free(tts_item->cb_argument);
				mem_free(tts_item);
			}
		}
		tts_ctx->tts_item_num = 0;
	}
	os_mutex_unlock(&tts_ctx->tts_mutex);
}

static int _tts_manager_register_tts_config(const tts_config_t *config)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	tts_ctx->tts_config = config;

	os_mutex_unlock(&tts_ctx->tts_mutex);

	return 0;
}

static void _tip_manager_stop(struct tts_manager_ctx *tts_ctx, bool fadeout)
{
    
	if (tts_ctx->tip_player_handle) {
        if(fadeout) {
            media_player_fade_out(tts_ctx->tip_player_handle, FADEOUT_DURATION);
            os_sleep(FADEOUT_DURATION + 5);
        }
		
		media_player_stop(tts_ctx->tip_player_handle);
		media_player_close(tts_ctx->tip_player_handle);
		tts_ctx->tip_player_handle = NULL;
	}

	if (tts_ctx->tip_stream) {
		stream_close(tts_ctx->tip_stream);
		stream_destroy(tts_ctx->tip_stream);
		tts_ctx->tip_stream = NULL;
	}

	if(tts_ctx->tip_callback){
		tts_ctx->tip_callback(TTS_EVENT_STOP_PLAY_TIP, &tts_ctx->tip_cb_argument);
		tts_ctx->tip_callback = NULL;
	}
	if(tts_ctx->tip_cb_argument){
		mem_free(tts_ctx->tip_cb_argument);
		tts_ctx->tip_cb_argument = NULL;
	}

	tts_ctx->tip_file_name[0] = 0;
}

static void _tip_manager_stop_work(os_work *work)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tip_mutex, OS_FOREVER);

    if(tts_ctx->tip_seq_stopped == tts_ctx->tip_seq)  //tip_seq_stopped由media播放完之后调用注册的回调进行更新
    {
        SYS_LOG_INF("tip stopped, tip_seq: %u, name: %s\n", tts_ctx->tip_seq, tts_ctx->tip_file_name);
    	_tip_manager_stop(tts_ctx, false);
    }
    else
    {
        SYS_LOG_INF("no cur tip stopped, tip_seq_stopped: %u, tip_seq:  %u\n", tts_ctx->tip_seq_stopped, tts_ctx->tip_seq);
    }
	os_mutex_unlock(&tts_ctx->tip_mutex);
}

static void _tip_manager_play_event_notify(uint32_t event, void *data, uint32_t len, void *user_data)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	switch (event) {
	case PLAYBACK_EVENT_STOP_COMPLETE:
        tts_ctx->tip_seq_stopped = (uint32_t)user_data;
        SYS_LOG_INF("tip_seq_stopped: %u\n", tts_ctx->tip_seq_stopped);

		os_delayed_work_submit(&tts_ctx->tip_stop_work, OS_NO_WAIT);
		
		break;
	}
}

int tip_player_stop(void)
{
    tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tip_mutex, OS_FOREVER);

	_tip_manager_stop(tts_ctx, true);

	os_mutex_unlock(&tts_ctx->tip_mutex);
    return 0;
}

int tip_player_play(uint8_t *tip_name, tts_player_callback callback, void *cb_arg, uint64_t sync_time)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();
	int ret = 0;
    media_playback_param_t playback;
	media_init_param_t init_param;

    tip_player_stop();	//停止可能没播完的tip

    os_mutex_lock(&tts_ctx->tip_mutex, OS_FOREVER);  
    if(strlen(tip_name) > 12){
        SYS_LOG_INF("tip name too long: %s\n", tip_name);
        ret = -1;
        goto exit;
    }

	if(callback){
		callback(TTS_EVENT_START_PLAY_TIP, &cb_arg);
		tts_ctx->tip_callback = callback;
		tts_ctx->tip_cb_argument = cb_arg;
	}

	tts_ctx->tip_stream = _tts_create_stream(tip_name, false);	//create fstream
	if (!tts_ctx->tip_stream) {
        ret = -1;
		goto exit;
	}

    tts_ctx->tip_seq++;    		//1~15
    if(tts_ctx->tip_seq == 0)
        tts_ctx->tip_seq = 1;
	
    strcpy(tts_ctx->tip_file_name, tip_name);

	memset(&init_param, 0, sizeof(media_init_param_t));
    memset(&playback, 0, sizeof(playback));
    init_param.playback = &playback;

    if(strstr(tip_name, ".act")) {	
        playback.format = ACT_TYPE;
        playback.sample_rate = 48;
    } else {
        playback.format = PCM_MCU_TYPE;
        playback.sample_rate = 48;
    }

	init_param.type = MEDIA_SRV_TYPE_PLAYBACK;
	init_param.stream_type = AUDIO_STREAM_TIP;
	init_param.event_notify_handle = _tip_manager_play_event_notify;
	uint32_t tmp_tip_seq = tts_ctx->tip_seq;
    init_param.user_data = (void*)tmp_tip_seq;
    init_param.support_tws = (sync_time == UINT64_MAX) ? 0:1;
    playback.sample_bits = 16;
    playback.channels = 1;
	playback.input_stream = tts_ctx->tip_stream;
	playback.output_stream = NULL;

	tts_ctx->tip_player_handle = media_player_open(&init_param);
	if (!tts_ctx->tip_player_handle) {
        ret = -1;
		_tip_manager_stop(tts_ctx, false);
		goto exit;
	}

    if(init_param.support_tws) {
        media_player_set_sync_play_time(tts_ctx->tip_player_handle, sync_time);		/*set sync play time*/
    }

	media_player_play(tts_ctx->tip_player_handle);

exit:
    os_mutex_unlock(&tts_ctx->tip_mutex);
	return ret;
}

static int _tts_manager_play_with_time(const uint8_t *tts_name, bool is_num_string, uint64_t sync_time, char *pattern, tts_player_callback callback, void *cb_arg)
{
	int res = 0;
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();
	tts_item_t *item = NULL;

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	if (tts_ctx->tts_manager_locked > 0) {
		SYS_LOG_INF("tts manager locked: %d\n",tts_ctx->tts_manager_locked);
		res = -ENOLCK;
		goto exit;
	}

	if (tts_ctx->tts_item_num >= 3) {	
		sys_snode_t *head = sys_slist_peek_head(&tts_ctx->tts_list);
		item = CONTAINER_OF(head, tts_item_t, node);
		sys_slist_find_and_remove(&tts_ctx->tts_list, head);
		tts_ctx->tts_item_num--;
		SYS_LOG_ERR("drop: tts  %s\n", &item->tts_file_name[0]);
		if(item->cb_argument)
			mem_free(item->cb_argument);
		mem_free(item);
	}

	item = _tts_create_item(tts_name, is_num_string, sync_time, pattern, callback, cb_arg);
	if (!item) {
		SYS_LOG_INF("tts_item create failed\n");
		res = -ENOMEM;
		goto exit;
	}

	sys_slist_append(&tts_ctx->tts_list, (sys_snode_t *)item);
	tts_ctx->tts_item_num++;

exit:	
    if((res == 0) && !tts_ctx->tts_current_item && 1 == tts_ctx->tts_item_num) {		
        res = _tts_manager_play_process();
    }
	os_mutex_unlock(&tts_ctx->tts_mutex);
	
	return res;
}

static int _tts_manager_stop(void)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();
	tts_item_t *tts_item;

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	if (!tts_ctx->tts_current_item)
		goto exit;

	tts_item = tts_ctx->tts_current_item;

	_tts_remove_current_node(tts_ctx, tts_item, true);
	
exit:
	os_mutex_unlock(&tts_ctx->tts_mutex);

	return 0;
}

int tts_player_set_volume(int volume)
{
	int stream_type = AUDIO_STREAM_TTS;

	return system_volume_set(stream_type, volume, false);
}

int tip_player_set_volume(int volume)
{
	int stream_type = AUDIO_STREAM_TIP;

	return system_volume_set(stream_type, volume, false);
}

int tts_player_is_playing(void)
{
	tts_manager_ctx_t* tts_manager_context = tts_manager_get_context();

	if(tts_manager_context->tts_current_item || (0 != tts_manager_context->tts_item_num))
		return true;

	return false;
}

int tts_player_play(const uint8_t *file_name, tts_player_callback callback, void *cb_arg, uint64_t sync_time, bool is_num_string)
{
	if(is_num_string)
		return _tts_manager_play_with_time(file_name, is_num_string, sync_time, "%c.mp3", callback, cb_arg);
	else
	    return _tts_manager_play_with_time(file_name, is_num_string, sync_time, NULL, callback, cb_arg);
}

void tts_player_stop(void)
{
	tts_manager_ctx_t* tts_manager_context = tts_manager_get_context();
	tts_item_t *temp, *tts_item;

	os_mutex_lock(&tts_manager_context->tts_mutex, OS_FOREVER);

	if (!sys_slist_is_empty(&tts_manager_context->tts_list)) 
	{
		SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&tts_manager_context->tts_list, tts_item, temp, node) {
			if (tts_item) {
				sys_slist_find_and_remove(&tts_manager_context->tts_list, &tts_item->node);
				if(tts_item->cb_argument)
					mem_free(tts_item->cb_argument);
				mem_free(tts_item);
			}
		}
		tts_manager_context->tts_item_num = 0;
	}
	os_mutex_unlock(&tts_manager_context->tts_mutex);

	_tts_manager_stop();	
}

void tts_manager_unlock(void)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	if(tts_ctx->tts_manager_locked > 0)
	{
		tts_ctx->tts_manager_locked--;
	}
	SYS_LOG_INF("%d\n",tts_ctx->tts_manager_locked);
	os_mutex_unlock(&tts_ctx->tts_mutex);
}

void tts_manager_lock(void)
{
	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	tts_ctx->tts_manager_locked++;
	SYS_LOG_INF("%d\n",tts_ctx->tts_manager_locked);
	os_mutex_unlock(&tts_ctx->tts_mutex);

	_tts_manager_wait_finished(true);
}

bool tts_manager_is_locked(void)
{
	bool result = false;

	tts_manager_ctx_t *tts_ctx = tts_manager_get_context();

	os_mutex_lock(&tts_ctx->tts_mutex, OS_FOREVER);

	result = (tts_ctx->tts_manager_locked > 0);

	SYS_LOG_INF("%d\n",tts_ctx->tts_manager_locked);

	os_mutex_unlock(&tts_ctx->tts_mutex);

	return result;
}

int tts_manager_init(const tts_config_t *config)
{
	memset(&global_tts_manager_ctx, 0, sizeof(struct tts_manager_ctx));

	sys_slist_init(&global_tts_manager_ctx.tts_list);

	os_mutex_init(&global_tts_manager_ctx.tts_mutex);

    os_mutex_init(&global_tts_manager_ctx.tip_mutex);
	
	os_delayed_work_init(&global_tts_manager_ctx.stop_work, _tts_manager_stop_work);

    os_delayed_work_init(&global_tts_manager_ctx.tip_stop_work, _tip_manager_stop_work);

	if(!config)
		_tts_manager_register_tts_config(&tts_config);
	else
		_tts_manager_register_tts_config(config);
	
	return 0;
}

int tts_manager_deinit(void)
{
	_tts_manager_wait_finished(true);

	os_delayed_work_cancel(&global_tts_manager_ctx.stop_work);

    os_delayed_work_cancel(&global_tts_manager_ctx.tip_stop_work);

	return 0;
}

