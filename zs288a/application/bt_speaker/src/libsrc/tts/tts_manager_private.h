#ifndef __TTS_MANAGER_PRIVATE_H__
#define __TTS_MANAGER_PRIVATE_H__

typedef struct tts_item{
	sys_snode_t node;  				/*slist node*/
    uint64_t bt_clk_sync_time;    	/*bluetooth clock, to sync play*/   
	tts_player_callback callback;
	void *cb_argument;
    char *pattern;
	bool is_num_string;
    uint8_t tele_num_index;
	char tts_file_name[0];
} tts_item_t;

typedef struct tts_manager_ctx {
	const tts_config_t *tts_config;
	sys_slist_t tts_list;
	tts_item_t *tts_current_item;
	os_mutex tts_mutex;
	uint16_t tts_manager_locked:8;
	uint16_t tts_item_num:8;		/*tts num remainning in the slist*/ /*max 2*/
	void *player_handle;
	io_stream_t tts_stream;
	os_work_delayable stop_work;

    uint16_t tip_seq:4;				//当前tip序号
    uint16_t tip_seq_stopped:4;		//当前需要停止的tip
    uint16_t tip_reserved:8;
	tts_player_callback tip_callback;
	void *tip_cb_argument;
    void *tip_player_handle;		//media_player_t*   tip使用media_player播放
    io_stream_t tip_stream;
    char tip_file_name[13];			//.pcm file
    os_work_delayable tip_stop_work;
    os_mutex tip_mutex;
}tts_manager_ctx_t;

tts_manager_ctx_t *tts_manager_get_context(void);


#endif