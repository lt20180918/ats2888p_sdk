/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define SYS_LOG_DOMAIN "autoconn"

#include "bt_manager_internal.h"


enum btsrv_tws_reconnect_mode_e {
    BTSRV_TWS_RECONNECT_NONE          = 0x0000,
    BTSRV_TWS_RECONNECT_AUTO_PAIR     = 0x0001,
    BTSRV_TWS_RECONNECT_FAST_PAIR     = 0x0002,
};


auto_reconnect_context_t  auto_reconnect_context;

static void auto_reconnect_update_monitor(bd_address_t *addr, uint8_t type);
static void auto_reconnect_update_state(bd_address_t *addr, uint8_t event);
static void auto_reconnect_monitor_profile_start(int32_t duration, int32_t period);
static void auto_reconnect_monitor_profile_stop(void);
static void auto_reconnect_add_monitor(bd_address_t *addr);


int auto_reconnect_is_acl_connected(bd_address_t* bd_addr)
{
	bt_manager_dev_info_t * dev_info = bt_manager_find_dev_info(bd_addr);

    if (dev_info != NULL)
    {
        return dev_info->acl_connected;
    }
    
    return 0;
}


bool auto_reconnect_on_acl_disconnected(bd_address_t* bd_addr, uint8_t reason)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	int i;
    bool ret = true;
	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++){
		if(reconnect->dev_info[i].addr_valid){
			if (!memcmp(&reconnect->dev_info[i].addr, bd_addr, sizeof(bd_address_t)))
			{
			    reconnect->dev_info[i].last_reason = reason;
			    
			    if ((reason == BT_HCI_ERR_REMOTE_USER_TERM_CONN) ||
			        (reason == BT_HCI_ERR_CONN_ALREADY_EXISTS)   ||
			        (reason == BT_HCI_ERR_LOCALHOST_TERM_CONN)   ||
			        (reason == BT_HCI_ERR_REMOTE_LOW_RESOURCES))
			    {
                    reconnect->dev_info[i].reason_times++;
                    if(reconnect->dev_info[i].reason_times >= 3){
                        ret = true;
                    }
                    else{
    					ret = false;
                    }
                } else {
                    reconnect->dev_info[i].reason_times = 0;
                }
            }
		}
	}

    return ret;
}




void auto_reconnect_ctrl_disconnect(bd_address_t* bd_addr)
{
    bt_manager_dev_info_t*  dev_info = bt_manager_find_dev_info(bd_addr);
    
    if (dev_info != NULL &&
        dev_info->acl_connected)
    {
		btif_br_disconnect(dev_info->hdl);
    }
}

void auto_reconnect_br_connecting(bool connect)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	reconnect->reconnect_br_connect = connect? 1: 0;
}


static void auto_reconnect_update_performance_req(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	uint8_t need_high;

	bool server_high_performance = false;

	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	for (uint8_t i = 0; i < MAX_MGR_DEV; i++) {
		if (bt_manager->dev[i].acl_connected) {
			uint32_t state = btif_br_conn_get_connected_profile_state(bt_manager->dev[i].hdl);
			if (state == 0){
				server_high_performance = true;
				break;
			}
		}
	}

	if (server_high_performance || reconnect->reconnect_req_high_performance) {
		need_high = 1;
	} else {
		need_high = 0;
	}

	if (need_high && !reconnect->curr_req_performance) {
		reconnect->curr_req_performance = 1;
		SYS_LOG_INF("req high\n");
		bt_manager_aal_request_high_preformance();
	} else if (!need_high && reconnect->curr_req_performance) {
		reconnect->curr_req_performance = 0;
		SYS_LOG_INF("release high\n");
		bt_manager_aal_release_high_preformance();
	}
}




void auto_reconnect_stop(int mode)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	int i;

	SYS_LOG_INF("mode:%d",mode);
	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
        if((mode & STOP_AUTO_RECONNECT_PHONE) != 0){
            if (reconnect->dev_info[i].addr_valid
                && (reconnect->dev_info[i].tws_mode == BTSRV_TWS_RECONNECT_NONE)){
                if(reconnect->dev_info[i].state == AUTOCONN_STATE_BASE_CONNECTING){
                    btif_br_connect_cancel((bt_addr_t*)&reconnect->dev_info[i].addr);
                }

                memset(&reconnect->dev_info[i], 0, sizeof(auto_reconnect_dev_info_t));
            }
			auto_reconnect_br_connecting(false);
        }
	}

	SYS_LOG_INF("mode:%d",mode);

    if((mode & STOP_AUTO_RECONNECT_ALL) == STOP_AUTO_RECONNECT_ALL){
        bt_manager_timer_stop(reconnect->auto_conn_timer);
        reconnect->reconnect_req_high_performance = 0;
		bt_manager_set_link_status(BT_LINK_STATUS_RECONNECT, 0);
	
		reconnect->curr_dev_info = NULL;
        auto_reconnect_update_performance_req();
    }
	
	bt_manager_update_scan_mode();
}

void auto_reconnect_stop_device(bd_address_t *addr)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	int i;

	if(!addr){
		return;
	}

    for (i = 0; i < BTMGR_AUTOCONN_NUM; i++){
        if(reconnect->dev_info[i].addr_valid && 
			!memcmp(&reconnect->dev_info[i].addr,addr,sizeof(bd_address_t))){
			
            if(reconnect->dev_info[i].tws_mode == BTSRV_TWS_RECONNECT_NONE){
                if(reconnect->dev_info[i].state == AUTOCONN_STATE_BASE_CONNECTING){
                    btif_br_connect_cancel((bt_addr_t*)&reconnect->dev_info[i].addr);
                }
            }
		
            memset(&reconnect->dev_info[i], 0, sizeof(auto_reconnect_dev_info_t));
            break;
        }
    }
	bt_manager_update_scan_mode();
}


void auto_reconnect_check_clear_list()
{
	int count = 0;
	struct bt_manager_context_t* context = bt_manager_get_context();
	if (!context->wait_clear_paired_info) {
		return;
	}

	context->wait_clear_paired_info = 0;
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		bt_manager_dev_info_t* dev = &context->dev[i];
		if (dev->acl_connected && dev->dev_type == BT_TYPE_BR) {
			count++;
		}
	}
}


int auto_reconnect_clear_list(int mode)
{
	auto_reconnect_stop(STOP_AUTO_RECONNECT_ALL);
	int count = 0;
	struct bt_manager_context_t* context = bt_manager_get_context();
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		bt_manager_dev_info_t* dev = &context->dev[i];
		if (dev->acl_connected && dev->dev_type == BT_TYPE_BR) {
			count++;
		}
	}

	if (count) {
		btif_br_disconnect_by_type(mode);
		context->wait_clear_paired_info = 1;
	} else {
		bt_manager_clear_paired_info(mode);
	}
	bt_manager_update_scan_mode();
	return 0;
}

static void auto_reconnect_restart(int32_t duration, int32_t period)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	SYS_LOG_INF("%d, %d", duration, period);
	bt_manager_timer_restart(reconnect->auto_conn_timer, duration, period);
	
	reconnect->reconnect_req_high_performance = 1;
	bt_manager_set_link_status(BT_LINK_STATUS_RECONNECT, 1);

	auto_reconnect_update_performance_req();
}

void auto_reconnect_proc_link_event(uint8_t event, bd_address_t* bd_addr, uint8_t param)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	bool    scan_update = false;
	bool    is_pending  = false;

	SYS_LOG_INF("event:%d %x:%x:%x:%x:%x:%x", 
		event,
		bd_addr->val[5],bd_addr->val[4],bd_addr->val[3],
		bd_addr->val[2],bd_addr->val[1],bd_addr->val[0]);

    if (event == BT_LINK_EV_ACL_CONNECTED ||
        event == BT_LINK_EV_GET_NAME)
    {
        is_pending = true;
    }
    
    if (reconnect->connect_is_pending != is_pending)
    {
        reconnect->connect_is_pending = is_pending;
        scan_update = true;
        bt_manager_update_scan_mode();
    }
    
	switch (event) {
	case BT_LINK_EV_GET_NAME:
	{
		bt_manager_dev_info_t*	dev_info = bt_manager_find_dev_info(bd_addr);
		if (dev_info && !dev_info->is_tws && dev_info->acl_requested)
		{
			/*phone request connected and get name finish,  try to connect profile.*/
			auto_reconnect_add_monitor(bd_addr);
		}
	}
	case BT_LINK_EV_ACL_CONNECTED_TIMEOUT:
	case BT_LINK_EV_TWS_CONNECTED:
		auto_reconnect_update_state(bd_addr, event);
		break;

	case BT_LINK_EV_ACL_CONNECTED:
		auto_reconnect_update_state(bd_addr, event);
		bt_manager_update_scan_mode();
		break;
    case BT_LINK_EV_TWS_CONNECTED_TIMEOUT:
        btif_tws_disconnect(NULL, BT_HCI_ERR_CONN_TIMEOUT);
		auto_reconnect_update_state(bd_addr, event);
		break;

	case BT_LINK_EV_ACL_CONNECTED_FAILED:		
	case BT_LINK_EV_ACL_DISCONNECTED:
	case BT_LINK_EV_HFP_DISCONNECTED:
	case BT_LINK_EV_A2DP_DISCONNECTED:
	case BT_LINK_EV_AVRCP_DISCONNECTED:
	case BT_LINK_EV_HID_DISCONNECTED:
		auto_reconnect_update_state(bd_addr, event);
		auto_reconnect_update_monitor(bd_addr, event);
		bt_manager_update_scan_mode();
		break;

	case BT_LINK_EV_HFP_CONNECTED:
	case BT_LINK_EV_A2DP_CONNECTED:
	case BT_LINK_EV_AVRCP_CONNECTED:
	case BT_LINK_EV_HID_CONNECTED:
		auto_reconnect_update_state(bd_addr, event);
		auto_reconnect_update_monitor(bd_addr, event);
        if (scan_update) {
            bt_manager_update_scan_mode();
        }
		break;

	case BT_LINK_EV_SPP_DISCONNECTED:
	case BT_LINK_EV_PBAP_DISCONNECTED:
		bt_manager_update_scan_mode();
		break;
	case BT_LINK_EV_SECURITY_CHANGED:
		auto_reconnect_add_monitor(bd_addr);
		break;
	case BT_LINK_EV_LINKKEY_MISS:
		auto_reconnect_stop_device(bd_addr);
		break;
	default:
		break;
	}

	auto_reconnect_update_performance_req();
}

static void auto_reconnect_update_state(bd_address_t *addr, uint8_t event)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
    auto_reconnect_dev_info_t* curr_dev_info = NULL;
	uint8_t i;
	uint8_t index = BTMGR_AUTOCONN_NUM;
	uint8_t wait_reconn_dev_cnts = 0;

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		curr_dev_info = &reconnect->dev_info[i];
		if (curr_dev_info->addr_valid &&
			!memcmp(&(curr_dev_info->addr), addr, sizeof(bd_address_t))) {
			index = i;
			break;
		}

		if(curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_AUTO_PAIR){
            if(!memcmp(&curr_dev_info->addr.val[3], &(addr->val[3]), 3)){
			    index = i;
                break;
            }
		}
	}

	if (index == BTMGR_AUTOCONN_NUM) {
		return;
	}

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++){
		if (reconnect->dev_info[i].addr_valid){
			wait_reconn_dev_cnts ++;
		}
	}

	curr_dev_info = &reconnect->dev_info[index];

	switch (event) {
	case BT_LINK_EV_ACL_CONNECTED:
		if (curr_dev_info->state < AUTOCONN_STATE_BASE_CONNECTED) {
			curr_dev_info->state = AUTOCONN_STATE_BASE_CONNECTED;
		}
		curr_dev_info->last_begin_time = os_uptime_get_32();

		if (index == reconnect->connecting_index) {
			/* After base connected, wait get name finish to trigger next step, set get name time */
            if(curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_NONE){
                auto_reconnect_restart(AUTOCONN_GET_NAME_TIME, 0);
            }
            else{
                auto_reconnect_restart(AUTOCONN_TWS_WAIT_ROLE, 0);
            }
		}

		auto_reconnect_br_connecting(false);
		curr_dev_info->first_reconnect = 0;
		break;

	case BT_LINK_EV_ACL_DISCONNECTED:
		curr_dev_info->state = AUTOCONN_STATE_IDLE;

        /* stop reconnection when some reason disconnected
         */
		if (curr_dev_info->reason_times >= 3)
		{
		    SYS_LOG_INF("%d, TERMINATE 0x%x", index, curr_dev_info->last_reason);
		    curr_dev_info->state = AUTOCONN_STATE_END;
		}

		if (index == reconnect->connecting_index)
		{	        
            /* reconnect times out?
             */
			if (curr_dev_info->reason_times == 0 &&
			    curr_dev_info->base_try != 0 &&
			    curr_dev_info->base_reconnect_times >= curr_dev_info->base_try)
			{
			    SYS_LOG_INF("%d, TIMES_OUT %d", index, curr_dev_info->base_try);
				curr_dev_info->state = AUTOCONN_STATE_END;
			}

            /* switch reconnect device quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}

		auto_reconnect_br_connecting(false);
		break;

	case BT_LINK_EV_GET_NAME:
        if((curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_AUTO_PAIR)
		    || (curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_FAST_PAIR)){
            curr_dev_info->state = AUTOCONN_STATE_TWS_ROLE_CONFIRM;

            if (index == reconnect->connecting_index)
                auto_reconnect_restart(AUTOCONN_TWS_WAIT_ROLE, 0);
			break;
        }

		if (curr_dev_info->state < AUTOCONN_STATE_PROFILE_CONNETING) {
			curr_dev_info->state = AUTOCONN_STATE_PROFILE_CONNETING;
            /* reset current reconnect profile */
            curr_dev_info->curr_connect_profile = AUTOCONN_PROFILE_IDLE;
            curr_dev_info->profile_reconnect_times = 0;
		}

		if (index == reconnect->connecting_index) {
		    /* start connect profile quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}
		break;

    case BT_LINK_EV_TWS_CONNECTED:
        /* TWS device reconnect complete */
        curr_dev_info->state = AUTOCONN_STATE_END;
        
		if (index == reconnect->connecting_index)
		{
            /* switch reconnect device quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}
        break;
        
	case BT_LINK_EV_TWS_CONNECTED_TIMEOUT:
	    curr_dev_info->state = AUTOCONN_STATE_IDLE;
	    
		if (index == reconnect->connecting_index)
	    {	        
            /* reconnect times out?
             */
			if (curr_dev_info->base_try != 0 &&
			    curr_dev_info->base_reconnect_times >= curr_dev_info->base_try)
			{
			    SYS_LOG_INF("%d, TIMES_OUT %d", index, curr_dev_info->base_try);
				curr_dev_info->state = AUTOCONN_STATE_END;
			}

            /* switch reconnect device quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}
		break;

	case BT_LINK_EV_ACL_CONNECTED_FAILED:
        /* let timeout continue process */
        if (!reconnect->reconnect_br_connect)
            break;

        if (index == reconnect->connecting_index)
        {
            /* reconnect phone device fail by some reason, unnormal page timeout?
             */
	        if (wait_reconn_dev_cnts < 2 && 
	            curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_NONE &&
	            curr_dev_info->state == AUTOCONN_STATE_BASE_CONNECTING &&
	            curr_dev_info->base_reconnect_times > 0 &&
	            os_uptime_get_32() - curr_dev_info->last_begin_time < curr_dev_info->reconnect_phone_timeout * 100 / 2)
	        {
                btif_br_connect_cancel((bt_addr_t*)&curr_dev_info->addr);

                /* retry to connect ACL link later, not wait reconnect interval
                 */
                curr_dev_info->base_reconnect_times -= 1;
                curr_dev_info->state = AUTOCONN_STATE_PHONE_CONNECTING;
                
				auto_reconnect_br_connecting(false);
                bt_manager_update_scan_mode();

                auto_reconnect_restart(1000, 0);
                break;
	        }
        }
        /* let timeout continue process */
    
	case BT_LINK_EV_ACL_CONNECTED_TIMEOUT:
	    curr_dev_info->state = AUTOCONN_STATE_IDLE;
	    curr_dev_info->first_reconnect = 0;
	    
        if (curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_NONE)
        {
            btif_br_connect_cancel((bt_addr_t*)&curr_dev_info->addr);
        }
        else if (reconnect->reconnect_br_connect)
        {
            btif_tws_cancel_auto_connect();
        }
        else if (btif_tws_is_in_pair_seraching())
        {
            btif_tws_end_pair();
        }

		if (index == reconnect->connecting_index)
	    {	        
            /* reconnect times out?
             */
			if (curr_dev_info->base_try != 0 &&
			    curr_dev_info->base_reconnect_times >= curr_dev_info->base_try)
			{
			    SYS_LOG_INF("%d, TIMES_OUT %d", index, curr_dev_info->base_try);
				curr_dev_info->state = AUTOCONN_STATE_END;
			}

            /* switch reconnect device quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}
		
		auto_reconnect_br_connecting(false);
        bt_manager_update_scan_mode();
		break;

	case BT_LINK_EV_HFP_CONNECTED:
	case BT_LINK_EV_A2DP_CONNECTED:
	case BT_LINK_EV_AVRCP_CONNECTED:
	case BT_LINK_EV_HID_CONNECTED:
		if (curr_dev_info->state == AUTOCONN_STATE_PROFILE_CONNETING &&
			index == reconnect->connecting_index) {

			if (curr_dev_info->profile_reconnect_times > 0)
			    curr_dev_info->profile_reconnect_times -= 1;
			
			/* reconnect next profile quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}
		break;

	case BT_LINK_EV_HFP_DISCONNECTED:
	case BT_LINK_EV_A2DP_DISCONNECTED:
	case BT_LINK_EV_AVRCP_DISCONNECTED:
	case BT_LINK_EV_HID_DISCONNECTED:
		if (curr_dev_info->state == AUTOCONN_STATE_PROFILE_CONNETING &&
			index == reconnect->connecting_index)
	    {
			/* reconnect next profile quickly */
			auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
		}
		break;
	default:
		break;
	}
}


static auto_reconnect_dev_info_t *auto_reconnect_find_dev(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
    auto_reconnect_dev_info_t* curr_conn = NULL;
    
    int      index = reconnect->connecting_index;
    int      i;
    uint32_t curr_time = os_uptime_get_32();

    uint8_t  curr_addr_valid   = reconnect->dev_info[index].addr_valid;
    uint8_t  curr_tws_mode     = reconnect->dev_info[index].tws_mode;
    uint8_t  curr_reconn_times = reconnect->dev_info[index].base_reconnect_times;

    /* clear the reconnect end devices
     */
    for (i = 0; i < BTMGR_AUTOCONN_NUM; i++)
    {
        auto_reconnect_dev_info_t* p = &reconnect->dev_info[i];

        if (p->state >= AUTOCONN_STATE_END)
        {
            memset(p, 0, sizeof(auto_reconnect_dev_info_t));
        }
    }
    
    if (reconnect->dev_info[index].addr_valid)
    {
        auto_reconnect_dev_info_t* p = &reconnect->dev_info[index];
        curr_conn = p;

        /* current reconnect device need begin?
         */
        if (p->last_begin_time == 0 ||
            curr_time - p->last_begin_time >= p->base_interval * 100)
        {
            return p;
        }
    }

    /* current reconnect phone device is idle? try to switch reconnect TWS device
     */
    if (curr_addr_valid &&
        curr_tws_mode == BTSRV_TWS_RECONNECT_NONE)
    {
        for (i = 0; i < BTMGR_AUTOCONN_NUM; i++)
        {
            auto_reconnect_dev_info_t* p = &reconnect->dev_info[i];

            if (p->addr_valid &&
                p->tws_mode != BTSRV_TWS_RECONNECT_NONE)
            {
                /* reconnect TWS device need begin?
                 */
                if (p->last_begin_time == 0 ||
                    curr_time - p->last_begin_time >= p->base_interval * 100)
                {
                    reconnect->connecting_index = i;
                    
                    return p;
                }
            }
        }
    }

    /* current reconnect TWS device is idle? try to switch reconnect phone device
     */
    if (curr_addr_valid &&
        curr_tws_mode != BTSRV_TWS_RECONNECT_NONE)
    {
        for (i = 0; i < BTMGR_AUTOCONN_NUM; i++)
        {
            auto_reconnect_dev_info_t* p = &reconnect->dev_info[index];
    
            if (p->addr_valid &&
                p->tws_mode == BTSRV_TWS_RECONNECT_NONE)
            {
                /* reconnect phone device need begin?
                 */
                if (p->last_begin_time == 0 ||
                    curr_time - p->last_begin_time >= p->base_interval * 100)
                {
                    reconnect->connecting_index = index;
                    
                    return p;
                }
            }

            /* interlaced reconnect TWS and phone device
             */
            if ((curr_reconn_times % 2) != 0)
            {
                index += 1;

                if (index >= BTMGR_AUTOCONN_NUM)
                    index = 0;
            }
            else
            {
                index -= 1;

                if (index < 0)
                    index = BTMGR_AUTOCONN_NUM - 1;
            }
        }
    }

    index = reconnect->connecting_index;
    
    for (i = 0; i < BTMGR_AUTOCONN_NUM; i++)
    {
        auto_reconnect_dev_info_t* p = &reconnect->dev_info[index];

        if (p->addr_valid)
        {
            /* reconnect device need begin?
             */
            if (p->last_begin_time == 0 ||
                curr_time - p->last_begin_time >= p->base_interval * 100)
            {
                reconnect->connecting_index = index;
                
                return p;
            }
        }

        index = (index + 1) % BTMGR_AUTOCONN_NUM;
    }

    if (curr_conn != NULL)
    {
        return curr_conn;
    }

    index = reconnect->connecting_index;
    
    for (i = 0; i < BTMGR_AUTOCONN_NUM; i++)
    {
        auto_reconnect_dev_info_t* p = &reconnect->dev_info[index];

        if (p->addr_valid)
        {
            reconnect->connecting_index = index;
            
            return p;
        }

        index = (index + 1) % BTMGR_AUTOCONN_NUM;
    }

    return NULL;
}


static void autoconn_check_clear_auto_info(uint8_t clear_type)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	uint8_t i;

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		if (reconnect->dev_info[i].addr_valid) {
			if ((clear_type == AUTOCONN_RECONNECT_CLEAR_PHONE) &&
				(reconnect->dev_info[i].tws_role != BTSRV_TWS_NONE)) {
				continue;
			} else if ((clear_type == AUTOCONN_RECONNECT_CLEAR_TWS) &&
				(reconnect->dev_info[i].tws_role == BTSRV_TWS_NONE)) {
				continue;
			}

			if (bt_manager_find_dev_info(&reconnect->dev_info[i].addr) == NULL) {
				memset(&reconnect->dev_info[i], 0, sizeof(auto_reconnect_dev_info_t));
			}
		}
	}
}


static void auto_reconnect_complete(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_reconnect_config_t *cfg_reconnect = bt_manager_get_reconnect_config();

	if(bt_manager->auto_reconnect_startup){
		bt_manager->auto_reconnect_startup = 0;
        if (cfg_reconnect->enter_pair_mode_when_startup_reconnect_fail == 0){
            return;
        }
		if (btif_tws_get_dev_role() == BTSRV_TWS_SLAVE)
		{
			return;
		}
        if (bt_manager_get_connected_dev_num() > 0){
            return;
        }
        bt_manager_br_enter_pair_mode();
	}
}



static void autoconn_idle_proc(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
    bt_manager_context_t*  bt_manager = bt_manager_get_context();
	auto_reconnect_dev_info_t *last_conn = reconnect->curr_dev_info;
	auto_reconnect_dev_info_t *auto_conn;
	int32_t next_time = 0;

	if ((btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) ||
		(bt_manager->connected_phone_num == bt_manager_config_connect_phone_num())) {
		autoconn_check_clear_auto_info(AUTOCONN_RECONNECT_CLEAR_ALL);
	}

	auto_conn = auto_reconnect_find_dev();
	if (auto_conn == NULL) {
		SYS_LOG_INF("auto connect finished");
		auto_reconnect_stop(STOP_AUTO_RECONNECT_ALL);
		auto_reconnect_complete();
		return;
	}

    reconnect->curr_dev_info = auto_conn;

    if (auto_conn->last_begin_time == 0 ||
        os_uptime_get_32() - auto_conn->last_begin_time >= auto_conn->base_interval * 100)
    {
        if (auto_conn->tws_mode != BTSRV_TWS_RECONNECT_NONE)
        {
            auto_conn->state = AUTOCONN_STATE_TWS_CONNECTING;
        }
        else
        {
            auto_conn->state = AUTOCONN_STATE_PHONE_CONNECTING;
        }
    }

	/* switch reconnect device quickly */
	next_time = (auto_conn != last_conn || auto_conn->state != AUTOCONN_STATE_IDLE) ? 
	    1 : AUTOCONN_WAIT_IDLE;
	
	auto_reconnect_restart(next_time, 0);
}

static void autoconn_phone_connecting_proc(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	auto_reconnect_dev_info_t *curr_dev_info = &reconnect->dev_info[reconnect->connecting_index];
	int32_t next_time = 0;
	char addr[BT_ADDR_STR_LEN];
	
	hostif_bt_addr_to_str((const bt_addr_t *)&curr_dev_info->addr, addr, BT_ADDR_STR_LEN);

    curr_dev_info->base_reconnect_times += 1;
    curr_dev_info->last_begin_time = os_uptime_get_32();

	/*have connected max phones, dont  connect to others*/
	uint8_t phone_dev = btif_br_conn_get_connected_device_num(BTSRV_BR_CONN_DEVICE_PHONE);
	uint8_t max_phone_num = bt_manager_config_connect_phone_num();
	uint8_t try_connect_phone = 1;

	if((max_phone_num >= 2) && (bt_manager_audio_le_audio_is_connected() == 1))
	{
		/*if lea connected, unsupport connected 2 phone*/
		phone_dev++;
	}

	if (phone_dev >= max_phone_num){
		try_connect_phone = 0;
		SYS_LOG_INF("connected full %d,%d", phone_dev, max_phone_num);
	}

	if(bt_manager_find_dev_info(&curr_dev_info->addr) == NULL){
	   if(reconnect->reconnect_br_connect == false){
		   curr_dev_info->state = AUTOCONN_STATE_BASE_CONNECTING;
           auto_reconnect_br_connecting(true);

           if (try_connect_phone){
		       bt_manager_update_scan_mode();
		       uint32_t page_timeout = curr_dev_info->reconnect_phone_timeout * 100;
		       SYS_LOG_INF("page_timeout %d", page_timeout);
               hostif_bt_br_set_page_timeout(page_timeout);
           
		       btif_br_connect((bt_addr_t*)&curr_dev_info->addr);
           }		   
		   next_time = curr_dev_info->reconnect_phone_timeout * 100 + 1000;
	   }
	   else{
		   next_time = AUTOCONN_WAIT_IDLE;
	   }
	}
	else {
		if (curr_dev_info->state < AUTOCONN_STATE_BASE_CONNECTED) {
			curr_dev_info->state = AUTOCONN_STATE_BASE_CONNECTED;
		}
		bt_manager_update_scan_mode();
		next_time = AUTOCONN_START_TIME;
	}

	SYS_LOG_INF("PHONE:%s br:%d state:%d try:%d",
        addr,
		reconnect->reconnect_br_connect,
		curr_dev_info->state,
		curr_dev_info->base_reconnect_times);

	auto_reconnect_restart(next_time, 0);
}

static void autoconn_base_connecting_proc(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	auto_reconnect_dev_info_t *auto_conn = &reconnect->dev_info[reconnect->connecting_index];

	/* Base connect timeout */
	auto_reconnect_proc_link_event(BT_LINK_EV_ACL_CONNECTED_TIMEOUT, &(auto_conn->addr), 0);
    
    if (!bt_manager_timer_is_running(reconnect->auto_conn_timer))
    {
        auto_conn->state = AUTOCONN_STATE_IDLE;
        auto_reconnect_restart(AUTOCONN_START_TIME, 0);
    }
}

static void autoconn_base_connected_proc(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	auto_reconnect_dev_info_t *p = &reconnect->dev_info[reconnect->connecting_index];

    if (p->tws_mode != BTSRV_TWS_RECONNECT_NONE)
    {
        if (os_uptime_get_32() - p->last_begin_time >= AUTOCONN_TWS_WAIT_ROLE)
        {
            auto_reconnect_proc_link_event(BT_LINK_EV_TWS_CONNECTED_TIMEOUT, &(p->addr), 0);
            return;
        }
    }
    else
    {
        if (os_uptime_get_32() - p->last_begin_time >= p->profile_interval * 100)
        {
            p->state = AUTOCONN_STATE_PROFILE_CONNETING;
            p->curr_connect_profile = AUTOCONN_PROFILE_IDLE;
            p->profile_reconnect_times = 0;
        }
    }

    auto_reconnect_restart(AUTOCONN_START_TIME, 0);
}

static int autoconn_check_connect_profile(auto_reconnect_dev_info_t *auto_conn)
{
	int ret, i;
	uint8_t next_connect_profile;
	bt_manager_dev_info_t *info;

	info = bt_manager_find_dev_info(&auto_conn->addr);
	if (!info){
		return -1;
	}
	
	bool hfp_connected = info->hfp_connected;
	bool a2dp_connected = info->a2dp_connected;
	bool avrcp_connected = info->avrcp_connected;
	bool hid_connected = info->hid_connected;

	if ((auto_conn->hfp && !hfp_connected) ||
		(auto_conn->a2dp && !a2dp_connected) ||
		(auto_conn->avrcp && !avrcp_connected)||
		(auto_conn->hid && !hid_connected)) {
		/* Still have profile to connect */
		ret = 0;

		if (info->acl_requested){
			SYS_LOG_INF("ignore acl_requested");
			return 0;
		}
	} else {
		/* Try other device */
		ret = 1;
		goto exit_check;
	}

	if (auto_conn->tws_role != BTSRV_TWS_NONE) {
		/* TWS a2dp/avrcp connect by master in base connected callback,
		 * here just check a2dp/avrcp is connected and try other device.
		 */
		goto exit_check;
	}

	SYS_LOG_INF("connect_profile %d%d, %d%d, %d%d, %d%d %d%d", auto_conn->curr_connect_profile, auto_conn->hfp_first,
			auto_conn->hfp, hfp_connected, auto_conn->a2dp, a2dp_connected, auto_conn->avrcp, avrcp_connected
			, auto_conn->hid, hid_connected);

	if (auto_conn->curr_connect_profile == AUTOCONN_PROFILE_IDLE) {
		if (auto_conn->hfp_first) {
			next_connect_profile = AUTOCONN_PROFILE_HFP_CONNECTING;
		} else {
			next_connect_profile = AUTOCONN_PROFILE_A2DP_CONNECTING;
		}
	} else {
		next_connect_profile = auto_conn->curr_connect_profile + 1;
	}

	for (i = (AUTOCONN_PROFILE_IDLE+1); i < AUTOCONN_PROFILE_CONNECTING_MAX; i++) {
		if (next_connect_profile >= AUTOCONN_PROFILE_CONNECTING_MAX) {
			next_connect_profile = AUTOCONN_PROFILE_HFP_CONNECTING;
		}

		if ((next_connect_profile == AUTOCONN_PROFILE_HFP_CONNECTING) &&
			auto_conn->hfp && !hfp_connected) {
			break;
		} else if ((next_connect_profile == AUTOCONN_PROFILE_A2DP_CONNECTING) &&
					auto_conn->a2dp && !a2dp_connected) {
			break;
		} else if ((next_connect_profile == AUTOCONN_PROFILE_AVRCP_CONNECTING) &&
					auto_conn->avrcp && !avrcp_connected) {
			break;
		}else if ((next_connect_profile == AUTOCONN_PROFILE_HID_CONNECTING) &&
					auto_conn->hid && !hid_connected) {
			break;
		}

		next_connect_profile++;
	}

    auto_conn->curr_connect_profile = next_connect_profile;
	if (next_connect_profile == AUTOCONN_PROFILE_HFP_CONNECTING) {
		btif_hfp_connect(info->hdl);
	} else if (next_connect_profile == AUTOCONN_PROFILE_A2DP_CONNECTING) {
		btif_a2dp_connect(info->hdl);
	} else if (next_connect_profile == AUTOCONN_PROFILE_AVRCP_CONNECTING) {
		btif_avrcp_connect(info->hdl);
	}else if (next_connect_profile == AUTOCONN_PROFILE_HID_CONNECTING) {
		btif_hid_connect(info->hdl);
	}

	auto_conn->curr_connect_profile = next_connect_profile;
exit_check:
	return ret;
}

static void autoconn_profile_connecting_proc(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	auto_reconnect_dev_info_t *auto_conn = &reconnect->dev_info[reconnect->connecting_index];
    uint16_t profile_interval;
	bt_manager_dev_info_t *info;

	info = bt_manager_find_dev_info(&auto_conn->addr);
	if (info == NULL) {
		SYS_LOG_ERR("connecting_proc need to fix!!!");
		goto try_other_dev;
	}

	auto_conn->profile_reconnect_times += 1;

	if (auto_conn->profile_reconnect_times > auto_conn->profile_try) {
		SYS_LOG_WRN("TIMES_OUT %d(%d), %d(%d), %d(%d), %d(%d)",
					auto_conn->hfp, info->hfp_connected,
					auto_conn->a2dp, info->a2dp_connected,
					auto_conn->avrcp, info->avrcp_connected,
					auto_conn->hid, info->hid_connected);
		if (!info->hfp_connected &&
			!info->a2dp_connected &&
			!info->avrcp_connected &&
			!info->spp_connected  &&
			!info->hid_connected) {
			/* if only ACL connected, no other profiles connected, will force disconnect */
			btif_br_disconnect(info->hdl);

            /* continue retry reconnect after ACL force disconnected */
            profile_interval = auto_conn->profile_interval * 100;
            auto_reconnect_restart(profile_interval, 0);
            auto_conn->state = AUTOCONN_STATE_IDLE;
            return;
		}
		goto try_other_dev;
	}

	if (autoconn_check_connect_profile(auto_conn)) {
	    SYS_LOG_INF("%d, COMPLETE", reconnect->connecting_index);
		goto try_other_dev;
	}

	profile_interval = auto_conn->profile_interval * 100;
	auto_reconnect_restart(profile_interval, 0);
	return;

try_other_dev:
    /* phone device reconnect complete */
    auto_conn->state = AUTOCONN_STATE_END;
    
    /* switch reconnect device quickly */
    auto_reconnect_restart(1 /*AUTOCONN_START_TIME*/, 0);
}

static void auto_reconnect_add_monitor(bd_address_t *addr)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	int i, index = BTMGR_AUTOCONN_NUM;
	bt_manager_dev_info_t *info;

	info = bt_manager_find_dev_info(addr);
	if (!info){
		return;
	}

	if (!info->acl_requested){
		for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
			if (reconnect->dev_info[i].addr_valid &&
				!memcmp(reconnect->dev_info[i].addr.val, addr->val, sizeof(bd_address_t))) {
				/* Reconnect device, not need monitor profile connect */
				return;
			}
		}
	}

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		if (!reconnect->monitor_conn[i].valid && index == BTMGR_AUTOCONN_NUM) {
			index = i;
		}

		if (reconnect->monitor_conn[i].valid &&
			!memcmp(reconnect->monitor_conn[i].addr.val, addr->val, sizeof(bd_address_t))) {
			/* Already in monitor */
			if (info->security_changed)
				break;
			
			return;
		}
	}

	if (index == BTMGR_AUTOCONN_NUM) {
		return;
	}

	memcpy(reconnect->monitor_conn[index].addr.val, addr->val, sizeof(bd_address_t));
	reconnect->monitor_conn[index].valid = 1;

	if (info->acl_requested){
		reconnect->monitor_conn[index].a2dp_times = MONITOR_A2DP_TIMES;	
	}else{
		if (!info->security_changed){
			reconnect->monitor_conn[index].a2dp_times = 3;
		}else{
			reconnect->monitor_conn[index].a2dp_times = MONITOR_A2DP_TIMES;
		}
	}
	reconnect->monitor_conn[index].avrcp_times = MONITOR_AVRCP_TIMES;
	SYS_LOG_INF("Add profile monitor %d",info->acl_requested);

	auto_reconnect_monitor_profile_start(MONITOR_PRIFILE_INTERVEL, MONITOR_PRIFILE_INTERVEL);
}

static void auto_reconnect_update_monitor(bd_address_t *addr, uint8_t type)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	int i, index = BTMGR_AUTOCONN_NUM;

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		if (reconnect->monitor_conn[i].valid &&
			!memcmp(&(reconnect->monitor_conn[i].addr), addr, sizeof(bd_address_t))) {
			index = i;
			break;
		}
	}

	if (index == BTMGR_AUTOCONN_NUM) {
		return;
	}

	/* Current only monitor avrcp */
	switch (type) {
	case BT_LINK_EV_AVRCP_CONNECTED:
	case BT_LINK_EV_ACL_DISCONNECTED:
		reconnect->monitor_conn[index].valid = 0;
		break;
	}
}

static void auto_reconnect_monitor_timer_handler(void* param, bt_manager_timer_id_t timer_id)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	int i, stop_timer = 1;
	bt_manager_dev_info_t* info;

	reconnect->monitor_timer_running = 1;

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		if (reconnect->monitor_conn[i].valid) {
			info = bt_manager_find_dev_info(&reconnect->monitor_conn[i].addr);
			if (info == NULL) {
				reconnect->monitor_conn[i].valid = 0;
				continue;
			}

			/* Now only monitor avrcp after a2dp connected,
			 * some phone active connect a2dp but not connect avrcp
			 */
			if (info->a2dp_connected) {
				if (info->avrcp_connected) {
					reconnect->monitor_conn[i].valid = 0;
					continue;
				} else {
					if (reconnect->monitor_conn[i].avrcp_times) {
						reconnect->monitor_conn[i].avrcp_times--;
					}

					if ((reconnect->monitor_conn[i].avrcp_times%MONITOR_AVRCP_CONNECT_INTERVAL) == 0) {
						SYS_LOG_INF("Do avrcp connect");
						btif_avrcp_connect(info->hdl);
					}

					if (reconnect->monitor_conn[i].avrcp_times == 0) {
						reconnect->monitor_conn[i].valid = 0;
						continue;
					}
				}
			} else {
				/* Just find hongmi2A not do a2dp connect when connect from phone.
				 * if need add this active connect ???
				 */
				if (reconnect->monitor_conn[i].a2dp_times) {
					reconnect->monitor_conn[i].a2dp_times--;
					if (reconnect->monitor_conn[i].a2dp_times == 0) {
						SYS_LOG_INF("Phone not do a2dp connect");
						btif_a2dp_connect(info->hdl);
					}
				}
			}

			stop_timer = 0;
		}
	}

	reconnect->monitor_timer_running = 0;
	if (stop_timer) {
		auto_reconnect_monitor_profile_stop();
	}
}

static void auto_reconnect_monitor_profile_stop(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	SYS_LOG_INF("monitor_profile_stop");
	bt_manager_timer_stop(reconnect->monitor_conn_timer);
}

static void auto_reconnect_monitor_profile_start(int32_t duration, int32_t period)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	if (bt_manager_timer_is_running(reconnect->monitor_conn_timer)) {
		return;
	}

	SYS_LOG_INF("monitor_profile_start %d, %d", duration, period);
	bt_manager_timer_restart(reconnect->monitor_conn_timer, duration, period);
}


static void auto_reconnect_timer_handler(void* param, bt_manager_timer_id_t timer_id)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	uint8_t state;
	auto_reconnect_dev_info_t *curr_dev_info = &reconnect->dev_info[reconnect->connecting_index];

	reconnect->auto_connect_running = 1;
	if (curr_dev_info->addr_valid) {
		state = curr_dev_info->state;
	} else {
		state = AUTOCONN_STATE_IDLE;
	}
	SYS_LOG_INF("autoconn index %d, state: %d", reconnect->connecting_index, state);

	switch (state) {
	case AUTOCONN_STATE_IDLE:
	case AUTOCONN_STATE_END:
		autoconn_idle_proc();
		break;
    case AUTOCONN_STATE_PHONE_CONNECTING:
        autoconn_phone_connecting_proc();
		break;
	case AUTOCONN_STATE_BASE_CONNECTING:
		autoconn_base_connecting_proc();
		break;
	case AUTOCONN_STATE_BASE_CONNECTED:
		autoconn_base_connected_proc();
		break;
	case AUTOCONN_STATE_PROFILE_CONNETING:
		autoconn_profile_connecting_proc();
		break;
	default:
		auto_reconnect_stop(STOP_AUTO_RECONNECT_ALL);
		break;
	}

	reconnect->auto_connect_running = 0;
}




int auto_reconnect_setup(auto_reconnect_dev_info_t *dev)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	int i, idle_pos = BTMGR_AUTOCONN_NUM;

    if ((dev->profile & 
         (BT_MANAGER_PROFILE_A2DP  | 
          BT_MANAGER_PROFILE_AVRCP | 
          BT_MANAGER_PROFILE_HFP   | 
          BT_MANAGER_PROFILE_TWS)) == 0)
    {
        SYS_LOG_INF("NO_PROFILE");
        return -1;
    }
	

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		if (!reconnect->dev_info[i].addr_valid &&
			idle_pos == BTMGR_AUTOCONN_NUM) {
			idle_pos = i;
		}
			
		if (reconnect->dev_info[i].addr_valid &&
			!memcmp(&(dev->addr), &(reconnect->dev_info[i].addr), sizeof(bd_address_t))) {
			SYS_LOG_INF("Device already in reconnect list");
			return 0;
		}
	}

	if (idle_pos == BTMGR_AUTOCONN_NUM) {
		SYS_LOG_ERR("Not more position for reconnect device");
		return 0;
	}

	memcpy(&reconnect->dev_info[idle_pos], dev, sizeof(auto_reconnect_dev_info_t));

	if (dev->tws_mode == BTSRV_TWS_RECONNECT_NONE){
		SYS_LOG_INF("RECONN PHONE[%d], VALID:%d, PROFILE:0x%x, ADDR:%02x:%02x:%02x:%02x:%02x:%02x", 
			idle_pos,reconnect->dev_info[idle_pos].addr_valid,reconnect->dev_info[idle_pos].profile,
			dev->addr.val[5],dev->addr.val[4],dev->addr.val[3],
			dev->addr.val[2],dev->addr.val[1],dev->addr.val[0]);
	}else{
		SYS_LOG_INF("RECONN TWS[%d], MODE:%d VALID:%d ROLE:%d]", idle_pos, dev->tws_mode,
			reconnect->dev_info[idle_pos].addr_valid,
			reconnect->dev_info[idle_pos].tws_role);
	}
	if (!bt_manager_timer_is_running(reconnect->auto_conn_timer)){
		reconnect->connecting_index = idle_pos;
		bt_manager_timer_start(reconnect->auto_conn_timer, 1 /*AUTOCONN_START_TIME*/, 0);
		reconnect->reconnect_req_high_performance = 1;
		bt_manager_set_link_status(BT_LINK_STATUS_RECONNECT, 1);
		
		auto_reconnect_update_performance_req();		
	}
	return 0;
}


/* reconnect phone device
 */
uint32_t auto_reconnect_phone_dev(bd_address_t* bd_addr, uint8_t profile, uint32_t mode)
{
	bt_manager_reconnect_config_t *cfg_reconnect = bt_manager_get_reconnect_config();
	auto_reconnect_dev_info_t dev_info;

    if (auto_reconnect_is_acl_connected(bd_addr)){
        return 0;
    }

	memset(&dev_info, 0, sizeof(auto_reconnect_dev_info_t));
    memcpy(&(dev_info.addr), bd_addr, sizeof(bd_address_t));
    dev_info.addr_valid = 1;

	dev_info.tws_role = BTSRV_TWS_NONE;
	dev_info.profile = profile;

	if (profile & BT_MANAGER_PROFILE_A2DP){
		dev_info.a2dp = 1;
	}

	if (profile & BT_MANAGER_PROFILE_AVRCP){
		dev_info.avrcp = 1;
	}

	if (profile & BT_MANAGER_PROFILE_HFP){
		dev_info.hfp = 1;
	}	
	if (profile & BT_MANAGER_PROFILE_HFP_FIRST){
		dev_info.hfp = 1;
	}	

	if (mode & AUTO_RECONNECT_BY_STARTUP){
		dev_info.base_try = cfg_reconnect->reconnect_phone_times_by_startup;
	}else if (mode & AUTO_RECONNECT_BY_TIMEOUT){
		dev_info.base_try = cfg_reconnect->reconnect_times_by_timeout;
	}else{
		dev_info.base_try = BT_BASE_DEFAULT_RECONNECT_TRY;
	}
	dev_info.profile_try = BT_PROFILE_RECONNECT_TRY;
	dev_info.curr_connect_profile = AUTOCONN_PROFILE_IDLE;
	dev_info.state = AUTOCONN_STATE_IDLE;
	dev_info.base_interval = cfg_reconnect->reconnect_phone_interval;
	dev_info.profile_interval = BT_PROFILE_RECONNECT_INTERVAL;
	dev_info.tws_mode = BTSRV_TWS_RECONNECT_NONE;
	dev_info.reconnect_phone_timeout = cfg_reconnect->reconnect_phone_timeout;
	dev_info.first_reconnect = 1;
	
	auto_reconnect_setup(&dev_info);

    return 0;
}


bool auto_reconnect_is_runing(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	return reconnect->reconnect_req_high_performance ? true : false;
}

bool auto_reconnect_is_phone_connecting(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	return reconnect->reconnect_br_connect  ? true : false;
}



bool auto_reconnect_is_phone_first_reconnect(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	auto_reconnect_dev_info_t *curr_dev_info = &reconnect->dev_info[reconnect->connecting_index];

	if(curr_dev_info->tws_mode == BTSRV_TWS_RECONNECT_NONE && curr_dev_info->first_reconnect){
        return true;
	}
    else{
		return false;
    }
}

bool auto_reconnect_is_pending(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

    return (reconnect != NULL) ? reconnect->connect_is_pending : false;
}



void auto_reconnect_clear_info(uint8_t clear_type)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	uint8_t i;

	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		if (reconnect->dev_info[i].addr_valid) {
			if ((clear_type == AUTOCONN_RECONNECT_CLEAR_PHONE) &&
				(reconnect->dev_info[i].tws_role != BTSRV_TWS_NONE)) {
				continue;
			} else if ((clear_type == AUTOCONN_RECONNECT_CLEAR_TWS) &&
				(reconnect->dev_info[i].tws_role == BTSRV_TWS_NONE)) {
				continue;
			}

			if (bt_manager_find_dev_info(&reconnect->dev_info[i].addr) == NULL) {
				memset(&reconnect->dev_info[i], 0, sizeof(auto_reconnect_dev_info_t));
			}
		}
	}
}



int auto_reconnect_init(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	memset(reconnect, 0, sizeof(auto_reconnect_context_t));
	
	reconnect->auto_conn_timer = bt_manager_timer_create(auto_reconnect_timer_handler, NULL);

	reconnect->monitor_conn_timer = bt_manager_timer_create(auto_reconnect_monitor_timer_handler, NULL);

	return 0;
}

int auto_reconnect_deinit(void)
{
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();

	while (reconnect->auto_connect_running) {
		os_sleep(10);
	}
	bt_manager_timer_delete(reconnect->auto_conn_timer);
	reconnect->reconnect_req_high_performance = 0;
	bt_manager_set_link_status(BT_LINK_STATUS_RECONNECT, 0);
	
	auto_reconnect_update_performance_req();

	while (reconnect->monitor_timer_running) {
		os_sleep(10);
	}
	bt_manager_timer_delete(reconnect->monitor_conn_timer);

	return 0;	
}

void auto_reconnect_dump_info(void)
{
	char addr_str[BT_ADDR_STR_LEN];
	int i;
    auto_reconnect_context_t*  reconnect = auto_reconnect_get_context();
	auto_reconnect_dev_info_t *auto_conn;

	printk("Auto reconnect info index: %d\n", reconnect->connecting_index);
	for (i = 0; i < BTMGR_AUTOCONN_NUM; i++) {
		auto_conn = &reconnect->dev_info[i];
		if (auto_conn->addr_valid) {
			hostif_bt_addr_to_str((const bt_addr_t *)&auto_conn->addr, addr_str, BT_ADDR_STR_LEN);
			printk("Dev index %d, state %d, mac: %s\n", i, auto_conn->state, addr_str);
			printk("a2dp %d, avrcp %d, hfp %d hid %d\n", auto_conn->a2dp, auto_conn->avrcp, auto_conn->hfp, auto_conn->hid);
			printk("tws_role %d\n", auto_conn->tws_role);
			printk("base_try %d, profile_try %d\n", auto_conn->base_try, auto_conn->profile_try);
			printk("base_interval %d, profile_interval %d\n", auto_conn->base_interval, auto_conn->profile_interval);
		}
	}

}

