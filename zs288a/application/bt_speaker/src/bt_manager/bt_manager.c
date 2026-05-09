/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager.
 */
//#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"
#include <drivers/bluetooth/bt_drv.h>

#ifdef CONFIG_BT_DID
#include "btif_did.h"
#endif

#ifdef CONFIG_BT_PBAP_CLIENT
#include "btif_pbapc.h"
#endif
static struct bt_manager_context_t bt_manager_context = {0};
static bool low_latency_mode = false;
static bt_status_t bt_manager_br_conn_callback(btsrv_br_conn_evt_t evt, void* param);


struct bt_manager_context_t* bt_manager_get_context(void)
{
    struct bt_manager_context_t*  bt_manager = &bt_manager_context;

    return bt_manager;
}

static void bt_manager_br_conn_start(void)
{
	bt_manager_link_adjust_init();
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	btsrv_br_conn_init_t param = {0};
	param.max_conn_num = CONFIG_BT_MAX_BR_CONN;
	param.max_phone_num = bt_manager_config_connect_phone_num();
	param.connection_timeout = 8000; // 5s
	param.cap = BT_GAP_IO_NO_INPUT_OUTPUT;
	param.sniff.idle_time = cfg_feature->enter_sniff_time;
	param.sniff.interval = cfg_feature->sniff_interval;
	param.feature = 0;
	if (cfg_feature->sp_sniff_enable) {
		param.feature |= BTSRV_BR_CONN_FEATURE_ENABLE_SNIFF;
	}

	if (cfg_feature->sp_linkkey_miss_reject) {
		param.feature |= BTSRV_BR_CONN_FEATURE_LINKKEY_MISS_REJECT;
	}
	param.feature |= BTSRV_BR_CONN_FEATURE_SWITCH_ROLE;
	btif_br_conn_start(&param, bt_manager_br_conn_callback);
}

#ifdef CONFIG_BT_DID
static void bt_manager_did_evt_callback(uint16_t acl_handle, btsrv_did_evt_t evt, void* data)
{
	switch (evt) {
		case BTSRV_DID_EVT_DISCOVER_COMPLETE_CFM:
		{
			btsrv_did_evt_discover_complete_cfm_t* cmpl = (btsrv_did_evt_discover_complete_cfm_t*)data;
			SYS_LOG_INF("Status:%d  Handle: %x, VID: %x, PID:%x", cmpl->status, acl_handle, cmpl->vendor_id, cmpl->product_id);
			break;
		}
		default:
			break;
	}
}
#endif

static void bt_manager_btsrv_ready(void)
{
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	bt_manager_base_config_t *cfg_base = bt_manager_get_base_config();

	bt_manager_paired_info_init();
	bt_manager_br_conn_start();

#ifdef CONFIG_BT_A2DP
	bt_manager_a2dp_profile_start(cfg_base->ad2p_bitpool);
#endif
#ifdef CONFIG_BT_AVRCP
	bt_manager_avrcp_profile_start();
#endif
#ifdef CONFIG_BT_HFP_HF

	bt_manager_hfp_profile_start();
#endif
#ifdef CONFIG_BT_HFP_AG
	bt_manager_hfp_ag_profile_start();
#endif

#ifdef CONFIG_BT_SPP
	bt_manager_spp_profile_start();
#endif

#ifdef CONFIG_BT_DID
	bt_manager_did_register_sdp();
#endif

#ifdef CONFIG_BT_PBAP_CLIENT
	btif_pbap_start();
#endif

#ifdef CONFIG_BT_MAP_CLIENT
	btif_map_start();
#endif

#ifdef CONFIG_BT_DID
	btif_did_start(bt_manager_did_evt_callback);
#endif

	bt_manager_set_mailbox_ctx();

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	btif_set_br_bis_coexist(true);
#endif
	bt_manager->bt_ready = 1;
    
	SYS_LOG_INF("bt_ready:\n");

	bt_manager_event_notify(BT_READY, NULL, 0);
}


static void bt_mgr_check_role(bt_manager_dev_info_t* info)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	if(info->is_tws){
		SYS_LOG_INF("tws\n");
		return;
	}
	/* Advise not to set, just let phone make dicision. */
	int role = cfg_feature->phone_controler_role;

	if (role == BT_GAP_ROLE_CENTRAL || role == BT_GAP_ROLE_PERIPHERAL){
		int dev_exp_role = (role == BT_GAP_ROLE_CENTRAL) ? BT_GAP_ROLE_PERIPHERAL : BT_GAP_ROLE_CENTRAL;

		if(dev_exp_role != info->dev_role){
			if(role == BT_GAP_ROLE_CENTRAL){
				btif_br_conn_switch_role(info->hdl, BT_GAP_ROLE_CENTRAL);/* Set phone controler as master */
				SYS_LOG_INF("bt switch phone role to master\n");
			}else if(role == BT_GAP_ROLE_PERIPHERAL){
				btif_br_conn_switch_role(info->hdl, BT_GAP_ROLE_PERIPHERAL);/* Set phone controler as slave */
				SYS_LOG_INF("bt switch phone role to slave\n");
			}
		}
	}
}

void bt_manager_notify_connected(bt_manager_dev_info_t* info)
{
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	
	if (info->is_tws || info->notify_connected) {
		/* Tws not notify in here, or already notify */
		return;
	}

	SYS_LOG_INF("btsrv connected:%s\n", (char *)info->name);
	info->notify_connected = 1;

	if (cfg_feature->phone_controler_role == BT_GAP_ROLE_CENTRAL ||
		cfg_feature->phone_controler_role == BT_GAP_ROLE_PERIPHERAL){
		
		int dev_exp_role = (cfg_feature->phone_controler_role == 0) ? BT_GAP_ROLE_PERIPHERAL : BT_GAP_ROLE_CENTRAL;
		if(dev_exp_role != info->dev_role){
			if(dev_exp_role == BT_GAP_ROLE_CENTRAL){
				bt_manager_br_halt_phone();			
				bt_manager_timer_restart(bt_manager->role_switch_work,50,0);
				return;
			} else {
				bt_mgr_check_role(info);
			}
		}
	}

	struct bt_manager_conn_report rep;
	rep.handle = info->hdl;
	rep.type = BT_GAP_CONN_TYPE_BR;

	bt_manager_event_notify(BT_CONNECTED, &rep, sizeof(rep));
	
	if (bt_manager_get_connected_dev_num() == 0) {
		bt_manager_update_phone_volume(info->hdl,1);
	}
	bt_manager_set_link_status(BT_LINK_STATUS_CONNECTED, 1);

	if (info->snoop_role != BTSRV_SNOOP_SLAVE) {
#ifdef CONFIG_BT_MAP_CLIENT
	/**only for get datatime*/
	if (btmgr_map_time_client_connect(&info->addr)) {
		SYS_LOG_INF("bt map time connect:%s\n", (char *)info->name);
	} else {
		SYS_LOG_INF("bt map time connect:%s failed\n", (char *)info->name);
	}
#endif
	}
}

static void role_switch_work(void* param, bt_manager_timer_id_t timer_id)
{
    struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	int num = btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_PHONE);
	if(!num){
		bt_manager_br_resume_phone();
	} else {
		bt_manager_timer_restart(bt_manager->role_switch_work,20,0);
	}
}

static void bt_manager_notify_disconnected(bt_manager_dev_info_t* info, uint8_t reason)
{
	struct bt_manager_discon_report rep;

	if (!info) {
		return;
	}

    if (info->force_disconnect_by_remote) {
        reason = BT_HCI_ERR_REMOTE_USER_TERM_CONN;
    }

	if (info->is_tws) {
		/* Tws not notify in here */
		return;
	}

	if (info->notify_connected) {
		SYS_LOG_DBG("btsrv disconnected reason %d\n", reason);
		info->notify_connected = 0;
		bt_manager_set_link_status(BT_LINK_STATUS_CONNECTED, 0);
		rep.handle = info->hdl;
		rep.reason = reason;
		rep.type = BT_GAP_CONN_TYPE_BR;
		bt_manager_event_notify(BT_DISCONNECTED, &rep, sizeof(rep));
	}
	
	SYS_LOG_DBG("reason:0x%x phone:%d", reason, bt_manager_get_connected_dev_num());
}


static bool bt_manager_on_acl_disconnected(bt_manager_dev_info_t* dev_info, uint8_t reason)
{
    if (dev_info == NULL)
    {
        return false;
    }

    /* 保存播放状态用于超时断开后回连成功时恢复播放
     */
    if (bt_manager_is_timeout_disconnected(reason))
    {
        dev_info->timeout_disconnected = 1;

        if (!dev_info->need_resume_play)
        {
            dev_info->need_resume_play = dev_info->a2dp_status_playing;
        }
    }
    else if (dev_info->halt_phone)
    {
		SYS_LOG_INF("halt phone");
    }
    else
    {
        dev_info->timeout_disconnected = 0;
        dev_info->need_resume_play     = 0;
    }

    if (dev_info->need_resume_play)
    {
        SYS_LOG_INF("need_resume_play");
    }

    return true;
}

static bt_status_t bt_manager_service_callback(btsrv_base_event_t event, void *param)
{
	bt_status_t ret = BT_STATUS_SUCCESS;

	SYS_LOG_DBG("event: %s",bt_manager_service_evt2str(event));

	switch (event) {
	case BTSRV_BASE_EVENT_READY:
		bt_manager_btsrv_ready();
		break;
	case BTSRV_BASE_EVENT_REQ_HIGH_PERFORMANCE:
		bt_manager_aal_request_high_preformance();
		break;
	case BTSRV_BASE_EVENT_RELEASE_HIGH_PERFORMANCE:
		bt_manager_aal_release_high_preformance();
		break;
  
	default:
		break;
	}

	return ret;
}



int bt_manager_br_get_link_status(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bool tws_pawr_connected = false;
	uint8_t tws_pawr_role = TWS_PAWR_ROLE_NONE;
	uint8_t link_status = bt_manager->bt_state;

#ifdef CONFIG_BT_PAWR
	tws_pawr_connected = bt_manager_tws_pawr_is_connected();
	if (tws_pawr_connected){
		tws_pawr_role = bt_manager_tws_pawr_get_role();
	}
#endif

	if (tws_pawr_role == TWS_PAWR_ROLE_SECONDARY){
		link_status &= ~BT_LINK_STATUS_WAIT_CONNECT;
		link_status &= ~BT_LINK_STATUS_PAIR_MODE;
		link_status &= ~BT_LINK_STATUS_RECONNECT;
	}

	return link_status;
}

int bt_manager_get_connected_dev_num(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	return bt_manager->connected_phone_num;
}

int bt_manager_set_link_status(int status_bit, int set)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	int _set = set;
    uint8_t old_link_status = bt_manager->bt_state;

	switch (status_bit) {
		case BT_LINK_STATUS_CONNECTED:
		{
			if (set){
				bt_manager->connected_phone_num++;
	        	bt_manager_check_phone_connected();
			}else{
				if (bt_manager->connected_phone_num > 0) {
					bt_manager->connected_phone_num--;
				} 
				bt_manager_start_wait_connect();
			}

			if(bt_manager->connected_phone_num > 0){
				_set = 1;
			}
			break;
		}
		default:
			break;
	}


	if (_set){
		bt_manager->bt_state |= status_bit;
	}else{

		bt_manager->bt_state &= ~status_bit;
	}

    if(bt_manager->bt_state != old_link_status){
		SYS_LOG_INF("%s %s(%x): %x->%x ", (set? "set": "clear"), bt_manager_link_status2str(status_bit), 
			status_bit, old_link_status, bt_manager->bt_state);
    }

	return 0;
}

static void wait_connect_work_callback(void* param, bt_manager_timer_id_t timer_id)
{
    bt_manager_end_wait_connect();
}


static void pair_mode_work_callback(void* param, bt_manager_timer_id_t timer_id)
{
    struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	bt_manager->pair_mode_work_valid = false;

    if((bt_manager->pair_mode_state != BT_PAIR_MODE_STATE_NONE) &&
		(bt_manager->pair_mode_state != BT_PAIR_MODE_RUNNING)){
	    bt_manager_enter_pair_mode_ex();
    }
    else{
        bt_manager_br_end_pair_mode();
    }
}


static void clear_paired_list_work(void* param, bt_manager_timer_id_t timer_id)
{
    struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	bt_manager->clear_paired_list_work_valid = false;

    if(bt_manager->clear_paired_list_state != BT_CLEAR_PAIRED_LIST_NONE){
	    bt_manager_clear_paired_list_ex();
    }
}

static void bt_manager_set_bt_drv_param(void)
{
	btdrv_init_param_t param;
	bt_manager_base_config_t *cfg = bt_manager_get_base_config();

	memset(&param, 0, sizeof(btdrv_init_param_t));

	param.set_hosc_cap = (cfg->default_hosc_capacity != 0xFF)? 1: 0;
	param.hosc_capacity = cfg->default_hosc_capacity;

	param.bt_max_rf_tx_power = cfg->bt_max_rf_tx_power;
	if (param.bt_max_rf_tx_power != 0xff){
		param.set_max_rf_power = 1;
	}
	
	param.ble_rf_tx_power = cfg->ble_rf_tx_power;
	if (param.ble_rf_tx_power != 0xff){
		param.set_ble_rf_power = 1;
	}

	param.btc_debug_log = cfg->btc_debug_log;
	param.btc_debug_signal = cfg->btc_debug_signal;	

	memcpy(param.bt_addr, cfg->bt_address, 6);

	int len = MIN(sizeof(param.bt_name),strlen(cfg->bt_device_name));
	if (len > 0)
	{
        memcpy(param.bt_name, cfg->bt_device_name,len);
	}

	SYS_LOG_INF("btc_core(%d), btc0(%d),btc1(%d)",param.btc_main_core, param.btc0_work_mode, param.btc1_work_mode);

	btdrv_set_init_param(&param);
}

static void bt_manager_check_enter_bqb(void)
{
#ifdef CONFIG_BT_CTRL_BQB
	bt_manager_base_config_t *cfg_base = bt_manager_get_base_config();

	if (cfg_base->bqb_test_mode != DISABLE_TEST){
		//sys_wake_lock(FULL_WAKE_LOCK);
	}

	if (cfg_base->bqb_test_mode == DUT_TEST) {
		SYS_LOG_INF("Enter BQB: DUT_TEST");		
		bqb_init(0, 0);
	} else if (cfg_base->bqb_test_mode == LE_TEST) {
		SYS_LOG_INF("Enter BQB: LE_TEST");
		bqb_init(0, 1);
	}else if (cfg_base->bqb_test_mode == DUT_LE_TEST){
		SYS_LOG_INF("Enter BQB: DUT_LE_TEST");		
		bqb_init(0, 2);
	}
#endif
}




int bt_manager_init(bt_manager_event_callback_t event_callback)
{
	int ret = 0;
	struct bt_manager_context_t *bt_manager = bt_manager_get_context();
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	bt_manager_base_config_t *cfg_base = bt_manager_get_base_config();
	btsrv_base_init_param_t stack_param;
	
    if(bt_manager->inited || bt_manager->cur_bqb_mode){
		SYS_LOG_INF("init:%d, %d\n",bt_manager->inited, bt_manager->cur_bqb_mode);
        return 0;
    }

	memset(bt_manager, 0, sizeof(struct bt_manager_context_t));
	bt_manager->event_callback = event_callback;

	bt_manager->support_device_num = bt_manager_config_connect_phone_num();
	if (cfg_feature->sp_tws)
	{
		bt_manager->support_device_num++; 	
	}

	bt_manager_check_mac_name();
	bt_manager_set_bt_drv_param();
	if (cfg_base->bqb_test_mode != DISABLE_TEST)
	{
		bt_manager_check_enter_bqb();
		bt_manager->cur_bqb_mode = 1;
		return 0;
	}

	if (cfg_base->fcc_test_mode){
		fcc_init(0);
		bt_manager->cur_fcc_mode = 1;
		return 0;
	}

	if (cfg_base->srrc_test_mode){
		srrc_init(0);
		bt_manager->cur_srrc_mode = 1;
		return 0;
	}

	if (cfg_base->ns_test_mode){
		nst_init(0);
		bt_manager->cur_nst_mode = 1;
		return 0;
	}

	if (cfg_base->factory_test_mode) {
		factory_test_init(0);
		bt_manager->cur_factory_mode = 1;
		return 0;
	}

	bt_manager_audio_base_init();
	bt_manager_timer_module_init();
	bt_manager_init_dev_volume();

	bt_manager->wait_connect_work =  bt_manager_timer_create(wait_connect_work_callback, NULL);
	bt_manager->pair_mode_work =  bt_manager_timer_create(pair_mode_work_callback, NULL);
	bt_manager->clear_paired_list_work =  bt_manager_timer_create(clear_paired_list_work, NULL);
	bt_manager->role_switch_work =  bt_manager_timer_create(role_switch_work, NULL);
	bt_manager->phone_volume_timer =  bt_manager_timer_create(phone_volume_notify_timer, NULL);

	bt_manager->bt_state = BT_LINK_STATUS_NONE;

	auto_reconnect_init();

	btif_audio_register_processer();

	stack_param.max_pair_list_num = cfg_feature->max_pair_list_num;
	stack_param.bt_version = 0x0C;				/* Bt verson 5.3 */
	stack_param.bt_sub_version = 0x0001;
	stack_param.classOfDevice = bt_manager_config_bt_class();
	memcpy(stack_param.bt_device_id, bt_manager_config_get_device_id(), sizeof(stack_param.bt_device_id));
	if (btif_start(&stack_param, bt_manager_service_callback) != BT_STATUS_SUCCESS){
		SYS_LOG_ERR("btsrv start error\n");
		ret = -EACCES;
		goto bt_start_err;
	}

	bt_manager_tws_init();

#ifdef CONFIG_BT_HFP_HF
	bt_manager_hfp_init();
	bt_manager_hfp_sco_init();
#endif

#ifdef CONFIG_BT_HFP_AG
	bt_manager_hfp_ag_init();
#endif

	SYS_LOG_INF(":success\n");
    bt_manager->inited = 1;	
	
	return 0;

bt_start_err:
	return ret;
}

void bt_manager_deinit(void)
{
	int time_out = 0;
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	if (bt_manager->cur_bqb_mode == 1 ){
#ifdef CONFIG_BT_CTRL_BQB		
		bqb_deinit();
#endif
		bt_manager->cur_bqb_mode = 0;		
		return;
	}
	
	if (bt_manager->cur_fcc_mode == 1 ){
		fcc_deinit();
		bt_manager->cur_fcc_mode = 0;		
		return;
	}

	if (bt_manager->cur_srrc_mode == 1 ){
		srrc_deinit();
		bt_manager->cur_srrc_mode = 0;		
		return;
	}	

	if (bt_manager->cur_nst_mode){
		nst_deinit();
		bt_manager->cur_nst_mode = 0;
		return;
	}

	if (bt_manager->cur_factory_mode) {
		factory_test_deinit();
		bt_manager->cur_factory_mode = 0;
		return;
	}

	if (!bt_manager->inited){	
		return;
	}

	SYS_LOG_INF("start\n");
	
	bt_manager->bt_ready = 0;
#ifdef CONFIG_BT_BLE
	bt_manager_ble_deinit();
#endif	
	bt_manager_umr_stop();
	bt_manager_lea_exit();
	bt_manager_timer_delete(bt_manager->wait_connect_work);
	bt_manager_timer_delete(bt_manager->pair_mode_work);
	bt_manager_timer_delete(bt_manager->clear_paired_list_work);
	bt_manager_timer_delete(bt_manager->phone_volume_timer);
	
	btif_br_conn_scan_enable(BT_GAP_SCAN_DISABLED, NULL);

	auto_reconnect_stop(STOP_AUTO_RECONNECT_ALL);
	btif_br_disconnect_by_type(BTSRV_BR_CONN_DEVICE_ALL);

	while (btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_ALL) && time_out++ < 500) {
		os_sleep(10);
	}

	SYS_LOG_INF("stop profiles...");
#ifdef CONFIG_BT_SPP
	bt_manager_spp_profile_stop();
#endif

	bt_manager_a2dp_profile_stop();
	bt_manager_avrcp_profile_stop();
#ifdef CONFIG_BT_HFP_HF
	bt_manager_hfp_profile_stop();
	bt_manager_hfp_sco_stop();
#endif

#ifdef CONFIG_BT_HFP_AG
	bt_manager_hfp_ag_profile_stop();
#endif

#ifdef CONFIG_BT_HID
	bt_manager_hid_profile_stop();
#endif

	bt_manager_tws_deinit();

	btif_br_conn_stop();

	bt_manager_save_dev_volume();
	bt_manager_paired_info_deinit();
	bt_manager_timer_module_deinit();
	bt_manager_link_adjust_deinit();
#if 0
	btif_disable_service();
#else
	btif_stop();
#endif

	bt_manager_property_flush_req(NULL);

	SYS_LOG_INF("done");
	bt_manager->inited = 0; 

}

bool bt_manager_is_ready(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	return (bt_manager->bt_ready == 1);
}



/* timeout disconnected
 */
bool bt_manager_is_timeout_disconnected(uint32_t reason)
{
    if (reason == 0x08 ||  // HCI_STATUS_CONNECTION_TIMEOUT
        reason == 0x04 ||  // HCI_STATUS_PAGE_TIMEOUT
        reason == 0x22 ||  // HCI_STATUS_LMP_OR_LL_RESPONSE_TIMEOUT
        reason == 0x10)    // HCI_STATUS_CONNECTION_ACCEPT_TIMEOUT_EXCEEDED
    {
        return true;
    }

    return false;
}

bool bt_manager_enter_sleep_is_allowed(void)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	int ble_wake_lock = 0;

	if(bt_manager->cur_test_mode){
		return false;
	}

	if (!bt_manager_is_ready()) {
		return true;
	}

#ifdef CONFIG_BT_BLE
	ble_wake_lock = bt_manager_get_ble_wake_lock();
#endif

	if (!btif_br_conn_link_is_idle() || 
		ble_wake_lock || 
		bt_manager_audio_le_audio_is_playing() || 
		auto_reconnect_is_runing() || 
		bt_manager_is_pair_mode()  || 
		bt_manager_tws_pawr_is_connected() ||
		bt_manager_br_get_link_status()&BT_LINK_STATUS_TWS_PAIR_SERACH)
	{
		return false;
	} else {
		return true;
	}
}




int bt_manager_set_media_share_info(uint8_t btc_id, uint8_t *data, uint16_t len)
{
	if (btc_id  == 0){
		return btdrv_send_mailbox_sync(0x01, data, len);
	}else{
		return btdrv_send_mailbox_sync(0x02, data, len);
	}
}


int bt_manager_set_mailbox_ctx(void)
{
	uint32_t mailbox_ctx_params[2];
	mailbox_ctx_params[0] = 1;
	mailbox_ctx_params[1] = (uint32_t) btdrv_get_mailbox_ctx_btcpu();
	SYS_LOG_INF("btc mailbox : 0x%x", mailbox_ctx_params[1]);
	btif_set_mailbox_ctx_to_controler(mailbox_ctx_params, ARRAY_SIZE(mailbox_ctx_params));
	return 0;
}


int bt_manager_set_big_tws_timer(uint8_t handle, uint8_t enable, uint8_t timer_id, int32_t anchor_offset_us)
{
	return btif_set_big_tws_timer(handle, enable, timer_id, anchor_offset_us);
}



int bt_manager_set_low_latency_mode(bool low_latencey)
{
	low_latency_mode = low_latencey? 1: 0;
	return 0;
}

int bt_manager_is_low_latency_mode(void)
{
	return low_latency_mode;
}


static bt_status_t bt_manager_br_conn_callback(btsrv_br_conn_evt_t evt, void* param)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_dev_info_t* info = NULL;
	bd_address_t* addr = NULL;
	bd_address_t tmp_addr;
	uint8_t reason = 0;
	uint8_t bt_manager_evt = 0;
	SYS_LOG_INF("evt: %s", bt_manager_link_evt2str(evt));
	switch (evt) {
		case BTSRV_BR_CONN_EVT_INQUIRY_ENABLE_CFM:
		case BTSRV_BR_CONN_EVT_INQUIRY_COMPLETE_IND:
			break;
		case BTSRV_BR_CONN_EVT_INQUIRY_RESULT_IND:
		{
			btsrv_br_conn_evt_inquiry_result_ind_t* result_ind = param;
			uint8_t i;
			char name [32] = {0};
			for (i = 0; i < result_ind->data_count; i++) {
				if (BT_DATA_NAME_SHORTENED == result_ind->data[i].type ||
					BT_DATA_NAME_COMPLETE == result_ind->data[i].type) {
					uint32_t len = (result_ind->data[i].data_len - 1) > 31 ? 31 : result_ind->data[i].data_len;
					memcpy(name, result_ind->data[i].data, len);
					break;
				}
			}
			SYS_LOG_INF("addr: %X:%X:%X:%X:%X:%X, RSSI: %d, Name: %s", result_ind->addr->val[0],result_ind->addr->val[1],result_ind->addr->val[2],
					result_ind->addr->val[3],result_ind->addr->val[4],result_ind->addr->val[5],result_ind->rssi, name);
			break;
		}
		case BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM:
		{
			btsrv_br_conn_evt_scan_cfm_t* scan_cfm = (btsrv_br_conn_evt_scan_cfm_t*)param;
			SYS_LOG_INF("Scan Cfm: statue: %d, enable: %d", scan_cfm->status, scan_cfm->enable);
			bt_manager_scan_update(scan_cfm->enable);
			break;
		}
		case BTSRV_BR_CONN_EVT_CONNECT_REQ_IND:
		{
			int i = 0;
			struct autoconn_info auto_info[BT_MANAGER_SAVE_AUTOCONN_NUM];
			btsrv_br_conn_evt_connect_req_ind_t* req_ind = (btsrv_br_conn_evt_connect_req_ind_t*)param;
			bt_manager_get_auto_reconnect_info(auto_info, BT_MANAGER_SAVE_AUTOCONN_NUM);
			for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
				if (auto_info[i].addr_valid && !memcmp(&auto_info[i].addr, &req_ind->addr, sizeof(bt_addr_t))) {
					break;
				}
			}

			if (i == BT_MANAGER_SAVE_AUTOCONN_NUM) {
				SYS_LOG_INF("New connect request\n");
			} else {
				SYS_LOG_INF("connect request\n");
			}
			info = bt_manager_add_dev_info((bd_address_t*)req_ind->addr, 0); 
			if (info){
				info->dev_type = BT_GAP_CONN_TYPE_BR;
				info->acl_requested = 1;
				return BT_STATUS_SUCCESS;
			} else {
				return BT_STATUS_DISALLOW;
			}
			break;
		}
		case BTSRV_BR_CONN_EVT_CONNECT_CFM:
		{
			btsrv_br_conn_evt_connect_cfm_t* conn_cfm = (btsrv_br_conn_evt_connect_cfm_t*)param;
			addr = (bd_address_t*)conn_cfm->addr;
			if (conn_cfm->status == BT_STATUS_SUCCESS) {
				bt_manager_evt = BT_LINK_EV_ACL_CONNECTED;
			} else if (conn_cfm->status == BT_STATUS_TIMEOUT) {
				bt_manager_evt = BT_LINK_EV_ACL_CONNECTED_TIMEOUT;
				break;
			} else {
				bt_manager_evt = BT_LINK_EV_ACL_CONNECTED_FAILED;
				break;
			}
			info = bt_manager_add_dev_info((bd_address_t*)conn_cfm->addr, conn_cfm->acl_handle);
			if (info){
				info->dev_type = BT_GAP_CONN_TYPE_BR;
				info->acl_connected = 1;
				bt_manager->connected_acl_num++;
				btif_br_conn_read_remote_name(conn_cfm->addr);
				bt_manager_aal_request_high_preformance();
				bt_manager_paired_info_update();
			}
			break;
		}
		case BTSRV_BR_CONN_EVT_DISCONNECT_IND:
		{
			btsrv_br_conn_evt_disconnect_ind_t* disc_ind = (btsrv_br_conn_evt_disconnect_ind_t*)param;
			SYS_LOG_INF("CONN_EVT_DISCONNECT_IND  hdl:%x, reason: %x", disc_ind->acl_handle, disc_ind->status);
			bt_manager_aal_release_high_preformance();
			bt_manager_evt = BT_LINK_EV_ACL_DISCONNECTED;
			reason = disc_ind->status;

			struct bt_audio_disconn_report report; 
			report.handle = disc_ind->acl_handle;
			report.reason = disc_ind->status;
			bt_manager->connected_acl_num++;
			info = bt_manager_get_dev_info(disc_ind->acl_handle);
			if (!info) {
				SYS_LOG_ERR("No this device");
				return BT_STATUS_SUCCESS;
			}
			info->acl_connected = 0;

			memcpy(&tmp_addr,&info->addr, sizeof(bd_address_t));
			addr = &tmp_addr;
			if (disc_ind->status == BT_STATUS_LINKKEY_MISS) {
				bt_manager_auto_connection_clear_device(&info->addr);
				extern void auto_reconnect_stop_device(bd_address_t *addr);
				auto_reconnect_stop_device(&info->addr);
			}
			bt_manager_on_acl_disconnected(info, disc_ind->status);
			bt_manager_notify_disconnected(info, disc_ind->status);
			bt_manager_audio_conn_event(BTEV_DISCONNECTED,&report, sizeof(report));
			bt_manager_free_dev_info(info);
			auto_reconnect_check_clear_list();
			break;
		}
		case BTSRV_BR_CONN_EVT_READ_REMOTE_NAME_CFM:
		{
			btsrv_br_conn_evt_read_remote_name_cfm_t* name_cfm = (btsrv_br_conn_evt_read_remote_name_cfm_t*)param;
			SYS_LOG_INF("Read Name: %d, len: %d, name: %s", name_cfm->status, name_cfm->len, name_cfm->name);
			info = bt_manager_find_dev_info((bd_address_t*)name_cfm->addr);
			if (!info) {
				SYS_LOG_ERR("No this device");
				return BT_STATUS_SUCCESS;
			}

			uint8_t num = btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_PHONE);
			if(bt_manager_le_audio_is_connected() && (num > 1) && 
				btif_tws_is_dev_connect(name_cfm->addr, name_cfm->name)){
				SYS_LOG_INF("leaudio_is_connected,phone:%d", num);
				btif_br_disconnect(info->hdl);
				return BT_STATUS_SUCCESS;
			}

			memcpy(info->name, name_cfm->name, name_cfm->len);
			bt_manager_audio_conn_event(BTEV_CONNECTED, &info->hdl,sizeof(info->hdl));
			bt_mgr_check_role(info);
			addr = (bd_address_t*)name_cfm->addr;
			bt_manager_evt = BT_LINK_EV_GET_NAME;
			break;
		}
		case BTSRV_BR_CONN_EVT_ROLE_CHANGE_IND:
		{
			btsrv_br_conn_evt_role_change_ind_t* role_chg_ind = (btsrv_br_conn_evt_role_change_ind_t*)param;
			info = bt_manager_get_dev_info(role_chg_ind->acl_handle);
			if (!info) {
				SYS_LOG_ERR("No this device");
				return BT_STATUS_SUCCESS;
			}
			info->dev_role = role_chg_ind->role;
			bt_manager_evt = BT_LINK_EV_ROLE_CHANGE;
			addr = &info->addr;
			SYS_LOG_INF("role change %s\n",role_chg_ind->role ? "slave" : "master");
			break;
		}
		case BTSRV_BR_CONN_EVT_SECURITY_CHANGED_IND:
		{
			btsrv_br_conn_evt_security_changed_ind_t* sec_chg_ind = (btsrv_br_conn_evt_security_changed_ind_t*)param;
			info = bt_manager_get_dev_info(sec_chg_ind->acl_handle);
			if (!info) {
				SYS_LOG_ERR("No this device");
				return BT_STATUS_SUCCESS;
			}			
			bt_mgr_check_role(info);
			addr = &info->addr;
			bt_manager_evt = BT_LINK_EV_SECURITY_CHANGED;
			break;
		}

		default:
			SYS_LOG_INF("unknown evt: %d", evt);
			return BT_STATUS_SUCCESS;
	}

	if (bt_manager_evt == BT_LINK_EV_ACL_DISCONNECTED){
		uint8_t in_auto_reconnect = !auto_reconnect_on_acl_disconnected(addr, reason);

		auto_reconnect_proc_link_event(bt_manager_evt, addr, 0);

		if(!in_auto_reconnect){
			bt_manager_reconnect_by_disconnected(addr,reason);
		}

		if (BT_STATUS_LINKKEY_MISS == reason && !bt_manager_get_connected_dev_num()){
			bt_manager_start_wait_connect();
		}
	}else{
		auto_reconnect_proc_link_event(bt_manager_evt, addr, 0);
	}

	return BT_STATUS_SUCCESS;
}

void bt_manager_enable_sniff(bool enable)
{
	SYS_LOG_INF("sniff %d\n", enable);
	btif_br_conn_global_sniff_enable(enable, NULL);
}

void bt_manager_dump_info(void)
{
	int i;
    struct bt_manager_context_t *bt_manager = bt_manager_get_context();

	printk("Bt manager info\n");
	printk("num %d, tws_mode %d, bt_state 0x%x, playing %d\n", bt_manager->connected_phone_num,
		bt_manager->tws_mode, bt_manager->bt_state, (bt_manager_a2dp_get_status() == BT_MEDIA_STATUS_PLAYING));
	for (i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].used) {
			printk("Dev hdl 0x%x name %s, tws %d snoop role %d notify_connected %d\n",
				bt_manager->dev[i].hdl, bt_manager->dev[i].name, bt_manager->dev[i].is_tws,
				bt_manager->dev[i].snoop_role, bt_manager->dev[i].notify_connected);
			printk("\t a2dp %d avrcp %d hf %d spp %d hid %d\n", bt_manager->dev[i].a2dp_connected,
				bt_manager->dev[i].avrcp_connected, bt_manager->dev[i].hfp_connected,
				bt_manager->dev[i].spp_connected, bt_manager->dev[i].hid_connected);
		}
	}

	printk("\n");
	auto_reconnect_dump_info();
	btif_dump_service_info();

	bt_manager_audio_dump_info();

#ifdef CONFIG_BT_BLE
	bt_manager_ble_dump_info();
#endif
}


