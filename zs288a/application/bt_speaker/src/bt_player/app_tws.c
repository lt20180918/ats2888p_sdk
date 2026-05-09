#include <msg_manager.h>
#include <app_defines.h>
#include <bt_manager.h>
#include "audio_system.h"
#include "bt_player_private.h"
#include <volume_manager.h>
#include <drivers/input/input_dev.h>
#include <input_keypad.h>

#include "app_tws.h"


#define INVALID_VOL 0xFF
static uint16_t g_remote_version = BT_PAWR_VERSION_INVALID;
static uint8_t effect_type = 0;
static uint8_t volume = 0;
static uint8_t notify_tws_connected = 0;
static uint8_t send_seq_number = 1;
static uint8_t recv_seq_number = 0;
static uint8_t mic_effect = 0;


static int app_tws_sequence_reset(void)
{
	send_seq_number = 1;
	recv_seq_number = 0;
	
	return 0;
}

void app_tws_set_effect_type(uint8_t type)
{
	effect_type = type;
	SYS_LOG_INF("effect_type:%d\n", effect_type);
}

uint8_t app_tws_get_effect_type(void)
{
	return effect_type;
}

void app_tws_set_mic_effect(uint8_t type, bool enable)
{
	if (enable) {
		mic_effect |= 1 << type;
	}else{
		mic_effect &= ~(1 << type);
	}
//	SYS_LOG_INF("mic_effect:0x%x\n", mic_effect);
}


uint16_t app_tws_get_local_tws_ver(void)
{
	uint16_t ver;

	ver = TWS_VER_BIS;
	
	return ver;
}

static uint16_t app_tws_get_compatible_ver(void)
{
	uint16_t ver, l_ver, r_ver;

 	r_ver = g_remote_version;
	l_ver = app_tws_get_local_tws_ver();

	SYS_LOG_INF("r_ver 0x%x, l_ver 0x%x", r_ver, l_ver);

	if (BT_PAWR_VERSION_INVALID == r_ver) {
		SYS_LOG_INF("invalid remote ver=0x%x.", r_ver);
		ver = BT_PAWR_VERSION_INVALID;
	} else {
		if (l_ver <= r_ver) {
			ver = l_ver;
		} else {
			ver = r_ver;
		}
	}

	return ver;
}


int app_tws_pawr_init(void)
{
	uint16_t ver;
	uint8_t ver_data[6];

	notify_tws_connected = 0;

	ver = app_tws_get_local_tws_ver();
	SYS_LOG_INF("ver 0x%x", ver);

	//UUID
	ver_data[0] = SERIVCE_UUID & 0xFF;
	ver_data[1] = SERIVCE_UUID >> 8;
	//version, Notice: Do not modify
	ver_data[2] = 1 + 2;
	ver_data[3] = PAWR_DT_TWS_VERSION;
	ver_data[4] = ver & 0xFF ; // minor version
	ver_data[5] = ver >> 8; // major version

	return bt_manager_tws_pawr_init(ver_data, 6);
}


int app_tws_pawr_deinit(void)
{
	return 0;
}

int app_tws_pawr_send_dt_cmd(uint8_t cmd)
{
	uint8_t offset = 0;
	uint8_t buf[16];

	LOG_INF("SEND[dt_cmd seq: 0x%x, cmd: 0x%x]\n", send_seq_number, cmd);

	//uuid
	buf[offset++] = SERIVCE_UUID & 0xFF;
	buf[offset++] = SERIVCE_UUID >> 8;

	//cmd
	buf[offset++] = 3;
	buf[offset++] = PAWR_DT_CMD;
	buf[offset++] = send_seq_number++;
	buf[offset++] = cmd;

	return bt_manager_tws_pawr_send_raw_data(buf, offset);
}

static int app_tws_pawr_send_dt_tws_version(uint16_t ver)
{
	uint8_t ver_data[6];

	SYS_LOG_INF("ver 0x%x", ver);

	//UUID
	ver_data[0] = SERIVCE_UUID & 0xFF;
	ver_data[1] = SERIVCE_UUID >> 8;
	//version
	ver_data[2] = 1 + 2;
	ver_data[3] = PAWR_DT_TWS_VERSION;
	ver_data[4] = ver & 0xFF ; // minor version
	ver_data[5] = ver >> 8; // major version

	return bt_manager_tws_pawr_send_raw_data(ver_data,6);
}

int app_tws_pawr_send_dt_media_version(uint16_t ver)
{
	uint8_t ver_data[6];

	SYS_LOG_INF("media ver 0x%x", ver);

	//UUID
	ver_data[0] = SERIVCE_UUID & 0xFF;
	ver_data[1] = SERIVCE_UUID >> 8;
	//version
	ver_data[2] = 1 + 2;
	ver_data[3] = PAWR_DT_MEDIA_VERSION;
	ver_data[4] = ver & 0xFF ; // minor version
	ver_data[5] = ver >> 8; // major version
	return bt_manager_tws_pawr_send_raw_data(ver_data,6);	
}



int app_tws_pawr_send_dt_cmd_reply(uint8_t cmd, uint8_t reply)
{
	uint8_t buf[10];
	uint8_t offset = 0;

	LOG_INF("SEND[cmd_reply seq: 0x%x, cmd_id: 0x%x, reply:%d]\n", send_seq_number, cmd, reply);

	//UUID
	buf[offset++] = SERIVCE_UUID & 0xFF;
	buf[offset++] = SERIVCE_UUID >> 8;

	//cmd reply
	buf[offset++] = 4;
	buf[offset++] = PAWR_DT_CMD_REPLY;
	buf[offset++] = send_seq_number++;
	buf[offset++] = cmd;
	buf[offset++] = reply;

	return bt_manager_tws_pawr_send_raw_data(buf, offset);
}

int app_tws_pawr_send_dt_key_event(uint32_t key_event)
{
	uint8_t buf[10];
	uint8_t offset = 0;

	LOG_INF("SEND[key_event seq: 0x%x, key: 0x%x]\n", send_seq_number, key_event);

	//UUID
	buf[offset++] = SERIVCE_UUID & 0xFF;
	buf[offset++] = SERIVCE_UUID >> 8;

	//key envent
	buf[offset++] = 6;
	buf[offset++] = PAWR_DT_KEY;
	buf[offset++] = send_seq_number++;
	buf[offset++] = key_event&0xFF;
	buf[offset++] = (key_event>>8)&0xFF;
	buf[offset++] = (key_event>>16)&0xFF;
	buf[offset++] = (key_event>>24)&0xFF;

	return bt_manager_tws_pawr_send_raw_data(buf, offset);
}


//BMR sends volume in response of PAWR
int app_tws_pawr_send_volume(uint8_t vol100)
{
	uint8_t buf[16];
	uint8_t offset = 0;

	SYS_LOG_INF("vol %d effect_type:%d", vol100, effect_type);

	//UUID
	buf[offset++] = SERIVCE_UUID & 0xFF;
	buf[offset++] = SERIVCE_UUID >> 8;

	if (vol100 != INVALID_VOL) {
		//volume
		buf[offset++] = 2;
		buf[offset++] = PAWR_DT_VOLUME;
		buf[offset++] = vol100;
	}

	//effect type
	buf[offset++] = 2;
	buf[offset++] = PAWR_DT_EFFECT_TYPE;
	buf[offset++] = effect_type;

	return bt_manager_tws_pawr_send_raw_data(buf, offset);
}

int app_tws_pawr_send_mic_effect(void)
{
	uint8_t buf[16];
	uint8_t offset = 0;

	SYS_LOG_INF("mic_effect 0x%x", mic_effect);

	//UUID
	buf[offset++] = SERIVCE_UUID & 0xFF;
	buf[offset++] = SERIVCE_UUID >> 8;
	//mic_effect
	buf[offset++] = 3;
	buf[offset++] = PAWR_DT_MIC_EFFECT;
	buf[offset++] = send_seq_number++;
	buf[offset++] = mic_effect;

	return bt_manager_tws_pawr_send_raw_data(buf, offset);
}

int app_tws_pawr_connected(void)
{
	int role = bt_manager_tws_pawr_get_role();
	uint16_t ver;
	ver = app_tws_get_compatible_ver();

	SYS_LOG_INF("role:%d", role);

	if (role == TWS_PAWR_ROLE_SECONDARY){
		app_tws_pawr_send_dt_tws_version(app_tws_get_local_tws_ver());
	}else{
		app_tws_pawr_send_dt_tws_version(ver);
//		send_msg_to_btplayer(MSG_BT_EVENT, BT_TWS_CONNECTED, NULL, 0);
		bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
		notify_tws_connected = 1;
		//ver = media_player_get_version();
		//app_tws_pawr_send_dt_media_version(ver);
	}

	if (BT_PAWR_VERSION_002 == ver) {
		// trasmit
		SYS_LOG_INF("version support.");
	}else{
		SYS_LOG_INF("version unsupport.");
	}

	return 0;
}

int app_tws_pawr_disconnected(void)
{
	app_tws_sequence_reset();

	if (notify_tws_connected){
		notify_tws_connected = 0;
//		send_msg_to_btplayer(MSG_BT_EVENT, BT_TWS_DISCONNECTED, NULL, 0);
		bt_player_event_notify(BTPLAYER_EVENT_TWS_DISCONNECTED, NULL, 0);
	}
	return 0;
}

int app_tws_pawr_report_process(struct bt_manager_tws_report* tws_event)
{
	return 0;
}

static void app_tws_pawr_handle_cmd_reply(uint8_t cmd, uint8_t seq, uint8_t reply)
{
	if(seq != recv_seq_number) {
		LOG_INF("RECV[cmd_reply seq: 0x%x, cmd_id: 0x%x, reply:%d]\n", seq, cmd, reply);	
		recv_seq_number = seq;
		if (reply == 0) {
			// cmd is not done by remote tws
		} else if (reply == 1) {
			if(cmd == PAWR_CMD_ENTER_SNOOP_TWS) {
				//app_tws_send_app_mode_switch_msg(APP_TWS_MODE_SNOOP, APP_TWS_ROLE_PRIMARY);
			} else if(cmd == PAWR_CMD_EXIT_TWS) {
				bt_manager_tws_pawr_disconnect();			
				//app_tws_send_app_mode_switch_msg(APP_TWS_MODE_NONE, APP_TWS_ROLE_PRIMARY);
			}
		} else {
			// reserved
		}
	}
}

static void app_tws_pawr_handle_key(uint8_t seq, uint32_t key)
{
	struct app_msg msg = {0};

	if (recv_seq_number != seq) {
		LOG_INF("RECV[handle_key seq: 0x%x, key: 0x%x]\n", seq, key);
		recv_seq_number = seq;
		msg.type = MSG_INPUT_EVENT;
		//msg.cmd = INPUT_EVENT_KEY;
		msg.value = key;
		send_async_msg("main", &msg);

		SYS_LOG_INF("convert 283L tws key input\n");
		#if 0
		uint8_t msg_type = MSG_INPUT_EVENT;
		uint8_t msg_cmd = INPUT_EVENT_KEY;			
		uint16_t key_code = KEY_POWER;				/*#todo*/
		uint32_t key_type = KEY_TYPE_LONG_DOWN;		/*#todo*/
		uint32_t key_value = key_type | key_code;

		bt_manager_tws_report tws_msg = {0};
		tws_msg.cmd_id = TWS_CMD_SYNC_INPUT;
		memcpy(tws_msg.cmd_data, msg_type, sizeof(msg_type));
		memcpy(tws_msg.cmd_data+sizeof(msg_type), msg_cmd, sizeof(msg_cmd));
		memcpy(tws_msg.cmd_data + sizeof(msg_type) + sizeof(msg_cmd), key_value, sizeof(key_value));
		
		bt_player_event_notify(BTPLAYER_EVENT_TWS_MESSAGE, (void*)&tws_msg, sizeof(bt_manager_tws_report));
		#endif 
	}
}

static void app_tws_pawr_handle_cmd(uint8_t seq, uint8_t cmd)
{
	uint8_t reply = 0;

	if(seq != recv_seq_number) {
		LOG_INF("RECV[handle_cmd seq: 0x%x, cmd_id: 0x%x]\n", seq, cmd);
		recv_seq_number = seq;

		switch (cmd) {
		case PAWR_CMD_ENTER_SNOOP_TWS:
			//app_tws_send_app_mode_switch_msg(APP_TWS_MODE_SNOOP, APP_TWS_ROLE_SECONDARY);
			reply = 1;
			break;
		case PAWR_CMD_ENTER_BIS_TWS:
			//app_tws_send_app_mode_switch_msg(APP_TWS_MODE_BIS, APP_TWS_ROLE_SECONDARY);
			reply = 1;
			break;
		case PAWR_CMD_EXIT_TWS:
			//app_tws_send_app_mode_switch_msg(APP_TWS_MODE_NONE, APP_TWS_ROLE_SECONDARY);
			bt_manager_tws_pawr_disconnect();
			reply = 1;
			break;
		case PAWR_CMD_POWER_OFF:
		{
			//sys_event_notify(SYS_EVENT_POWER_OFF);
			SYS_LOG_INF("convert 283L tws power off msg\n");
		#if 0
			uint8_t msg_type = MSG_INPUT_EVENT;
			uint8_t msg_cmd = 0; //INPUT_EVENT_KEY			
			uint16_t key_code = KEY_POWER;
			uint32_t key_type = KEY_TYPE_LONG_DOWN;
			uint32_t key_value = key_type | key_code;

			struct bt_manager_tws_report tws_msg = {0};
			tws_msg.cmd_id = TWS_CMD_SYNC_INPUT;
			memcpy(tws_msg.cmd_data, &msg_type, sizeof(msg_type));
			memcpy(tws_msg.cmd_data+sizeof(msg_type), &msg_cmd, sizeof(msg_cmd));
			memcpy(tws_msg.cmd_data + sizeof(msg_type) + sizeof(msg_cmd), &key_value, sizeof(key_value));
			
			bt_player_event_notify(BTPLAYER_EVENT_TWS_MESSAGE, (void*)&tws_msg, sizeof(tws_msg));
		#endif
			reply = 1;
			break;
		}
		case PAWR_CMD_STOP_BIS_ADV:
			bt_manager_bms_stop_adv(0);
			reply = 1;
			break;			
		default:
			
			break;
		}

		if(reply) {
			app_tws_pawr_send_dt_cmd_reply(cmd, reply);
		}
	}
}

static void _pawr_handle_ext_cmd(uint8_t* buf)
{	
	ext_cmd_payload_t *msg_ext_cmd = (ext_cmd_payload_t*)buf;
	uint8_t seq = msg_ext_cmd->seq_num;
	if(seq == recv_seq_number)
		return;

	SYS_LOG_INF("tws_ext_cmd received\n");
	recv_seq_number = seq;

	{
	/*debug*/
		LOG_INF("RECV[ext_cmd seq: 0x%x, cmd_id: 0x%x cmd_len: 0x%x]\n", msg_ext_cmd->seq_num, msg_ext_cmd->cmd_id, msg_ext_cmd->cmd_len);
		printk("cmd_payload: ");
		for(int i = 0; i < msg_ext_cmd->cmd_len; i++) {
			printk("0x%x ", msg_ext_cmd->cmd_data[i]);
		}
		printk("\n");
	}
	//input msg
	if ((msg_ext_cmd->cmd_id == TWS_CMD_SYNC_INPUT)) {
		if(msg_manager_get_free_msg_num() < 10) {
			SYS_LOG_INF("no enough free msg, drop input msg\n");
			return;
		}
	}
	/*argument len equals to payload_len + cmd_id + cmd_len*/
	bt_player_event_notify(BTPLAYER_EVENT_TWS_MESSAGE, (void*)&(msg_ext_cmd->cmd_id), 2 + msg_ext_cmd->cmd_len);
}

int app_tws_pawr_raw_data_receive_process(uint8_t* buf, uint8_t len)
{
	uint8_t cmd_length = 0;
	uint8_t cmd_type = 0;
	uint8_t sync_vol;
	uint16_t offset = 0;
	uint16_t ver;
	int role = bt_manager_tws_pawr_get_role();

	if (((buf[offset]) | (buf[offset+1] << 8)) != SERIVCE_UUID) {
		SYS_LOG_INF("Unknow data service.");
		return -1;
	}

	offset+=2;
	while (offset < len)
	{
		cmd_length = buf[offset++];
		cmd_type = buf[offset++];
		if(cmd_length < 1 || cmd_length > 33) {
			SYS_LOG_INF("invalid length: %d", cmd_length);
			break;
		}
//		SYS_LOG_INF("CMD TYPE:%d\n", cmd_type);
		switch (cmd_type)
		{
		case PAWR_DT_LIGHT:
			SYS_LOG_INF("light:%d\n", buf[offset]);
			break;

		case PAWR_DT_VOLUME:
			sync_vol = padv_volume_map(buf[offset], 0);
//			pawr_sync_volume(sync_vol);
			SYS_LOG_DBG("vol:%d\n", buf[offset]);
			if (volume != sync_vol) {
				volume = sync_vol;
				system_volume_set(AUDIO_STREAM_DEFAULT, volume, 0);
			}
			break;
		case PAWR_DT_EFFECT_TYPE:
			if (effect_type != buf[offset]) {
				SYS_LOG_INF("effect_type:%d--%d\n", effect_type, buf[offset]);
				effect_type = buf[offset];
				send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_EFFECT_SWICH, &effect_type, sizeof(effect_type));
			}
			break;
			
		case PAWR_DT_MIC_EFFECT:
		{
			uint8_t seq;
			seq = buf[offset++];
			if (send_seq_number == seq) {
				return 0;
			}
			recv_seq_number = seq;
			SYS_LOG_INF("PAWR_DT_MIC_EFFECT");
			app_tws_set_mic_effect(MIC_PRO_BIT, karaoke_media_get_mic_pro_state());
			app_tws_set_mic_effect(VOCAL_REMOVE_BIT, karaoke_media_get_vocal_remove_state());
			if (mic_effect != buf[offset]) {
				SYS_LOG_INF("mic_effect:0x%x--0x%x\n", mic_effect, buf[offset]);
				SYS_LOG_INF("vr:%d mic_pro:%d\n", karaoke_media_get_vocal_remove_state(), karaoke_media_get_mic_pro_state());
				mic_effect = buf[offset];
				if (((mic_effect >> MIC_PRO_BIT) & 0x1) != karaoke_media_get_mic_pro_state()) {
					btplayer_karaoke_set_mic_priomode();
				}
				if (((mic_effect >> VOCAL_REMOVE_BIT) & 0x1) != karaoke_media_get_vocal_remove_state()) {
					btplayer_karaoke_set_mic_vocal_remove();
				}
			}
			break;
		}

		case PAWR_DT_TWS_VERSION:
			//pawr version
			ver= buf[offset] | (buf[offset+1]<<8);
			//SYS_LOG_INF("remote tws ver 0x%x", ver);
			g_remote_version = ver;

			if (bt_manager_tws_pawr_is_connected() && !notify_tws_connected && role == TWS_PAWR_ROLE_SECONDARY){
				SYS_LOG_INF("secondary notify BT_TWS_CONNECTED");
//				send_msg_to_btplayer(MSG_BT_EVENT, BT_TWS_CONNECTED, NULL, 0);
				bt_player_event_notify(BTPLAYER_EVENT_TWS_CONNECTED, NULL, 0);
				notify_tws_connected = 1;
			}
	
			break;
		case PAWR_DT_CMD:
			app_tws_pawr_handle_cmd(buf[offset], buf[offset+1]);
			break;
		case PAWR_DT_KEY:
		{
			uint8_t seq;
			uint32_t key;

			seq = buf[offset];
			key = buf[offset + 1]
				| (buf[offset + 2] << 8)
				| (buf[offset + 3] << 16)
				| (buf[offset + 4] << 24);
			app_tws_pawr_handle_key(seq, key);
		}
			break;
		case PAWR_DT_CMD_REPLY:
			app_tws_pawr_handle_cmd_reply(buf[offset + 1], buf[offset], buf[offset + 2]);
			break;
		case PAWR_DT_MEDIA_VERSION:
		{
            ver= buf[offset] | (buf[offset+1]<<8);
			SYS_LOG_INF("[media player] pair version:%d\n", ver);
			//media_player_set_pair_version(ver);

			if (role == TWS_PAWR_ROLE_SECONDARY){
				//ver = media_player_get_version();
				printk("%s %d \n", __FUNCTION__, __LINE__);
				//app_tws_pawr_send_dt_media_version(ver);
			}
        }
		break;
		case PAWR_DT_EXTEND_CMD:
		{
			_pawr_handle_ext_cmd(&buf[offset]);
			break;
		}

		default:
			SYS_LOG_WRN("Unknow type");
			break;
		}
		offset += (cmd_length - 1);
	}

	return 0;
}

int pawr_send_ext_cmd(uint8_t msg_cmd, uint8_t* payload, int payload_len)
{
	uint8_t packet_len = 1 + sizeof(ext_cmd_payload_t) + payload_len;
	uint8_t total_len = packet_len + 3;
	int ret = -1;

	if(total_len > 32) {
		SYS_LOG_ERR(" total_len need less than 32 bytes\n");
		return ret;
	}
	
	uint8_t buf[SEND_BUF_LEN] = {0};
	uint8_t offset = 0;

	//uuid
	/*not included in length field*/
	buf[offset++] = SERIVCE_UUID & 0xFF;
	buf[offset++] = SERIVCE_UUID >> 8;

	//cmd
	/*packet_len itself also does not included in length field*/
	buf[offset++] = packet_len;
	buf[offset++] = PAWR_DT_EXTEND_CMD;

	ext_cmd_payload_t *msg_ext_cmd = (ext_cmd_payload_t*)&(buf[offset]) ;

	msg_ext_cmd->seq_num = send_seq_number++;
	msg_ext_cmd->cmd_id = msg_cmd;
	
	if(TWS_CMD_NONE != msg_cmd) {
		if(payload) {
			msg_ext_cmd->cmd_len = payload_len;
			memcpy(msg_ext_cmd->cmd_data, payload, payload_len);
		}
		ret = bt_manager_tws_pawr_send_raw_data(buf, total_len);
	}

	{
		LOG_INF("SEND[ext_cmd seq: %d cmd_id: %d cmd_len: %d]\n", 
			msg_ext_cmd->seq_num, 
			msg_ext_cmd->cmd_id, 
			msg_ext_cmd->cmd_len);

		printk("cmd_payload: ");
		for(int i = 0; i < payload_len; i++) {
			printk("0x%x ", msg_ext_cmd->cmd_data[i]);
		}
		printk("\n");
	}

	if(0 == ret) {
		SYS_LOG_INF("pawr_send_ext_cmd send complete\n");
	}
	
	return ret;
}
