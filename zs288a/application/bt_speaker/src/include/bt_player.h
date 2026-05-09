#ifndef BT_PLAYER_H
#define BT_PLAYER_H

#include <bt_manager.h>

typedef enum {
	BTPLAYER_EVENT_BT_READY			=0x00,
	BTPLAYER_EVENT_PAIR_START,
	BTPLAYER_EVENT_PAIR_END,
	BTPLAYER_EVENT_BT_CONNECT,
	BTPLAYER_EVENT_BT_DISCONNECT,
	BTPLAYER_EVENT_PHONE_SWITCH,

	BTPLAYER_EVENT_POWEROFF_RESULT,	
	BTPLAYER_EVENT_SWITCH_MODE,		
	BTPLAYER_EVENT_NEW_MODE_IN,

	BTPLAYER_EVENT_MEDIA_START		=0x10,
	BTPLAYER_EVENT_MEDIA_PAUSE,		
	BTPLAYER_EVENT_MEDIA_PREV,		
	BTPLAYER_EVENT_MEDIA_NEXT,		
	BTPLAYER_EVENT_MEDIA_NO_SOURCE,

	BTPLAYER_EVENT_MIC_MUTE_ON,
	BTPLAYER_EVENT_MIC_MUTE_OFF,	

	BTPLAYER_EVENT_VOLUME_MAX,
	BTPLAYER_EVENT_VOLUME_MIN,

	BTPLAYER_EVENT_CALL_INCOMING	=0x20,
	BTPLAYER_EVENT_CALL_PHONE_NUM,
	BTPLAYER_EVENT_CALL_RING_START,
	BTPLAYER_EVENT_CALL_RING_STOP,
	BTPLAYER_EVENT_CALL_3WAYIN,

	BTPLAYER_EVENT_RECORDER_ON	=0x30,
	BTPLAYER_EVENT_RECORDER_OFF,

	BTPLAYER_EVENT_UAC_DOWNLOAD_STRAT	= 0x40,
	BTPLAYER_EVENT_UAC_DOWNLOAD_STOP,
	BTPLAYER_EVENT_PLAY_TOTAL_NUM,
	BTPLAYER_EVENT_PLAY_NUM,
	BTPLAYER_EVENT_PLAY_TIME,

	BTPLAYER_EVENT_READY_TO_INIT_TOOL_APP = 0x50,

	BTPLAYER_EVENT_TWS_CONNECTED = 0x60,
	BTPLAYER_EVENT_TWS_RECONNECTED,
	BTPLAYER_EVENT_TWS_DISCONNECTED,
	BTPLAYER_EVENT_TWS_MESSAGE,
	BTPLAYER_EVENT_TWS_BMR_DISABLE,

	BTPLAYER_EVENT_DISK_FULL,
}btplayer_event_e;

typedef void (*btplayer_event_callback_t)(btplayer_event_e event, void *param, int len, void *arg);
typedef void (*btplayer_tws_msg_callback_t)(struct bt_manager_tws_report* tws_msg);


typedef enum{
    BTPLAYER_MODE_BR_MUSIC = 0,
    BTPLAYER_MODE_BR_CALL,
	
	BTPLAYER_MODE_LINE_IN,
	BTPLAYER_MODE_SPDIF,

	BTPLAYER_MODE_SDCARD_PLAYER,
	BTPLAYER_MODE_USB_PLAYER,
	BTPLAYER_MODE_NOR_PLAYER,

	BTPLAYER_MODE_LE_AUDIO,
	
	BTPLAYER_MODE_USOUND,

	BTPLAYER_MODE_UDISK,
	
	BTPLAYER_MODE_TWS_BMR,

	BTPLAYER_MODE_AURACAST_BMR,

	BTPLAYER_MODE_RECORD,

	BTPLAYER_MODE_MAX,

	BTPLAYER_MODE_IDLE,
    BTPLAYER_LAST_MODE	   = 0xfe, //0xfe
    BTPLAYER_MODE_NONE	   = 0xff, 
}btplayer_mode_e;

typedef enum {
	BTPLAYER_STATE_PLAYING = BIT(1),
	BTPLAYER_STATE_PAUSED = BIT(2),
	BTPLAYER_STATE_STOPPED = BIT(3),
	BTPLAYER_STATE_SEEKFW_START = BIT(4),
	BTPLAYER_STATE_SEEKFW_STOP = BIT(5),
	BTPLAYER_STATE_SEEKBW_START = BIT(6),
	BTPLAYER_STATE_SEEKBW_STOP = BIT(7),

	BTPLAYER_STATE_MIC_ON = BIT(8),
	BTPLAYER_STATE_MIC_OFF = BIT(9),
	BTPLAYER_STATE_REC_START = BIT(10),
	BTPLAYER_STATE_REC_STOP = BIT(11),
	BTPLAYER_STATE_LIVE_START = BIT(12),
	BTPLAYER_STATE_LIVE_STOP = BIT(13),
	
	BTPLAYER_STATE_CALL_NONE = BIT(16),
	BTPLAYER_STATE_CALL_INCOMING = BIT(17),
	BTPLAYER_STATE_CALL_OUTGOING = BIT(18),
	BTPLAYER_STATE_CALL_ONGOING = BIT(19),
	BTPLAYER_STATE_CALL_3WAYOUT = BIT(20),
	BTPLAYER_STATE_CALL_3WAYHOLD = BIT(21),
	BTPLAYER_STATE_CALL_3WAYIN = BIT(22),
	BTPLAYER_STATE_CALL_SIRI = BIT(23),

	BTPLAYER_STATE_ERROR = BIT(30),

	BTPLAYER_STATE_NONE = BIT(31),
} btplayer_state_e;

typedef enum {
	BTPLAYER_BTCALL_ACCEPT,
	BTPLAYER_BTCALL_HANG_UP,
	BTPLAYER_BTCALL_REJECT,
	BTPLAYER_BTCALL_DIAL_LAST_CALL,
	BTPLAYER_BTCALL_SWITCH_CALL_OUT,
	BTPLAYER_BTCALL_KEEP_CALL_RELEASE_3WAY,
	BTPLAYER_BTCALL_HOLD_CALL_ACTIVE_3WAY,
	BTPLAYER_BTCALL_HANGUP_CALL_ACTIVE_3WAY,
} btplayer_call_ctrl_e;

typedef enum{
	BTPLAYER_TWS_ROLE_NONE = TWS_PAWR_ROLE_NONE,
	BTPLAYER_TWS_ROLE_TEMP_PRIMARY = TWS_PAWR_ROLE_PRIMARY,
	BTPLAYER_TWS_ROLE_TEMP_SECONDARY = TWS_PAWR_ROLE_SECONDARY,
	BTPLAYER_TWS_ROLE_PRIMARY,
	BTPLAYER_TWS_ROLE_SECONDARY,
}btplayer_tws_role_e;

typedef enum{
	BTPLAYER_TWS_CTL_PAIR_START,
	BTPLAYER_TWS_CTL_PAIR_STOP,
	BTPLAYER_TWS_CTL_SCAN_START,
	BTPLAYER_TWS_CTL_CLEAR_PAIR_INFO,
	BTPLAYER_TWS_CTL_ROLE_SWITCH,
	BTPLAYER_TWS_CTL_BMS_ENTER,
	BTPLAYER_TWS_CTL_BMS_EXIT,
	BTPLAYER_TWS_CTL_BMR_ENTER,
	BTPLAYER_TWS_CTL_BMR_EXIT,
	BTPLAYER_TWS_CTL_DISCONNECT,
}btplayer_tws_control_e;



typedef enum{
	TWS_CMD_NONE,
	TWS_CMD_PRIORITY,
	TWS_CMD_MSG,
	TWS_CMD_TTS_PLAY,
	TWS_CMD_SYNC_INPUT,
	TWS_CMD_START_MIC_GUITAR_TRANSMIT,
	TWS_CMD_STOP_MIC_GUITAR_TRANSMIT,
	TWS_CMD_ROLE_SWITCH_ACK,
	TWS_CMD_EXIT_TWS,
}btplayer_tws_cmd;

typedef enum {
	BTPLAYER_LINK_NONE = BT_LINK_STATUS_NONE,
	BTPLAYER_LINK_WAIT_CONNECT = BT_LINK_STATUS_WAIT_CONNECT,
    BTPLAYER_LINK_PAIR_MODE = BT_LINK_STATUS_PAIR_MODE,   
    BTPLAYER_LINK_CONNECTED = BT_LINK_STATUS_CONNECTED,
	BTPLAYER_LINK_RECONNECT = BT_LINK_STATUS_RECONNECT,

	BTPLAYER_LINK_TWS_PAIR_SERACH = BT_LINK_STATUS_TWS_PAIR_SERACH,
	BTPLAYER_LINK_TWS_CONNECTED = BT_LINK_STATUS_TWS_CONNECTED,
}btplayer_btlink_state_e;

int btplayer_init(btplayer_event_callback_t cb, void *arg);
void btplayer_deinit(void);

int btplayer_media_close(void);
int btplayer_media_exit(void);
int btplayer_media_open(void);

void btplayer_check_disk(const char *disk);
bool btplayer_get_recoding_state(void);
int btplayer_set_mode(btplayer_mode_e mode);
int btplayer_sync_set_mode(btplayer_mode_e mode);
btplayer_mode_e btplayer_get_mode(void);
int btplayer_restart_cur_mode(void);


void btplayer_karaoke_tws_mic_state_transmit(int enable);
int btplayer_karaoke_mic_state_change(bool insert);
int btplayer_karaoke_guitar_state_change(bool insert);
int btplayer_karaoke_mic_adjust_vol(int level);
int btplayer_karaoke_set_mic_mix(int level);
int btplayer_karaoke_set_mic_trible(int level);
int btplayer_karaoke_set_mic_bass(int level);
int btplayer_karaoke_update_gse_eq(void);
int btplayer_karaoke_guitar_adjust_vol(int level);
int btplayer_karaoke_set_mic_priomode(void);
int btplayer_karaoke_set_mic_tone_coef(int coef);
int btplayer_karaoke_set_mic_vocal_remove(void);
int btplayer_recorder_ctrl(bool start);
int btplayer_record_del(void);
int btplayer_usb_ctrl(bool insert);
int btplayer_live_media_restart(void);

int btplayer_set_vol(int volume);
int btplayer_get_vol(void);
int btplayer_adjust_vol(int level);
int btplayer_set_vol_sync_bt(int volume);


void btplayer_start(void);
void btplayer_pause(void);
void btplayer_stop(void);
void btplayer_prev(void);
void btplayer_next(void);
void btplayer_seekfw_start(void);
void btplayer_seekfw_stop(void);
void btplayer_seekbw_start(void);
void btplayer_seekbw_stop(void);
btplayer_state_e btplayer_get_state(void);

void btplayer_mic_mute(bool enable);
bool btplayer_mic_is_muted(void);

void btplayer_enable_bt_pairing(bool enable);
int btplayer_get_bt_link_status(void);
void btplayer_clear_bt_pairlist(void);

bool btplayer_is_dev_connnected(void);

void btplayer_tws_control(btplayer_tws_control_e event, int arg);
int btplayer_get_tws_role(bool real_time_role);
int btplayer_tws_msg_send(uint8_t msg_cmd, uint8_t* payload, int payload_len);
int btplayer_tws_raw_data_send(uint8_t msg_cmd, uint8_t* payload, int payload_len);


typedef enum{
		BTPLAYER_AURACAST_ROLE_NONE = 0,
		BTPLAYER_AURACAST_ROLE_BMS,
		BTPLAYER_AURACAST_ROLE_BMR,
}btplayer_auracast_role_e;

int btplayer_auracast_get_role(void);

/**
 * @brief Enter Auracast with specified role
 * 
 * @param auracast_role Required Auracast behavior:
 * - BTPLAYER_AURACAST_ROLE_NONE:Act as BMS/BMR by internal automatic switching
 * - BTPLAYER_AURACAST_ROLE_BMS: Act as Auracast BMS (Audio Transmitter)
 * - BTPLAYER_AURACAST_ROLE_BMR: Act as Auracast BMR (Audio receiver)
 *
 */
void btplayer_auracast_enter(int auracast_role);
void btplayer_auracast_exit(void);

void btplayer_set_play_num(int num);

//1-DUT_TEST 2-LE_TEST 3-DUT_TEST&LE_TEST
int btplayer_enter_bqb_mode(int bqb_mode);
int btplayer_exit_bqb_mode(void);

int btplayer_enter_fcc_mode(void);
int btplayer_exit_fcc_mode(void);

int btplayer_enter_srrc_mode(void);
int btplayer_exit_srrc_mode(void);


void btplayer_btcall_ctrl(btplayer_call_ctrl_e type);

void btplayer_btcall_switch_source(void);

void btplayer_audio_input_switch(void);
void btplayer_switch_eq(void);

void btplayer_phone_switch(u16_t new_handle);

void btplayer_autotest_start(void);

void btplayer_pre_stop(void);

void karaoke_palyer_bgmusic_fade_in(void);
void karaoke_palyer_bgmusic_fade_out(void);
void karaoke_player_fade_out(void);
void karaoke_player_fade_in(void);

#endif
