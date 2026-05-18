#ifndef BT_PLAYER_PRIVATE_H
#define BT_PLAYER_PRIVATE_H

#include <bt_player.h>
#include <wakelock.h>
#include <sys_standby.h>
#include <msg_manager.h>
#include "karaoke/karaoke.h"
#include "auracast.h"

typedef enum {
	MSG_BT_READY = MSG_SRV_MESSAGE_START,
	MSG_BT_LEAUDIO_RESTART,
	MSG_MODE_RESTART,

} btplayer_msg_t;

typedef enum
{
	BTPLAYER_CMD_MEDIA_PLAY,
	BTPLAYER_CMD_MEDIA_PAUSE,
	BTPLAYER_CMD_MEDIA_RESTART,	// for test
	BTPLAYER_CMD_MEDIA_PLAY_NEXT,
	BTPLAYER_CMD_MEDIA_PLAY_PREV,
	BTPLAYER_CMD_MEDIA_PLAY_NEXT_DIR,
	BTPLAYER_CMD_MEDIA_PLAY_PREV_DIR,
	BTPLAYER_CMD_MEDIA_SEEKFW_START,
	BTPLAYER_CMD_MEDIA_SEEKFW_STOP,
	BTPLAYER_CMD_MEDIA_SEEKBW_START,
	BTPLAYER_CMD_MEDIA_SEEKBW_STOP,
	BTPLAYER_CMD_MEDIA_SEEK_TIME,
	BTPLAYER_CMD_MEDIA_SEEK_RELATIVE_TIME,

	BTPLAYER_CMD_MEDIA_SET_PLAY_MODE,

	BTPLAYER_CMD_VOLUME_UP,
	BTPLAYER_CMD_VOLUME_DOWN,
	BTPLAYER_CMD_VOLUME_SET,
	BTPLAYER_CMD_VOLUME_SET_SYNC_BT,
	BTPLAYER_CMD_VOLUME_SET_SYNC_USB,
	BTPLAYER_CMD_MIC_VOLUME_UP,
	BTPLAYER_CMD_MIC_VOLUME_DOWN,
	BTPLAYER_CMD_MEDIA_MIC_OFF,
	BTPLAYER_CMD_MEDIA_MIC_ON,
	BTPLAYER_CMD_BMS_INIT,
	BTPLAYER_CMD_BMS_EXIT,
	BTPLAYER_CMD_TWS_BMR_SCAN,

	BTPLAYER_CMD_AURACAST_BMS_TO_BMR,
	BTPLAYER_CMD_AURACAST_BMR_TO_BMS,
	BTPLAYER_CMD_AURACAST_ENTER,
	BTPLAYER_CMD_AURACAST_EXIT,

	BTPLAYER_CMD_ACCEPT_CALL,
	BTPLAYER_CMD_REJECT_CALL,
	BTPLAYER_CMD_HANG_UP_CALL,
	BTPLAYER_CMD_DIAL_LAST_CALL,
	BTPLAYER_CMD_KEEP_CALL_RELEASE_3WAY,
	BTPLAYER_CMD_HOLD_CALL_ACTIVE_3WAY,
	BTPLAYER_CMD_HANGUP_CALL_ACTIVE_3WAY,
	BTPLAYER_CMD_SWITCH_CALL_OUT,
	BTPLAYER_CMD_STOP_VOICE_ASSIST,

	BTPLAYER_CMD_AUDIO_INPUT_SWITCH, /*only for audio testing*/
	BTPLAYER_CMD_PRE_STOP, /*for fadeout*/
	BTPLAYER_CMD_EQ_SWITCH,
	BTPLAYER_CMD_EFFECT_SWICH,
    
	BTPLAYER_CMD_REC_FILE_DEL,

	BTPLAYER_CMD_KARAOKE_TWS_MIC_TRANSMIT,

	BTPLAYER_CMD_KARAOKE_MIC_INSERT,
	BTPLAYER_CMD_KARAOKE_MIC_DRAWOUT,
	BTPLAYER_CMD_KARAOKE_GUITAR_INSERT,
	BTPLAYER_CMD_KARAOKE_GUITAR_DRAWOUT,

	BTPLAYER_CMD_USB_INSERT,
	BTPLAYER_CMD_USB_DRAWOUT,
	BTPLAYER_CMD_KARAOKE_MIC_VOL,
	BTPLAYER_CMD_KARAOKE_GUITAR_VOL,

	BTPLAYER_CMD_GSE_GUITAR_OUTVOL,
	BTPLAYER_CMD_KARAOKE_GSE_EQ,

	BTPLAYER_CMD_MSE_REVERB_DEPTH,
	BTPLAYER_CMD_MSE_REVERB_DRY_GAIN,
	BTPLAYER_CMD_MSE_REVERB_LOWFRETIME,
	BTPLAYER_CMD_MSE_REVERB_MIDFRETIME,
	BTPLAYER_CMD_MSE_REVERB_HIGHFRETIME,
	BTPLAYER_CMD_MSE_MIC_DELAY,
	BTPLAYER_CMD_MSE_ECHO_GIAN,
	BTPLAYER_CMD_MSE_MIC_OUTVOL,
	BTPLAYER_CMD_MSE_MIC_INVOL,

	BTPLAYER_CMD_MSE_MIX_VOL,
	BTPLAYER_CMD_MSE_TREBLE,
	BTPLAYER_CMD_MSE_BASS,
	BTPLAYER_CMD_MSE_EFFECT_TONE,
	BTPLAYER_CND_MSE_ECHO_DECAY,
	BTPLAYER_CMD_MSE_MIC_PRIOMODE,
	BTPLAYER_CMD_MSE_MIC_VOCAL_REMOVE,

	BTPLAYER_CMD_SET_PLAY_NUM,
	BTPLAYER_CMD_MAX,
} btplayer_cmd_e;

typedef enum{
	BTPLAYER_STATUS_UNINITED = 0,
	BTPLAYER_STATUS_INITED,
	BTPLAYER_STATUS_SHUTTING_DOWN,
}btplayer_status_e;


#define BTPLAYER_BR_MUSIC_PRIORITY     	 1
#define BTPLAYER_BR_CALL_PRIORITY 		 2
#define BTPLAYER_LINE_IN_PRIORITY 		 1
#define BTPLAYER_SDCARD_PLAYER_PRIORITY  1
#define BTPLAYER_USB_PLAYER_PRIORITY	 1
#define BTPLAYER_LE_AUDIO_PRIORITY	 	 1
#define BTPLAYER_USOUND_PRIORITY 		 1
#define BTPLAYER_RECORD_PRIORITY		 1
#define BTPLAYER_BMS_PRIORITY	 	     1
#define BTPLAYER_BMR_PRIORITY 		     1
#define BTPLAYER_SPDIF_PRIORITY 		 1

#define BTPLAYER_NONE_PRIORITY			 0


typedef struct {
	int mode;
	int priority;		/*bigger number means higher priority*/
	int (*enter)(void);
	int (*exit)(void);
	int (*msg_proc)(struct app_msg *msg);
	uint32_t (*get_state)(void);
}btplayer_mode_t;

#define BTPLAYER_MODE_DEFINE(mode_id, prio, enter_func, exit_func, msg_proc_func, get_status_func)  \
	const btplayer_mode_t __btplayer_mode_name_##mode_id  \
	__attribute__((__section__(".btplayer_mode_entry")))= {	\
	.mode = mode_id,                          	\
	.enter = enter_func,                           \
	.priority = prio,					 \
	.exit  = exit_func,                            \
	.msg_proc = msg_proc_func,                     \
	.get_state = get_status_func,                      \
	}  

typedef struct{
	int cur_mode;
	int last_mode;
	uint8_t mode_num;
	btplayer_mode_t* mode_ctx;
	os_sem player_run_sem;
	os_mutex mutex;
	uint8_t auracast_mode : 1;
	uint8_t autotest_flag : 1;
	uint8_t tws_bms_inited : 1;
	uint8_t conf_tws_role;
	uint8_t broadcast_state;
	uint8_t auracast_force_role;
	btplayer_event_callback_t event_cb;
	void *usr_arg;

	os_mutex tws_msg_mutex;
	uint8_t* tws_msg_buffer;
	os_sem 	 tws_msg_sem;
	btplayer_tws_msg_callback_t tws_msg_cb;
	
	uint8_t state_flag;
	uint8_t poweroff_flag;

	int8_t volume_flag;
	struct k_work_delayable volume_work;
}btplayer_context_t;

btplayer_context_t *btplayer_get_context(void);
enum media_type audio_codec_type_2_media_type(uint8_t coding_format);

int send_msg_to_btplayer(uint8_t type, int cmd, void *data, int len);
int send_sync_msg_to_btplayer(uint8_t type, int cmd, void *data);
int btplayer_do_mode_switch(btplayer_mode_e mode);

int btplayer_get_mode_priority(btplayer_mode_e mode);

int _bt_manager_parameters_setting_part1(void);
int _bt_manager_parameters_setting_part2(void);

int bt_event_callback(uint8_t event, uint8_t* extra, uint32_t extra_len);
int bt_le_audio_init(void);
int bt_le_audio_exit(void);

void bt_player_event_notify(btplayer_event_e event, void *param, int len);

int sys_ble_advertise_init(void);
void sys_ble_advertise_deinit(void);
void bt_manager_post_init_process(void);

int bt_enter_bqb_test_mode(uint8_t mode);
int bt_exit_bqb_test_mode(void);

int bt_enter_fcc_test_mode(void);
int bt_exit_fcc_test_mode(void);


int bt_enter_srrc_test_mode(void);
int bt_exit_srrc_test_mode(void);

void record_play_check_disk(const char *disk);
int recorder_start_stop(int start);
void recorder_service_check_disk(const char *disk);
bool recorder_service_running(void);

enum media_type audio_codec_type_2_media_type(uint8_t coding_format);


uint8_t btplayer_get_conf_tws_role(void);

/*----------------------------bt app dump data-------------------------------*/
#ifdef CONFIG_MUSIC_EXTERNAL_EFFECT
#define MAX_AUDIO_VOL_LEVEL 31
#else
#define MAX_AUDIO_VOL_LEVEL 16
#endif

#define RECORD_CHANNEL		(1)

#ifdef CONFIG_ENCODER_MP3
#define RECORD_FILE_FORMAT	".MP3"
#define RECORD_MEDIA_FORMAT MP3_TYPE
//single channel bitrate, real bitrate: RECORD_BITRATE * RECORD_CHANNEL
#define RECORD_BITRATE (128)
#else
#define RECORD_FILE_FORMAT	".WAV"
#define RECORD_MEDIA_FORMAT WAV_TYPE
#define RECORD_BITRATE (192)
#endif


void btmusic_dump_app_data(void);
void auxtws_dump_app_data(void);
void btcall_dump_app_data(void);
void lemusic_dump_app_data(void);
void le_audio_dump_app_data(void);
void soundbar_dump_app_data(void);
void broadcast_br_dump_app_data(void);
void bmr_dump_app_data(void);

int record_file_del(char *filepath, int del_from_record);


void btplayer_auracast_bms_to_bmr(void);
void btplayer_auracast_bmr_to_bms(void);


#endif
