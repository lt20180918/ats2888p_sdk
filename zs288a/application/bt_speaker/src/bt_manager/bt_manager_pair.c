/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager connect.
 */
#define SYS_LOG_DOMAIN "bt manager"
#include "bt_manager_internal.h"


int bt_manager_br_start_discover(btsrv_br_conn_inquiry_param_t *param)
{
	return btif_br_conn_inquiry_enable(param);
}

int bt_manager_br_stop_discover(void)
{
	return btif_br_conn_inquiry_disable();
}

int bt_manager_br_connect(bd_address_t *bd)
{
	return btif_br_connect((bt_addr_t*)bd);
}

int bt_manager_br_disconnect(uint16_t acl_handle)
{
	return btif_br_disconnect(acl_handle);
}


static void bt_manager_disconnect_nonactive_dev(void)
{
	bt_manager_dev_info_t* dev = bt_manager_get_nonactived_device();
	if (dev) {
		btif_br_disconnect(dev->hdl);
	}
}


bool bt_manager_is_wait_connect(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
    if(bt_manager->bt_state & BT_LINK_STATUS_WAIT_CONNECT){
		return true;
    }
	else{
	    return false;
	}
}

bool bt_manager_is_pair_mode(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
    if(bt_manager->bt_state & BT_LINK_STATUS_PAIR_MODE){
		return true;
    }
	else{
	    return false;
	}
}


void bt_manager_check_visual_mode(void)
{
    bt_manager_update_scan_mode();
}


void bt_manager_clear_paired_list_ex(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_pair_config_t *cfg_pair = bt_manager_get_pair_config();
	uint8_t phone_num = 0;
    uint8_t state = bt_manager->clear_paired_list_state;

    if(bt_manager->clear_paired_list_state_update){
		bt_manager->clear_paired_list_state_update = false;
	    SYS_LOG_INF("%s",bt_manager_clear_paired_list_state2str(state));
    }

    switch(state){

		case BT_CLEAR_PAIRED_LIST_DISCONNECT_PHONE:
            btif_br_disconnect_by_type(BTSRV_BR_CONN_DEVICE_PHONE);

            bt_manager->clear_paired_list_state = BT_CLEAR_PAIRED_LIST_PHONE_CLEAR;
            bt_manager->clear_paired_list_timeout = 30;
            if(!bt_manager->clear_paired_list_work_valid){
				bt_manager_timer_restart(bt_manager->clear_paired_list_work,1,0);
                bt_manager->clear_paired_list_work_valid = true;
            }
			bt_manager->clear_paired_list_state_update = true;
            break;

		case BT_CLEAR_PAIRED_LIST_PHONE_CLEAR:
            phone_num = bt_manager_get_connected_dev_num();

            if((phone_num != 0) && (bt_manager->clear_paired_list_timeout != 0)){
                bt_manager->clear_paired_list_timeout--;
                if(!bt_manager->clear_paired_list_work_valid){
					bt_manager_timer_restart(bt_manager->clear_paired_list_work,100,0);
                    bt_manager->clear_paired_list_work_valid = true;
                }
                break;
            }

            bt_manager->clear_paired_list_timeout = 0;

			auto_reconnect_clear_list(BTSRV_BR_CONN_DEVICE_PHONE);

			bt_manager->clear_paired_list_state = BT_CLEAR_PAIRED_LIST_COMPLETE;

			if(!bt_manager->clear_paired_list_work_valid){
				bt_manager_timer_restart(bt_manager->clear_paired_list_work,10,0);
				bt_manager->clear_paired_list_work_valid = true;
			}
			bt_manager->clear_paired_list_state_update = true;
			break;


	    case BT_CLEAR_PAIRED_LIST_COMPLETE:
			bt_manager->clear_paired_list_state = BT_CLEAR_PAIRED_LIST_RESTORE_STATE;
			bt_manager->clear_paired_list_state_update = true;
			if(!bt_manager->clear_paired_list_work_valid){
				bt_manager_timer_restart(bt_manager->clear_paired_list_work,20,0);
				bt_manager->clear_paired_list_work_valid = true;
			}
            break;

        case BT_CLEAR_PAIRED_LIST_RESTORE_STATE:
            bt_manager->clear_paired_list_state = BT_CLEAR_PAIRED_LIST_NONE;
			if(bt_manager->clear_paired_list_work_valid){
				bt_manager_timer_stop(bt_manager->clear_paired_list_work);
				bt_manager->clear_paired_list_work_valid = 0;
			}

            if (cfg_pair->enter_pair_mode_when_key_clear_paired_list){
				bt_manager_start_pair_mode_ex(true);
					
            }
			break;

        default:
			break;
    }

}

int bt_manager_clear_paired_list(int mode)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	if (!bt_manager_is_ready()){
		return -1;
	}

	if(bt_manager->clear_paired_list_state != BT_CLEAR_PAIRED_LIST_NONE){
		SYS_LOG_WRN("%d", bt_manager->clear_paired_list_state);
		return 0;
	}
	else{

		uint8_t phone_num = 0;
		phone_num = bt_manager_get_connected_dev_num();
		if(phone_num == 0){
			bt_manager->clear_paired_list_state = BT_CLEAR_PAIRED_LIST_PHONE_CLEAR;
		}
		else{
			bt_manager->clear_paired_list_state = BT_CLEAR_PAIRED_LIST_DISCONNECT_PHONE;
		}

		bt_manager->clear_paired_list_state_update = true;
		bt_manager->clear_paired_list_timeout = 0;
		if(!bt_manager->clear_paired_list_work_valid){
		    bt_manager_timer_stop(bt_manager->clear_paired_list_work);
			bt_manager->clear_paired_list_work_valid = false;
		    bt_manager_clear_paired_list_ex();
		}
	}
	return 0;
}

int bt_manager_br_clear_paired_list(void)
{
	return bt_manager_clear_paired_list(CLEAR_DEVICE_PHONE);
}


void bt_manager_end_wait_connect(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();     

	bt_manager_pair_config_t * pair_cfg = bt_manager_get_pair_config();

    if (!bt_manager_is_wait_connect()){
        return;
    }

    if(pair_cfg->default_state_wait_connect_sec > 0){
		bt_manager_timer_stop(bt_manager->wait_connect_work);
		bt_manager->wait_connect_work_vaild = 0;
    }

	bt_manager_set_link_status(BT_LINK_STATUS_WAIT_CONNECT, 0);

    bt_manager_check_visual_mode();
}

void bt_manager_start_wait_connect(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_pair_config_t * pair_cfg = bt_manager_get_pair_config();

	if (!bt_manager_is_ready()){
		return;
	}	

    uint32_t timeout = pair_cfg->default_state_wait_connect_sec * 1000;
	
    if((bt_manager_is_wait_connect()) && (timeout != 0)){
		bt_manager_timer_stop(bt_manager->wait_connect_work);
		bt_manager->wait_connect_work_vaild = 0;
    }


    if(timeout > 0){	
	    bt_manager_timer_restart(bt_manager->wait_connect_work,timeout, 0);
		bt_manager->wait_connect_work_vaild = 1;
    }

	bt_manager_set_link_status(BT_LINK_STATUS_WAIT_CONNECT, 1);
	
    bt_manager_check_visual_mode();
}



int bt_manager_br_end_pair_mode(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	SYS_LOG_INF("%x",bt_manager_is_pair_mode());

    if (!bt_manager_is_pair_mode()){
        return -1;
    }

    bt_manager->pair_mode_state = BT_PAIR_MODE_STATE_NONE;

    if(bt_manager->pair_mode_work_valid == 1){
		bt_manager_timer_stop(bt_manager->pair_mode_work);
		bt_manager->pair_mode_work_valid = 0;
    }

	bt_manager_set_link_status(BT_LINK_STATUS_PAIR_MODE, 0);
    bt_manager_check_visual_mode();

	return 0;
}


void bt_manager_start_pair_mode_ex(bool stop_reconnect_tws)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

    bt_manager_pair_config_t *pair_cfg = bt_manager_get_pair_config();	

    uint32_t timeout = pair_cfg->pair_mode_duration_sec * 1000;

	SYS_LOG_INF("stop tws:%d timeout:%d",stop_reconnect_tws,timeout);

	auto_reconnect_stop(STOP_AUTO_RECONNECT_PHONE);

    if(bt_manager->pair_mode_work_valid == 1){
		bt_manager_timer_stop(bt_manager->pair_mode_work);
    }

    bt_manager_end_wait_connect();

	bt_manager->pair_mode_state = BT_PAIR_MODE_RUNNING;
	
    if(timeout > 0){
		bt_manager_timer_restart(bt_manager->pair_mode_work,timeout, 0);
		bt_manager->pair_mode_work_valid = 1;
    }

	bt_manager_set_link_status(BT_LINK_STATUS_PAIR_MODE, 1);
    bt_manager_check_visual_mode();
}


void bt_manager_enter_pair_mode_ex(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_pair_config_t *cfg_pair = bt_manager_get_pair_config();
    bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	uint8_t phone_num = 0;
    uint8_t disc_mode = 0;
    if(bt_manager->enter_pair_mode_state_update){
		bt_manager->enter_pair_mode_state_update = false;
	    SYS_LOG_INF("state:%s",bt_manager_enter_pair_mode_state2str(bt_manager->pair_mode_state));
    }

    if(auto_reconnect_is_runing() == true){
		auto_reconnect_stop(STOP_AUTO_RECONNECT_PHONE);
    }

    switch(bt_manager->pair_mode_state){
        case BT_PAIR_MODE_DISCONNECT_PHONE:
			phone_num = bt_manager_get_connected_dev_num();
            if ((cfg_pair->clear_paired_list_when_enter_pair_mode) ||
                (cfg_pair->disconnect_all_phones_when_enter_pair_mode)){
				disc_mode = 1;
            }
            else if(CONFIG_SUPPORT_DEV_NUM == 2){
#ifdef CONFIG_BT_PAWR
                if(bt_manager_tws_pawr_is_connected()){
                    disc_mode = 2;
                    if (phone_num > 0){
                        disc_mode = 1;
                    }
                }
				else
#endif
				{
	                if(phone_num == 2){
	                    disc_mode = 2;
	                }
                }
            }
            else if(phone_num == 2){
                disc_mode = 2;
            }

            if ((cfg_feature->sp_dual_phone == 0) && 
                (phone_num > 0 ) && (cfg_feature->sp_phone_takeover == 0))
            {
                disc_mode = 1;						
            }

			if(disc_mode){
				if(disc_mode == 1){
					btif_br_disconnect_by_type(BTSRV_BR_CONN_DEVICE_PHONE);
				}
				else{
				    bt_manager_disconnect_nonactive_dev();
				}
				bt_manager->pair_mode_state = BT_PAIR_MODE_CHECK_PHONE;
			}
			else{
				bt_manager->pair_mode_state = BT_PAIR_MODE_START_PAIR;
			}

			if(!bt_manager->pair_mode_work_valid){
				if(bt_manager->pair_mode_state == BT_PAIR_MODE_CHECK_PHONE){
					bt_manager_timer_restart(bt_manager->pair_mode_work, 100, 0);
                    bt_manager->pair_mode_timeout = 30;
				}
				else{
					bt_manager_timer_restart(bt_manager->pair_mode_work, 1, 0);
                    bt_manager->pair_mode_timeout = 0;
				}
                bt_manager->pair_mode_work_valid = true;
			}
			bt_manager->enter_pair_mode_state_update = true;
            break;
		case BT_PAIR_MODE_CHECK_PHONE:
		    phone_num = bt_manager_get_connected_dev_num();

            if(cfg_pair->clear_paired_list_when_enter_pair_mode
                || cfg_pair->disconnect_all_phones_when_enter_pair_mode){
                if((phone_num != 0) && (bt_manager->pair_mode_timeout > 0)){
                    bt_manager->pair_mode_timeout--;
                    if(!bt_manager->pair_mode_work_valid){
						bt_manager_timer_restart(bt_manager->pair_mode_work, 100, 0);
                        bt_manager->pair_mode_work_valid = true;
                    }
                    break;
                }
            }
            if(phone_num >= bt_manager_config_connect_phone_num()){
                if(bt_manager->pair_mode_timeout > 0){
                    bt_manager->pair_mode_timeout--;
                    if(!bt_manager->pair_mode_work_valid){
						bt_manager_timer_restart(bt_manager->pair_mode_work, 100, 0);
                        bt_manager->pair_mode_work_valid = true;
                    }
                    break;
                }
            }

			if (cfg_pair->clear_paired_list_when_enter_pair_mode){
                auto_reconnect_clear_list(BTSRV_BR_CONN_DEVICE_PHONE);
            }

            bt_manager->pair_mode_state = BT_PAIR_MODE_START_PAIR;
			bt_manager->enter_pair_mode_state_update = true;
			if(!bt_manager->pair_mode_work_valid){
                bt_manager_timer_restart(bt_manager->pair_mode_work, 1, 0);
                bt_manager->pair_mode_work_valid = true;
			}
            break;

        case BT_PAIR_MODE_START_PAIR:
		    if(bt_manager->auto_reconnect_startup){
                bt_manager_start_pair_mode_ex(false);
		    }
			else{
				bt_manager_start_pair_mode_ex(true);
			}
			break;

		default:
			break;
    }
}

int bt_manager_br_enter_pair_mode(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();

	if (!bt_manager_is_ready()){
		return -1;
	}

	SYS_LOG_INF("state:%d", bt_manager->pair_mode_state);

    if(bt_manager->pair_mode_state != BT_PAIR_MODE_STATE_NONE){
		bt_manager_br_end_pair_mode();
    }

	bt_manager->pair_mode_state = BT_PAIR_MODE_DISCONNECT_PHONE;
	bt_manager->enter_pair_mode_state_update = true;

	if(bt_manager->pair_mode_work_valid == true){
		bt_manager_timer_stop(bt_manager->pair_mode_work);
		bt_manager->pair_mode_work_valid = 0;
	}
    bt_manager_enter_pair_mode_ex();
    bt_manager_audio_set_takeover_flag(0);
	
	return 0;
}

void bt_manager_check_phone_connected(void)
{
    struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_pair_config_t *cfg_pair = bt_manager_get_pair_config();
    bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

    if ((bt_manager->connected_phone_num >= bt_manager_config_connect_phone_num())
		|| (cfg_pair->bt_not_discoverable_when_connected)
		|| (cfg_feature->sp_dual_phone == 0)
        || ((bt_manager->connected_phone_num >= (CONFIG_SUPPORT_DEV_NUM -1)))){
        bt_manager_br_end_pair_mode();
        bt_manager_end_wait_connect();
    }
    else{
		if(bt_manager_is_pair_mode() == true){
			bt_manager_timer_restart(bt_manager->pair_mode_work, cfg_pair->pair_mode_duration_sec * 1000, 0);
		}

		if(bt_manager_is_wait_connect() == true){
			bt_manager_timer_restart(bt_manager->wait_connect_work,cfg_pair->default_state_wait_connect_sec * 1000, 0);
		}
    }
}



