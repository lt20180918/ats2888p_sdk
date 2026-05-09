#include "bt_manager_internal.h"

#include "btmgr_tws_pawr.h"

#define TWS_ADDR_INVALID_CHAR 'N'
#define CFG_TWS_INFO "TWS_PAWR_INFO"



static tws_pawr_context_t tws_pawr_context;

static char init_adv_data[32] = {0}; 
static char init_adv_data_len = 0; 

static void tws_pawr_adv_start(u8_t type);
static void tws_pawr_scan_start(u8_t type);

static int tws_pawr_start_pair(u8_t role, u8_t pair_mode);
static int tws_pawr_stop_pair(void);

static int tws_pawr_start_pair_duration_timer(void);
static int tws_pawr_stop_pair_duration_timer(void);


enum{
	PAIR_MODE_BY_ROLE,
	PAIR_MODE_ADV,
	PAIR_MODE_ADV_SCAN,
	PAIR_MODE_ADV_LOW_DUTY,
};

tws_pawr_context_t* tws_pawr_get_context(void)
{
    return &tws_pawr_context;
}


static inline int toupper(int chr)
{
	return (chr >= 'a' && chr <= 'z') ? (chr - 32) : (chr);
}

#if 0
static void str_to_hex(char *pbDest, char *pszSrc, int nLen)
{
	char h1, h2;
	char s1, s2;
	for (int i = 0; i < nLen; i++) {
		h1 = pszSrc[2 * i];
		h2 = pszSrc[2 * i + 1];

		s1 = toupper(h1) - 0x30;
		if (s1 > 9)	s1 -= 7;

		s2 = toupper(h2) - 0x30;
		if (s2 > 9)	s2 -= 7;

		pbDest[i] = ((s1 << 4) | s2);
	}
}
#endif

static size_t hex_to_str(char *pszDest, char *pbSrc, int nLen)
{
	char ddl, ddh;
	for (int i = 0; i < nLen; i++) {
		ddh = 48 + ((unsigned char)pbSrc[i]) / 16;
		ddl = 48 + ((unsigned char)pbSrc[i]) % 16;

		if (ddh > 57) ddh = ddh + 7;
		if (ddl > 57) ddl = ddl + 7;

		pszDest[i * 2] = ddh;
		pszDest[i * 2 + 1] = ddl;
	}
	pszDest[nLen * 2] = '\0';
	return 2 * nLen;
}


static int save_tws_info(bt_addr_le_t * peer_addr, bt_addr_le_t * primary_addr)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	int ret;
	char str[13];

	if (peer_addr) {
		memcpy(&tws_pawr_ctx->tws_pawr_info.tws_peer_addr, peer_addr, sizeof(bt_addr_le_t));
		tws_pawr_ctx->peer_addr_valid = 1;
	} else {
		tws_pawr_ctx->tws_pawr_info.tws_peer_addr.type = TWS_ADDR_INVALID_CHAR;
		tws_pawr_ctx->peer_addr_valid = 0;		
	}

	if (primary_addr) {
		memcpy(&tws_pawr_ctx->tws_pawr_info.tws_primary_addr, primary_addr, sizeof(bt_addr_le_t));
		tws_pawr_ctx->primary_addr_valid = 1;
		hex_to_str(str, primary_addr->a.val, 6);
		SYS_LOG_INF("tws broadcast name:%s", str);
	} else {
		tws_pawr_ctx->tws_pawr_info.tws_primary_addr.type = TWS_ADDR_INVALID_CHAR;
		tws_pawr_ctx->primary_addr_valid = 0;
	}

	ret = bt_manager_property_set(CFG_TWS_INFO, (char*)&tws_pawr_ctx->tws_pawr_info, sizeof(tws_pawr_info_t));
	if (ret < 0) {
		SYS_LOG_ERR("ret:%d", ret);
		return -1;
	}		

	bt_manager_property_flush_req(CFG_TWS_INFO);

	return 0;
}




int bt_manager_tws_pawr_get_broadcast_name(uint8_t* name, int name_len)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	int len;
	char bc_name_str[13];

	if (tws_pawr_ctx->primary_addr_valid){

		hex_to_str(bc_name_str, tws_pawr_ctx->tws_pawr_info.tws_primary_addr.a.val, 6);

		len = sizeof(bc_name_str);
		if (len > name_len){
			len = name_len - 1;
		}
		memset(name, 0, name_len);
		memcpy(name, bc_name_str, len);
		
		SYS_LOG_INF("tws broadcast name:%s", name);
		
		return 0;
	}
	return -1;
}


int bt_manager_tws_pawr_get_local_name(uint8_t* name, int name_len)
{
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	int err;
	int len;

	memset(name, 0, name_len);

    err = bt_manager_property_get("PAWR_NAME", name,
			name_len - 1);
	if (err <= 0) {
		len = PAWR_NAME_LEN;
		if (len + 1 >= name_len){
			len = name_len - 1;
		}
		memcpy(name, PAWR_NAME, len);
	}
	return 0;
#else
	return -1;
#endif	
}


u16_t tws_pawr_get_local_tws_ver(void)
{
	u16_t ver;
	
	ver = INTERNAL_TWS_VER_BIS;

	return ver;
}



void tws_pawr_set_role(uint8_t role)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	SYS_LOG_INF("%d", role);

	tws_pawr_ctx->tws_pawr_info.tws_role = role;
}

static void tws_pawr_user_request_reset(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	tws_pawr_ctx->user_request = 0;
}

static void tws_pawr_adv_stop(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	bt_manager_timer_stop(tws_pawr_ctx->pawr_adv_restart_timer);

	bt_manager_pawr_adv_stop();
	tws_pawr_ctx->adv_status = false;
}

static void tws_pawr_scan_stop(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	bt_manager_timer_stop(tws_pawr_ctx->pawr_scan_restart_timer);

	bt_manager_pawr_receive_stop();
	tws_pawr_ctx->scan_status = false;
}

static void tws_pawr_adv_retry_start(void* param, bt_manager_timer_id_t timer_id)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	SYS_LOG_INF("adv retry %d.\n", tws_pawr_ctx->adv_status);
	if (tws_pawr_ctx->adv_status) {
		tws_pawr_adv_stop();
		bt_manager_timer_submit(tws_pawr_ctx->pawr_adv_restart_timer, TWS_PAWR_ADV_REST_TIME);
	} else {
		tws_pawr_adv_start(tws_pawr_ctx->adv_type);
	}
}

static void tws_pawr_scan_retry_start(void* param, bt_manager_timer_id_t timer_id)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	SYS_LOG_INF("scan retry %d.\n", tws_pawr_ctx->scan_status);
	if (tws_pawr_ctx->scan_status) {
		tws_pawr_scan_stop();
		bt_manager_timer_submit(tws_pawr_ctx->pawr_scan_restart_timer, TWS_PAWR_SCAN_REST_TIME);
	} else {
		tws_pawr_scan_start(tws_pawr_ctx->scan_type);
	}
}

static void tws_event_timer_handler(void* param, bt_manager_timer_id_t timer_id)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	SYS_LOG_INF("");

	if (tws_pawr_ctx->req_role_switch || tws_pawr_ctx->req_exit_tws || tws_pawr_ctx->req_clear_pair_info){
		if(bt_manager_tws_pawr_get_role() == TWS_PAWR_ROLE_PRIMARY) {
			tws_pawr_event_callback(BT_PAWR_SYNC_LOST, NULL, 0);
		}else if (bt_manager_tws_pawr_get_role() == TWS_PAWR_ROLE_SECONDARY){
			tws_pawr_event_callback(BT_PAWR_SCAN_SYNC_LOST, NULL, 0);
		}
	}	
}


static void tws_pair_duration_handler(void* param, bt_manager_timer_id_t timer_id)
{
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();

	SYS_LOG_INF("");

	bt_manager_tws_pawr_stop_pair();

	if(pair_cfg->pair_key_mode == 1) {
		tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_ADV_LOW_DUTY);
	}
}



static void tws_pair_reconnect_handler(void* param, bt_manager_timer_id_t timer_id)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();

	SYS_LOG_INF("");
	if (!tws_pawr_ctx->connected){
		if (bt_manager_tws_pawr_get_role() == TWS_PAWR_ROLE_SECONDARY && pair_cfg->pair_key_mode == 1){
			tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_ADV_SCAN);
		}else{
			tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_BY_ROLE);
		}
	}
}



static int tws_pawr_start_reconnect_timer(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	bt_manager_timer_restart(tws_pawr_ctx->reconnect_timer,1000, 0);
	return 0;
}


static int tws_pawr_stop_reconnect_timer(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	bt_manager_timer_stop(tws_pawr_ctx->reconnect_timer);

	return 0;
}


static void tws_pawr_adv_start(u8_t type)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	u16_t ver;
	bt_mgr_pawr_start_param_t params;
	struct bt_le_adv_param ext_adv_params;
	uint8_t fast_adv = 0;

	ver = tws_pawr_get_local_tws_ver();
	SYS_LOG_INF("ver 0x%x", ver);

	if (tws_pawr_ctx->req_search_unfilter_addr == 1){
		bt_manager_pawr_match_mac_set(NULL);
	}else if (tws_pawr_ctx->peer_addr_valid) {
		bt_manager_pawr_match_mac_set(tws_pawr_ctx->tws_pawr_info.tws_peer_addr.a.val);
		fast_adv = 1;		
	} else {
		bt_manager_pawr_match_mac_set(NULL);
	}

	bt_manager_timer_stop(tws_pawr_ctx->pawr_adv_restart_timer);

	memset(&params, 0, sizeof(bt_mgr_pawr_start_param_t));
	params.pa_param.interval_min = TWS_PAWR_INTERVAL;
	params.pa_param.interval_max = TWS_PAWR_INTERVAL;
	params.ext_pawr_param.subevent_interval = TWS_PAWR_SUB_INTERVAL;
	params.ext_pawr_param.response_slot_delay = TWS_PAWR_RSP_DELAY;

	if (fast_adv){
		memset(&ext_adv_params, 0, sizeof(struct bt_le_adv_param));
		ext_adv_params.id = BT_ID_DEFAULT;

		if (type == TWS_ADV_TYPE_LOW_DUTY){
			ext_adv_params.interval_min = BT_GAP_ADV_FAST_INT_MAX_2;
			ext_adv_params.interval_max = BT_GAP_ADV_FAST_INT_MAX_2;
		}else{
			ext_adv_params.interval_min = BT_GAP_ADV_FAST_INT_MIN_1;
			ext_adv_params.interval_max = BT_GAP_ADV_FAST_INT_MAX_1;
		}

#if 0
		if (pair_cfg->pair_key_mode == 1){	
			ext_adv_params.options = BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_USE_IDENTITY;
		}else{
			ext_adv_params.options = BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_USE_IDENTITY | BT_LE_ADV_OPT_DIR_MODE_LOW_DUTY;		
 			ext_adv_params.peer = &tws_pawr_ctx->tws_pawr_info.tws_peer_addr;
			char addr_str[BT_ADDR_LE_STR_LEN];
			bt_addr_le_to_str(ext_adv_params.peer, addr_str, sizeof(addr_str));
			SYS_LOG_INF("directed ADV, peer:%s, ", addr_str);
		}
#else
		ext_adv_params.options = BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_USE_IDENTITY;
#endif
		ext_adv_params.sid = BT_EXT_ADV_SID_PAWR;
		
		params.extadv_param = &ext_adv_params;
	}
	bt_manager_pawr_adv_start(tws_pawr_primary_vnd_data_handle, &params);

	tws_pawr_ctx->adv_status = true;
	tws_pawr_ctx->adv_type = true;

	if (init_adv_data_len){
		tws_pawr_ext_adv_send_unpackaged_data(init_adv_data, init_adv_data_len);
	}else{
		tws_pawr_ext_adv_send_packaged_data(true, PAWR_INTERNAL_CMD_TWS_VERSION, (char*)&ver, 2);
		tws_pawr_send_internal_packaged_message(false, PAWR_INTERNAL_CMD_TWS_VERSION, (char*)&ver, sizeof(ver)) ;
	}
	
	//bt_manager_timer_submit(tws_pawr_ctx->pawr_adv_restart_timer, TWS_PAWR_START_ADV_TIME);
}

static void tws_pawr_scan_start(u8_t type)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	struct bt_le_scan_param param;

	if (tws_pawr_ctx->req_search_unfilter_addr == 1){
		bt_manager_pawr_match_mac_set(NULL);
	}else if (tws_pawr_ctx->peer_addr_valid) {
		bt_manager_pawr_match_mac_set(tws_pawr_ctx->tws_pawr_info.tws_peer_addr.a.val);
	} else {
		bt_manager_pawr_match_mac_set(NULL);
	}

	memset(&param, 0, sizeof(struct bt_le_scan_param));
	param.type = BT_LE_SCAN_TYPE_PASSIVE;
	param.options = BT_LE_SCAN_OPT_NONE/*BT_LE_SCAN_OPT_FILTER_DUPLICATE*//*BT_LE_SCAN_OPT_NONE*/;
	if (TWS_SCAN_TYPE_SCAN_ONLY == type) {
		/* [43.75ms, 110ms], almost 40% duty cycle by default */
		param.interval = 176;
		param.window = 70;
	} else if (TWS_SCAN_TYPE_SCAN_ADV == type) {
		/* [30ms, 60ms], almost 50% duty cycle by default */
		param.interval = 0x60;
		param.window = 0x30;
	} else {
		param.interval = 176;
		param.window = 70;
	}
	
	param.timeout = 0;
	bt_manager_pawr_receive_start(tws_pawr_secondary_vnd_data_handle, &param, -50);

	tws_pawr_ctx->scan_status = true;
	tws_pawr_ctx->scan_type = type;

	//bt_manager_timer_submit(tws_pawr_ctx->pawr_scan_restart_timer, TWS_PAWR_START_SCAN_TIME);
}


static int tws_on_pawr_primary_sync(bool synced, bt_addr_le_t *addr)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	u16_t ver = tws_pawr_get_local_tws_ver();
	bt_addr_le_t primary_addr;

	SYS_LOG_INF("master synced %d", synced);
	if (!synced && !tws_pawr_ctx->connected){
		return 0;
	}

	tws_pawr_stop_reconnect_timer();

	if (synced) {
		tws_pawr_ctx->connected = 1;
 		tws_pawr_scan_stop();
		tws_pawr_set_role(TWS_PAWR_ROLE_PRIMARY);
		if (addr) {
			btif_dm_le_read_local_mac(&primary_addr);
			save_tws_info(addr, &primary_addr);
		}
		tws_pawr_user_request_reset();
		bt_manager_set_link_status(BT_LINK_STATUS_TWS_CONNECTED, 1);
		bt_manager_set_link_status(BT_LINK_STATUS_TWS_PAIR_SERACH, 0);
		tws_pawr_stop_pair_duration_timer();
		bt_manager_timer_stop(tws_pawr_ctx->pawr_adv_restart_timer);
		bt_manager_check_visual_mode();

		if (!init_adv_data_len){
			tws_pawr_send_internal_packaged_message(false, PAWR_INTERNAL_CMD_TWS_VERSION, (char*)&ver, sizeof(ver));
		}
			
		bt_manager_event_notify(BT_TWS_CONNECTED, NULL, 0);
	} else {
		if (tws_pawr_ctx->req_role_switch){
			tws_pawr_ctx->req_role_switch = 0;
			tws_pawr_set_role(tws_pawr_ctx->switching_tws_role);
			tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_BY_ROLE);
		}else if(tws_pawr_ctx->req_exit_tws){
			tws_pawr_ctx->req_exit_tws = 0;			
			tws_pawr_stop_pair();
			if (pair_cfg->pair_key_mode == 1){
				tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_ADV);
			}
		}else if (tws_pawr_ctx->req_deinit){
			tws_pawr_stop_pair();
		}else if(tws_pawr_ctx->req_clear_pair_info){
			tws_pawr_ctx->req_clear_pair_info = 0;
			tws_pawr_set_role(TWS_PAWR_ROLE_NONE);
			tws_pawr_stop_pair();
			if (pair_cfg->pair_key_mode == 1){
				tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_ADV);
			}	
		}else{
			tws_pawr_stop_pair();
			tws_pawr_start_reconnect_timer();
		}

		tws_pawr_ctx->connected = 0;
		tws_pawr_protocol_sequence_reset();
		bt_manager_set_link_status(BT_LINK_STATUS_TWS_CONNECTED, 0);

		if (tws_pawr_ctx->req_deinit){
			tws_pawr_ctx->req_deinit = 0;
		}else{
			bt_manager_event_notify(BT_TWS_DISCONNECTED, NULL, 0);
		}
		bt_manager_check_visual_mode();
	}

	return 0;
}

static void tws_on_pawr_secondary_sync(bool synced, bt_addr_le_t *addr)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	u16_t ver = tws_pawr_get_local_tws_ver();

	SYS_LOG_INF("slave synced %d", synced);
	print_buffer_lazy("mac", addr, 6);

	if (!synced && !tws_pawr_ctx->connected){
		return;
	}

	tws_pawr_stop_reconnect_timer();

	if (synced) {
		tws_pawr_ctx->connected = 1;
		tws_pawr_adv_stop();
		bt_manager_br_stop_reconnect();
		tws_pawr_set_role(TWS_PAWR_ROLE_SECONDARY);

		if (addr) {
			save_tws_info(addr, addr);
		}
		tws_pawr_user_request_reset();
		bt_manager_set_link_status(BT_LINK_STATUS_TWS_CONNECTED, 1);
		bt_manager_set_link_status(BT_LINK_STATUS_TWS_PAIR_SERACH, 0);
		tws_pawr_stop_pair_duration_timer();
		bt_manager_timer_stop(tws_pawr_ctx->pawr_scan_restart_timer);
		bt_manager_check_visual_mode();

		if (!init_adv_data_len){		
			tws_pawr_send_internal_packaged_message(false, PAWR_INTERNAL_CMD_TWS_VERSION, (char*)&ver, sizeof(ver))	;
		}

		bt_manager_event_notify(BT_TWS_CONNECTED, NULL, 0);
	} else {
		tws_pawr_ctx->connected = 0;
		if (tws_pawr_ctx->req_role_switch){
			tws_pawr_ctx->req_role_switch = 0;
			tws_pawr_set_role(tws_pawr_ctx->switching_tws_role);			
			tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_BY_ROLE);
		}else if(tws_pawr_ctx->req_exit_tws){
			tws_pawr_ctx->req_exit_tws = 0;
			tws_pawr_stop_pair();
			if (pair_cfg->pair_key_mode == 1){
				tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_ADV);
			}
		}else if(tws_pawr_ctx->req_deinit){
			tws_pawr_stop_pair();
		}else if(tws_pawr_ctx->req_clear_pair_info){
			tws_pawr_ctx->req_clear_pair_info = 0;
			tws_pawr_set_role(TWS_PAWR_ROLE_NONE);
			tws_pawr_stop_pair();
			if (pair_cfg->pair_key_mode == 1){
				tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_ADV);
			}
		}else{
			tws_pawr_stop_pair();
			tws_pawr_start_reconnect_timer();
		}

		tws_pawr_protocol_sequence_reset();
		bt_manager_set_link_status(BT_LINK_STATUS_TWS_CONNECTED, 0);

		if (tws_pawr_ctx->req_deinit){
			tws_pawr_ctx->req_deinit = 0;
		}else{
			bt_manager_event_notify(BT_TWS_DISCONNECTED, NULL, 0);
		}

		bt_manager_check_visual_mode();
	}
}


static int tws_pawr_start_pair_duration_timer(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	uint32_t timeout = pair_cfg->pair_duration_sec * 1000;

	if(timeout > 0){
		bt_manager_timer_stop(tws_pawr_ctx->pair_duration_timer);
		bt_manager_timer_restart(tws_pawr_ctx->pair_duration_timer,timeout, 0);
    }
	return 0;
}


static int tws_pawr_stop_pair_duration_timer(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	uint32_t timeout = pair_cfg->pair_duration_sec * 1000;

	if(timeout > 0){
		bt_manager_timer_stop(tws_pawr_ctx->pair_duration_timer);
	}

	return 0;
}



static int tws_pawr_start_pair(u8_t role, u8_t pair_mode)
{
	SYS_LOG_INF("role %d, mode %d",role, pair_mode);

	tws_pawr_scan_stop();
	tws_pawr_adv_stop();

	bt_manager_set_link_status(BT_LINK_STATUS_TWS_PAIR_SERACH, 1);

	if (pair_mode == PAIR_MODE_BY_ROLE){
		if (TWS_PAWR_ROLE_PRIMARY == role) {
			tws_pawr_adv_start(TWS_ADV_TYPE_DEFALT);
		} else if (TWS_PAWR_ROLE_SECONDARY == role) {
			tws_pawr_scan_start(TWS_SCAN_TYPE_SCAN_ONLY);
		}else{
			tws_pawr_adv_start(TWS_ADV_TYPE_DEFALT);
			tws_pawr_scan_start(TWS_SCAN_TYPE_SCAN_ADV);
		}
	}else if(pair_mode == PAIR_MODE_ADV){
		tws_pawr_adv_start(TWS_ADV_TYPE_DEFALT);
	}else if (pair_mode == PAIR_MODE_ADV_LOW_DUTY){
		tws_pawr_adv_start(TWS_ADV_TYPE_LOW_DUTY);
	}
	else{
		tws_pawr_adv_start(TWS_ADV_TYPE_DEFALT);
		tws_pawr_scan_start(TWS_SCAN_TYPE_SCAN_ADV);
	}

	tws_pawr_start_pair_duration_timer();
	return 0;
}

static int tws_pawr_stop_pair(void)
{
	tws_pawr_scan_stop();
	tws_pawr_adv_stop();

	bt_manager_set_link_status(BT_LINK_STATUS_TWS_PAIR_SERACH, 0);
	tws_pawr_stop_pair_duration_timer();

	return 0;
}



int bt_manager_tws_pawr_set_notify_feature(uint32_t feature)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	tws_pawr_ctx->notify_feature = feature;
	bt_manager_pawr_set_adv_feature_info(feature);

	if (tws_pawr_ctx->connected){
		return 0;
	}

	if (tws_pawr_ctx->adv_status) {
		tws_pawr_adv_stop();
		tws_pawr_adv_start(tws_pawr_ctx->adv_type);
		tws_pawr_start_pair_duration_timer();
	}

	return 0;
}


int bt_manager_tws_pawr_set_filter_feature(uint32_t feature)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	tws_pawr_ctx->filter_feature = feature;
	bt_manager_pawr_set_scan_filter_feature_info(feature);

	if (tws_pawr_ctx->connected){
		return 0;
	}

	if (tws_pawr_ctx->scan_status) {
		tws_pawr_scan_stop();
		tws_pawr_scan_start(tws_pawr_ctx->scan_type);
		tws_pawr_start_pair_duration_timer();
	}

	return 0;
}

int bt_manager_tws_pawr_start_pair(tws_pawr_role_e role)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();

	SYS_LOG_INF("start_pair:%d",role);
	tws_pawr_user_request_reset();

	if (pair_cfg->pair_key_mode == 1){
		tws_pawr_ctx->req_search_unfilter_addr = 1;
	}else if (role == TWS_PAWR_ROLE_NONE ){
		save_tws_info(NULL, NULL);
		bt_manager_pawr_match_mac_set(NULL);
	}
	tws_pawr_stop_reconnect_timer();

	tws_pawr_set_role(role);
	tws_pawr_start_pair(role, PAIR_MODE_BY_ROLE);
	return 0;
}

int bt_manager_tws_pawr_reconnect(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	uint8_t role = 	bt_manager_tws_pawr_get_role();

	SYS_LOG_INF("reconn role %d",role);

	tws_pawr_user_request_reset();
	tws_pawr_stop_reconnect_timer();

	if (pair_cfg->pair_key_mode == 1){
		if (role == TWS_PAWR_ROLE_NONE){
			tws_pawr_start_pair(role, PAIR_MODE_ADV);
		}else{
			tws_pawr_start_pair(role, PAIR_MODE_ADV_SCAN);
		}
		tws_pawr_ctx->req_reconnect_tws = 1;		
	}else{
		if (bt_manager_tws_pawr_get_role() != TWS_PAWR_ROLE_NONE){
			tws_pawr_ctx->req_reconnect_tws = 1;
			return tws_pawr_start_pair(bt_manager_tws_pawr_get_role(), PAIR_MODE_BY_ROLE);
		}
	}
	
	return -1;
}


int bt_manager_tws_pawr_stop_pair(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	tws_pawr_user_request_reset();
	tws_pawr_stop_reconnect_timer();

	bt_manager_set_link_status(BT_LINK_STATUS_TWS_PAIR_SERACH, 0);

	if (tws_pawr_ctx->connected){
		tws_pawr_stop_pair_duration_timer();
		tws_pawr_ctx->req_exit_tws = 1;
		bt_manager_timer_submit(tws_pawr_ctx->tws_event_timer, 10);
		return 0;
	}

	tws_pawr_stop_pair();

	return 0;
}


int bt_manager_tws_pawr_clear_pair_info(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	
	SYS_LOG_INF("clear tws pair info");

	if (tws_pawr_ctx->req_clear_pair_info){
		SYS_LOG_INF("clearing");
		return 0;
	}
	tws_pawr_user_request_reset();

	save_tws_info(NULL, NULL);
	bt_manager_pawr_match_mac_set(NULL);
	tws_pawr_stop_reconnect_timer();

	if (tws_pawr_ctx->connected){
		tws_pawr_ctx->req_clear_pair_info = 1;
		bt_manager_timer_submit(tws_pawr_ctx->tws_event_timer, 10);	
		return 0;
	}
	tws_pawr_stop_pair();
	tws_pawr_set_role(TWS_PAWR_ROLE_NONE);

	if (pair_cfg->pair_key_mode == 1){
		tws_pawr_start_pair(TWS_PAWR_ROLE_NONE, PAIR_MODE_ADV);
	}

	return 0;
}




int bt_manager_tws_pawr_disconnect(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	SYS_LOG_INF("req discon tws");

	tws_pawr_user_request_reset();
	tws_pawr_stop_reconnect_timer();

	if (!tws_pawr_ctx->connected){
		return 0;
	}
	tws_pawr_ctx->req_exit_tws = 1;

	bt_manager_timer_submit(tws_pawr_ctx->tws_event_timer, 600);

	return 0;
}


int bt_manager_tws_pawr_role_switch(tws_pawr_role_e role)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	SYS_LOG_INF("role switch %d -> %d",bt_manager_tws_pawr_get_role(), role);

	tws_pawr_user_request_reset();
	tws_pawr_stop_reconnect_timer();

	if (tws_pawr_ctx->connected){
		tws_pawr_ctx->req_role_switch = 1;
		tws_pawr_ctx->switching_tws_role = role;
		bt_manager_timer_submit(tws_pawr_ctx->tws_event_timer, 600);
		return 0;
	}
	tws_pawr_set_role(role);
	tws_pawr_start_pair(role, PAIR_MODE_BY_ROLE);

	return 0;
}



bool bt_manager_tws_pawr_is_connected(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();


	return tws_pawr_ctx->connected? true: false;
}

int bt_manager_tws_pawr_get_role(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();

	return tws_pawr_ctx->tws_pawr_info.tws_role;
}




int bt_manager_tws_pawr_send_message(uint8_t cmd_type, uint8_t* cmd_data, uint8_t cmd_data_len)
{
	return tws_pawr_send_packaged_message(cmd_type, cmd_data,  cmd_data_len);
}


int bt_manager_tws_pawr_send_raw_data(uint8_t* data, uint8_t data_len)
{
	return tws_pawr_send_unpackaged_message(data,  data_len);
}



int bt_manager_tws_pawr_init(uint8_t* version_data, uint8_t version_data_len)
{
	if (version_data_len >= sizeof(init_adv_data)){
		return -1;
	}
	
	memcpy(init_adv_data, version_data, version_data_len);
	init_adv_data_len = version_data_len;

	return 0;
}


int bt_manager_tws_pawr_deinit(void)
{
	init_adv_data_len = 0;

	return 0;
}


int tws_pawr_init(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	int ret = 0;
	char str[13];

	memset(tws_pawr_ctx, 0 , sizeof(tws_pawr_context_t));

	tws_pawr_ctx->pawr_scan_restart_timer = bt_manager_timer_create(tws_pawr_scan_retry_start, NULL);
	tws_pawr_ctx->pawr_adv_restart_timer = bt_manager_timer_create(tws_pawr_adv_retry_start, NULL);
	tws_pawr_ctx->tws_event_timer = bt_manager_timer_create(tws_event_timer_handler, NULL);
	tws_pawr_ctx->pair_duration_timer = bt_manager_timer_create(tws_pair_duration_handler, NULL);
	tws_pawr_ctx->reconnect_timer = bt_manager_timer_create(tws_pair_reconnect_handler, NULL);

	tws_pawr_ctx->scan_type = TWS_SCAN_TYPE_DEFALT;

	ret = bt_manager_property_get(CFG_TWS_INFO, (char*)&tws_pawr_ctx->tws_pawr_info, sizeof(tws_pawr_info_t));
	if (ret > 0){
		if (tws_pawr_ctx->tws_pawr_info.tws_primary_addr.type != TWS_ADDR_INVALID_CHAR){
			tws_pawr_ctx->primary_addr_valid = 1;
			hex_to_str(str, tws_pawr_ctx->tws_pawr_info.tws_primary_addr.a.val, 6);
			SYS_LOG_INF("tws primary:[%s]", str);
		}

		if (tws_pawr_ctx->tws_pawr_info.tws_peer_addr.type != TWS_ADDR_INVALID_CHAR){
			tws_pawr_ctx->peer_addr_valid = 1;
			hex_to_str(str, tws_pawr_ctx->tws_pawr_info.tws_peer_addr.a.val, 6);
			SYS_LOG_INF("tws peer:[%s]", str);
		}

	}else{
		tws_pawr_ctx->tws_pawr_info.tws_role = TWS_PAWR_ROLE_NONE;

		tws_pawr_ctx->peer_addr_valid = 0;
		tws_pawr_ctx->primary_addr_valid = 0;
	}

	SYS_LOG_INF("role %d", tws_pawr_ctx->tws_pawr_info.tws_role);

	return 0;
}

int tws_pawr_deinit(void)
{
	tws_pawr_context_t*  tws_pawr_ctx = tws_pawr_get_context();
	int ret;

	bt_manager_timer_delete(tws_pawr_ctx->pawr_scan_restart_timer);
	bt_manager_timer_delete(tws_pawr_ctx->pawr_adv_restart_timer);
	bt_manager_timer_delete(tws_pawr_ctx->tws_event_timer);
	bt_manager_timer_delete(tws_pawr_ctx->pair_duration_timer);
	bt_manager_timer_delete(tws_pawr_ctx->reconnect_timer);

	if (tws_pawr_ctx->connected){
		tws_pawr_ctx->req_deinit = 1;
		if(bt_manager_tws_pawr_get_role() == TWS_PAWR_ROLE_PRIMARY) {
			tws_pawr_event_callback(BT_PAWR_SYNC_LOST, NULL, 0);
		}else if (bt_manager_tws_pawr_get_role() == TWS_PAWR_ROLE_SECONDARY){
			tws_pawr_event_callback(BT_PAWR_SCAN_SYNC_LOST, NULL, 0);
		}
	}
	
	tws_pawr_stop_pair();

	ret = bt_manager_property_set(CFG_TWS_INFO, (char*)&tws_pawr_ctx->tws_pawr_info, sizeof(tws_pawr_info_t));
	if (ret < 0) {
		SYS_LOG_ERR("err.");
	}

	bt_manager_pawr_deinit();

	return 0;
}



int tws_pawr_event_callback(int event, void* extra, int extra_len)
{
	switch(event){
		case BT_PAWR_SYNCED:
			tws_on_pawr_primary_sync(true, (bt_addr_le_t*)extra);
			break;
		case BT_PAWR_SYNC_LOST:
			tws_on_pawr_primary_sync(false, (bt_addr_le_t*)extra);
			break;
		case BT_PAWR_SCAN_SYNCED:
			tws_on_pawr_secondary_sync(true, (bt_addr_le_t*)extra);
			break;
		case BT_PAWR_SCAN_SYNC_LOST:
			tws_on_pawr_secondary_sync(false, NULL);
			break;
		case BT_PAWR_SCAN_CONFLICT:
			bt_manager_tws_pawr_clear_pair_info();
			break;
		default:
			break;
	}

	extern int bt_manager_pawr_bis_shared_pa_proc(int event);
	bt_manager_pawr_bis_shared_pa_proc(event);

	return 0;
}

