/**
 * @file
 * @brief bt manager a2dp profile.
 */
#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"
#include "btif_hfp.h"
#include <assert.h>


int bt_manager_hfp_check_atcmd_time(uint32_t handle)
{
	bt_manager_dev_info_t* dev_info = bt_manager_get_dev_info(handle);
	
	if (dev_info == NULL) {
		return 0;
	}
	
	uint32_t pass_time = os_uptime_get_32() - dev_info->hfp_send_atcmd_time;
	if (dev_info->hfp_send_atcmd_time && (pass_time < 600)) {
		return 0;
	}
	dev_info->hfp_send_atcmd_time = os_uptime_get_32();
	return 1;
}


int bt_manager_hfp_send_at_command(uint8_t *command,uint8_t active_call)
{
	bt_manager_dev_info_t* dev = NULL;

	if (active_call){
		dev = bt_manager_get_hfp_active_dev();
	}else{
		dev = bt_manager_get_hfp_second_dev();
	}
	
	if (!dev){
		return -1;
	}

	//if (!bt_manager_hfp_check_atcmd_time(dev->hdl)) {
	//	return -1;
	//}
	return btif_hfp_send_vendor_cmd(dev->hdl,BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK ,command, NULL);
}


int bt_manager_hfp_dial_number(uint8_t *number)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();

	if (!dev){
		return -1;
	}

	if (!bt_manager_hfp_check_atcmd_time(dev->hdl)) {
		return -1;
	}
	return btif_hfp_dial_number(dev->hdl, number, strlen(number));
}

int bt_manager_hfp_dial_last_number(void)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();

	if (!dev){
		return -1;
	}

	if (!bt_manager_hfp_check_atcmd_time(dev->hdl)) {
		return -1;
	}

	return btif_hfp_dial_last_number(dev->hdl);
}

int bt_manager_hfp_dial_memory(int location)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();

	if (!dev){
		return -1;
	}

	if (!bt_manager_hfp_check_atcmd_time(dev->hdl)) {
		return -1;
	}

	return btif_hfp_dial_memory(dev->hdl, location);
}

int bt_manager_hfp_volume_control(uint8_t type, uint8_t volume)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	int ret = 0;
	if(!cfg_feature->sp_hfp_vol_syn){
		SYS_LOG_INF("unsupport hfp vol sync");		
		return 0;
	}
	bt_manager_dev_info_t* dev =  bt_manager_get_hfp_active_dev();
	if (!dev) {
		SYS_LOG_ERR("No Active devie");
		return 0;
	}
	if (type == 0) {
		ret = btif_hfp_sync_mic_gain(dev->hdl, volume);
	} else {
		ret = btif_hfp_sync_speaker_gain(dev->hdl, volume);
	}
	return ret;
}

int bt_manager_hfp_battery_report_ex(bt_manager_dev_info_t* dev, uint8_t mode, uint8_t bat_val)
{
	char at_command[32] = {0};
	if (!bt_manager_is_ready()){
        return 0;
	}

	if (bt_manager_config_support_battery_report() == false){
		return 0;
	}
	bt_manager_system_config_t* syscfg = bt_manager_get_syscfg();

	if (mode == BT_BATTERY_REPORT_VAL) {
		syscfg->battery_capacity = bat_val;

		bat_val = bat_val / 10;
		if (bat_val > 9) {
			bat_val = 9;
		}
	}
	if (!dev) {
		dev =  bt_manager_get_hfp_active_dev();
		if (!dev)
			return 0;
	}
	SYS_LOG_INF(" mode %d , bat_val %d\n", mode, bat_val);

	snprintf(at_command, sizeof(at_command), "AT+IPHONEACCEV=1,1,%u", bat_val);
	btif_hfp_send_vendor_cmd(dev->hdl, BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK, at_command, NULL);

	return 0;
}


int bt_manager_hfp_battery_report(uint8_t bat_val)
{
	return bt_manager_hfp_battery_report_ex(NULL, BT_BATTERY_REPORT_VAL, bat_val);
}

int bt_manager_hfp_accept_call(void)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();
	if (!dev)
		return -1;

	return btif_hfp_accept_call(dev->hdl, true);
}

int bt_manager_hfp_reject_call(void)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();
	if (!dev)
		return -1;

	return btif_hfp_accept_call(dev->hdl, false);
}

int bt_manager_hfp_hangup_call(void)
{
	bt_manager_dev_info_t* dev = bt_manager_get_hfp_active_dev();
	if (!dev)
		return -1;

	return btif_hfp_hangup_call(dev->hdl);
}

int bt_manager_hfp_hangup_another_call(void)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	if(!cfg_feature->sp_hfp_3way_call){
		SYS_LOG_WRN("unsupport 3way call");
		return 0;
	}

	bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
	
	if (!active_dev)
		return -1;
	
	if (!bt_manager_hfp_check_atcmd_time(active_dev->hdl)) {
		return -1;
	}

	int state = bt_manager_hfp_get_call_state(1);
	if (state == BT_MANAGER_HFP_STATE_CALL_3WAYIN ||
		state == BT_MANAGER_HFP_STATE_CALL_MULTIPARTY) {
		btif_hfp_hangup_call(active_dev->hdl);
		return 0;
	}

	bt_manager_dev_info_t* second_dev = bt_manager_get_hfp_second_dev();
	if (!second_dev)
		return 0;

	int other_dev_state = bt_manager_hfp_get_call_state(0);
	if (state == BT_MANAGER_HFP_STATE_CALL_INCOMING) {
		btif_hfp_accept_call(active_dev->hdl, true);
	}

	switch (other_dev_state) {
	case BT_MANAGER_HFP_STATE_CALL_INCOMING:
	case BT_MANAGER_HFP_STATE_CALL_OUTCOMING:
	case BT_MANAGER_HFP_STATE_CALL_ALERTED:
	case BT_MANAGER_HFP_STATE_CALL_ONGOING:
		btif_hfp_hangup_call(second_dev->hdl);
		break;
	case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
	case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
		btif_hfp_hangup_call(second_dev->hdl);
		break;
	}

	return 0;
}

int bt_manager_hfp_holdcur_answer_call(void)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	if(!cfg_feature->sp_hfp_3way_call){
		SYS_LOG_WRN("unsupport 3way call");		
		return 0;
	}

	bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
	if (!active_dev)
		return -1;
	
	if (!bt_manager_hfp_check_atcmd_time(active_dev->hdl)) {
		return -1;
	}

	int state = bt_manager_hfp_get_call_state(1);
	if (state == BT_MANAGER_HFP_STATE_CALL_3WAYIN ||
		state == BT_MANAGER_HFP_STATE_CALL_MULTIPARTY) {
		btif_hfp_call_hold(active_dev->hdl, BTSRV_HFP_CHLD_HOLD_ACTIVE_ACCEPT_OTHER, 0);
		return 0;
	}

	bt_manager_dev_info_t* second_dev = bt_manager_get_hfp_second_dev();
	if (!second_dev)
		return 0;

	int other_dev_state = bt_manager_hfp_get_call_state(0);
	if (state == BT_MANAGER_HFP_STATE_CALL_INCOMING) {
		if (other_dev_state == BT_MANAGER_HFP_STATE_CALL_INCOMING ||
			other_dev_state == BT_MANAGER_HFP_STATE_CALL_OUTCOMING ||
			other_dev_state == BT_MANAGER_HFP_STATE_CALL_ALERTED) {
			btif_hfp_accept_call(active_dev->hdl, true);
			return 0;
		}
	}

	if (state == BT_MANAGER_HFP_STATE_CALL_OUTCOMING ||
		state == BT_MANAGER_HFP_STATE_CALL_ALERTED) {
		if (other_dev_state == BT_MANAGER_HFP_STATE_CALL_OUTCOMING ||
			other_dev_state == BT_MANAGER_HFP_STATE_CALL_ALERTED) {
			btif_hfp_accept_call(active_dev->hdl, false);
			return 0;
		}
	}


	switch (other_dev_state) {
	case BT_MANAGER_HFP_STATE_CALL_INCOMING:
		btif_hfp_accept_call(second_dev->hdl, true);
		break;
	case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
	case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
		btif_hfp_call_hold(second_dev->hdl, BTSRV_HFP_CHLD_HOLD_ACTIVE_ACCEPT_OTHER, 0);
		break;
	}

	bt_manager_hfp_hf_switch_active_dev(second_dev->hdl);

	return 0;
}

int bt_manager_hfp_hangupcur_answer_call(void)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	if(!cfg_feature->sp_hfp_3way_call){
		SYS_LOG_WRN("unsupport 3way call");		
		return 0;
	}

	bt_manager_dev_info_t* active_dev = bt_manager_get_hfp_active_dev();
	if (!active_dev)
		return -1;

	if (!bt_manager_hfp_check_atcmd_time(active_dev->hdl)) {
		return -1;
	}

	int state = bt_manager_hfp_get_call_state(1);

	if (state == BT_MANAGER_HFP_STATE_CALL_3WAYIN ||
		state == BT_MANAGER_HFP_STATE_CALL_MULTIPARTY) {
		btif_hfp_call_hold(active_dev->hdl, BTSRV_HFP_CHLD_HOLD_ACTIVE_ACCEPT_OTHER, 0);
		return 0;
	}

	bt_manager_dev_info_t* second_dev = bt_manager_get_hfp_second_dev();
	if (!second_dev)
		return 0;

	int other_dev_state = bt_manager_hfp_get_call_state(0);

	switch (state) {
	case BT_MANAGER_HFP_STATE_CALL_INCOMING:
	case BT_MANAGER_HFP_STATE_CALL_OUTCOMING:
	case BT_MANAGER_HFP_STATE_CALL_ALERTED:
	case BT_MANAGER_HFP_STATE_CALL_ONGOING:
		btif_hfp_call_hold(active_dev->hdl, BTSRV_HFP_CHLD_RELEASE_ACTIVE_ACCEPT_OTHER, 0);
		break;
	}

	switch (other_dev_state) {
	case BT_MANAGER_HFP_STATE_CALL_INCOMING:
		btif_hfp_accept_call(second_dev->hdl, true);
		break;
	case BT_MANAGER_HFP_STATE_CALL_3WAYIN:
	case BT_MANAGER_HFP_STATE_CALL_MULTIPARTY:
		btif_hfp_call_hold(second_dev->hdl,  BTSRV_HFP_CHLD_RELEASE_ACTIVE_ACCEPT_OTHER, 0);
		break;
	}

	bt_manager_hfp_hf_switch_active_dev(second_dev->hdl);
	return 0;
}

int bt_manager_hfp_start_siri(void)
{
	int ret = 0;
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	if(!cfg_feature->sp_hfp_siri){
		SYS_LOG_WRN("unsupport siri");
		return 0;
	}

	bt_manager_dev_info_t* dev_info = bt_manager_get_hfp_active_dev();
	if (!dev_info)
		return -1;


	if (!bt_manager_hfp_check_atcmd_time(dev_info->hdl)) {
		return -1;
	}

	if (dev_info->hfp_siri_status != SIRI_RUNNING_STATE) {
		ret = btif_hfp_enable_voice_recognition(dev_info->hdl, true);
		bt_manager_hfp_set_siri_status(dev_info->hdl, SIRI_START_STATE);
	}

	return ret;
}

int bt_manager_hfp_stop_siri(void)
{
	int ret = 0;
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	
	if(!cfg_feature->sp_hfp_siri){
		SYS_LOG_WRN("unsupport siri");		
		return 0;
	}

	bt_manager_dev_info_t* dev_info = bt_manager_get_hfp_active_dev();
	if (!dev_info)
		return -1;


	if (!bt_manager_hfp_check_atcmd_time(dev_info->hdl)) {
		return -1;
	}

	if (dev_info->hfp_siri_status != SIRI_INIT_STATE) {
		bt_manager_event_notify(BT_CALL_SIRI_STOP, NULL, 0);
		ret = btif_hfp_enable_voice_recognition(dev_info->hdl, false);
		bt_manager_hfp_set_siri_status(dev_info->hdl, SIRI_INIT_STATE);
		SYS_LOG_INF("hfp state:%d", dev_info->hfp_status);
		if (dev_info->hfp_status == BT_CALL_STATUS_SIRI){
			bt_manager_hfp_set_hfp_status(dev_info->hdl, BT_CALL_STATUS_NONE);	
		}
		
		struct bt_call_report rep;		
		rep.handle = dev_info->hdl;
		rep.index = 1;
		bt_manager_call_event(BTEV_CALL_ENDED, (void*)&rep, sizeof(struct bt_call_report));
	}
	return ret;
}

static void bt_manager_hfp_init_batt_repo(bt_manager_dev_info_t* dev)
{
	btif_hfp_send_vendor_cmd(dev->hdl, BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK | BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE,
						"AT+XAPL=0000-0000-0100,2", "XAPL");
}

static void bt_manager_hfp_send_batt_level(bt_manager_dev_info_t* dev)
{
	bt_manager_hfp_battery_report_ex(dev, BT_BATTERY_REPORT_VAL, bt_manager_aal_get_battery_capacity());
}

static void bt_manager_hfp_send_get_time(bt_manager_dev_info_t* dev)
{
	btif_hfp_send_vendor_cmd(dev->hdl, BTSRV_HFP_VENDOR_CMD_RSP_MASK_OK | BTSRV_HFP_VENDOR_CMD_RSP_MASK_VALUE,
						"AT+CCLK?", "CCLK");
}

typedef void (*vendor_cmd_handle_t)(bt_manager_dev_info_t* dev);


static vendor_cmd_handle_t vendor_cmd_list[] = {
	bt_manager_hfp_init_batt_repo,
	bt_manager_hfp_send_batt_level,
	bt_manager_hfp_send_get_time,
};

void bt_manager_hfp_send_vendor_cmd(bt_manager_dev_info_t* dev)
{
	if (dev->vendor_cmd_idx < sizeof(vendor_cmd_list)/sizeof(vendor_cmd_list[0])) {
		vendor_cmd_list[dev->vendor_cmd_idx++](dev);
	}
}

void bt_manager_hfp_handle_vendor_cmd_rsp(bt_manager_dev_info_t* dev, char* cmd, char* value)
{
	if (strstr("XAPL", cmd)) {
		SYS_LOG_INF("%s  -> %s", cmd, value);
	} else if (strstr("CCLK", cmd)){
		SYS_LOG_INF("hfp time update: %s\n", value);
		bt_hfp_set_time(value);
	}
	return;
}

void bt_manager_hfp_handle_vendor_cmd_end(bt_manager_dev_info_t* dev)
{
	bt_manager_hfp_send_vendor_cmd(dev);
}


