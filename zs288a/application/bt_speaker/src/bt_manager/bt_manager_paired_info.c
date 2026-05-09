#include "bt_manager_paired_info.h"
#include "bt_manager_internal.h"
#include "bt_manager_mem.h"
#include "btif_tws.h"

#define CFG_AUTOCONN_INFO			"BT_AUTOCONN_INFO"
#define CFG_BT_AUTOCONN_TWS         "BT_AUTOCONN_TWS"

static struct autoconn_info nvram_reconn_info[BT_MANAGER_SAVE_AUTOCONN_NUM];	/* Reconnect info save in nvram */

void bt_manager_set_auto_reconnect_info(struct autoconn_info *info, uint8_t max_cnt,uint8_t mode);
static void bt_manager_update_nvram_auto_conn_info(uint8_t mode);

static void bt_manager_dump_paired_info(void)
{
	char addr_str[BT_ADDR_STR_LEN];
	int i;
	struct autoconn_info *info;

	printk("NVRAM_RECONN_INFO:\n");
	for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
		info = &nvram_reconn_info[i];
		if (info->addr_valid) {
			hostif_bt_addr_to_str((const bt_addr_t *)&info->addr, addr_str, BT_ADDR_STR_LEN);
			printk("(%d)%s tws_role %d, profile %d, %d, %d, %d, %d, active %d\n", i, addr_str, info->tws_role,
					info->hfp, info->a2dp, info->avrcp, info->hid, info->hfp_first, info->active);
		}
	}
	printk("\n");
}

int bt_manager_paired_info_init()
{
	bt_manager_property_get(CFG_BT_AUTOCONN_TWS, (char *)&nvram_reconn_info[0],
						(sizeof(struct autoconn_info)));

	bt_manager_property_get(CFG_AUTOCONN_INFO, (char *)&nvram_reconn_info[1],
						(sizeof(struct autoconn_info) * (BT_MANAGER_SAVE_AUTOCONN_NUM - 1)));
	bt_manager_dump_paired_info();
	return 0;
}


int bt_manager_paired_info_deinit()
{
	bt_manager_reconnect_config_t *cfg_reconnect = bt_manager_get_reconnect_config();
	int i = 0, j = 0;
    struct autoconn_info *phone_paired_info = &nvram_reconn_info[1];
	uint8_t update = 0;

	if (!cfg_reconnect->always_reconnect_last_device){
		return 0;
	}
	struct autoconn_info *info = bt_manager_mem_malloc(sizeof(struct autoconn_info)*(BT_MANAGER_SAVE_AUTOCONN_NUM-1));
	if (!info) {
		SYS_LOG_ERR("info_update failed");
		return 0;
	}
	memset(info, 0, sizeof(struct autoconn_info)*(BT_MANAGER_SAVE_AUTOCONN_NUM-1));

	for (i = 0; i < (BT_MANAGER_SAVE_AUTOCONN_NUM-1); i++) {
		if (phone_paired_info[i].addr_valid) {
			if (phone_paired_info[i].active){
				memcpy(&(info[0]), &(phone_paired_info[i]), sizeof(struct autoconn_info));
				update = 1;
				break;
			}
		}
	}

	if (!update){
		goto update_exit;
	}
	
	j = 1;
	for (i = 0; i < (BT_MANAGER_SAVE_AUTOCONN_NUM-1); i++) {
		if (!phone_paired_info[i].addr_valid) {
			continue;
		}
		if (memcmp(phone_paired_info[i].addr.val, info[0].addr.val, sizeof(bd_address_t))){
			memcpy(&(info[j]), &(phone_paired_info[i]), sizeof(struct autoconn_info));
			info[j].active = 0;
			j++;
		    if(j >= (BT_MANAGER_SAVE_AUTOCONN_NUM-1)){
				break;
		    }
		}
	}

	memcpy((char *)&nvram_reconn_info[1], (char *)&info[0], (sizeof(struct autoconn_info)*(BT_MANAGER_SAVE_AUTOCONN_NUM - 1)));
	bt_manager_update_nvram_auto_conn_info(AUTOCONN_INFO_PHONE);

update_exit:
	bt_manager_mem_free(info);
	bt_manager_dump_paired_info();
	return 0;
}


int bt_manager_actived_device_paired_info_update(void)
{
	if (!bt_manager_is_ready()) {
		return 0;
	}

	int i;
	struct autoconn_info *info = &nvram_reconn_info[1];
	bt_manager_dev_info_t* dev_info = NULL;

	for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM-1; i++) {
		if (!info[i].addr_valid) {
			continue;
		}

		dev_info = bt_manager_find_dev_info(&(info[i].addr));

		if (dev_info && dev_info->acl_connected){
			info[i].active = dev_info->a2dp_active;
		}
	}

	bt_manager_dump_paired_info();

	return 0;
}



int bt_manager_dev_connected_paired_info_update(bt_addr_t* addr)
{
	if (!bt_manager_is_ready()) {
		return 0;
	}

	int i;
    struct autoconn_info *info = &nvram_reconn_info[1];
	bt_manager_dev_info_t* dev_info = NULL;
	int actived_flag = 0;

	for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM-1; i++) {
		if (!info[i].addr_valid) {
			continue;
		}

		dev_info = bt_manager_find_dev_info(&(info[i].addr));
		if (dev_info && dev_info->acl_connected){
			info[i].active = dev_info->a2dp_active;
		}else{
			info[i].active = 0;
		}

		if (info[i].active){
			actived_flag = 1;
		}
	}

	if (actived_flag ){
		goto exit;
	}

	for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM-1; i++) {
		if (!info[i].addr_valid) {
			continue;
		}

		if (!memcmp(addr->val, info[i].addr.val, sizeof(bt_addr_t))){
			dev_info = bt_manager_find_dev_info(&(info[i].addr));
			if (dev_info && dev_info->acl_connected){
				info[i].active = 1;
				break;
			}
		}
	}

exit:
	bt_manager_dump_paired_info();
	return 0;
}


int bt_manager_dev_disconnected_paired_info_update(bt_addr_t* addr)
{
	if (!bt_manager_is_ready()) {
		return 0;
	}

	int i;
    struct autoconn_info *info = &nvram_reconn_info[1];
	bt_manager_dev_info_t* dev_info = NULL;

	for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM-1; i++) {
		if (!info[i].addr_valid) {
			continue;
		}

		if (!memcmp(addr->val, info[i].addr.val, sizeof(bt_addr_t))){

			if (bt_manager_get_connected_dev_num() >=2){
				info[i].active = 0;
			}
			break;
		}
	}

	for (i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM-1; i++) {
		if (!info[i].addr_valid) {
			continue;
		}

		if (memcmp(addr->val, info[i].addr.val, sizeof(bt_addr_t))){
			dev_info = bt_manager_find_dev_info(&(info[i].addr));
			if (dev_info && dev_info->acl_connected){
				info[i].active = 1;
				break;
			}
		}
	}

	bt_manager_dump_paired_info();
	
	return 0;
}

static void bt_manager_update_nvram_auto_conn_info(uint8_t mode)
{
	if((mode & AUTOCONN_INFO_PHONE) != 0){
		bt_manager_property_set(CFG_AUTOCONN_INFO,
			(void *)&nvram_reconn_info[1],
			sizeof(struct autoconn_info) * (BT_MANAGER_SAVE_AUTOCONN_NUM - 1));
		bt_manager_property_flush_req(CFG_AUTOCONN_INFO);
	}

	if((mode & AUTOCONN_INFO_TWS) != 0){
		bt_manager_property_set_factory(CFG_BT_AUTOCONN_TWS,
			(void *)&nvram_reconn_info[0],
			sizeof(struct autoconn_info));
	 }
}

void bt_manager_sync_remote_paired_list_info(struct autoconn_info *info, uint8_t max_cnt)
{
	uint8_t i,j;
	uint8_t cnt = (max_cnt > BT_MANAGER_SAVE_AUTOCONN_NUM) ? BT_MANAGER_SAVE_AUTOCONN_NUM : max_cnt;

	for (int i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
		if(nvram_reconn_info[i].tws_role == BTSRV_TWS_NONE){
			memset(&nvram_reconn_info[i], 0, sizeof(struct autoconn_info));
		}
	}

    for (i = 0; i < cnt; i++) {
        if ((info[i].addr_valid) && (info[i].tws_role == BTSRV_TWS_NONE)){
			for(j = 0; j < BT_MANAGER_SAVE_AUTOCONN_NUM; j++){
		        if((nvram_reconn_info[j].tws_role == BTSRV_TWS_SLAVE)
			        || (nvram_reconn_info[j].tws_role == BTSRV_TWS_MASTER)
			        || (nvram_reconn_info[j].addr_valid)){
			        continue;
		        }
                memcpy(&nvram_reconn_info[j], &info[i], sizeof(struct autoconn_info));
                break;
            }
        }
	}

	bt_manager_update_nvram_auto_conn_info(AUTOCONN_INFO_PHONE);
}


int bt_manager_get_auto_reconnect_info(struct autoconn_info *info, uint8_t max_cnt)
{
	int dev_cnt = 0, read_cnt, i;

	read_cnt = (max_cnt > BT_MANAGER_SAVE_AUTOCONN_NUM) ? BT_MANAGER_SAVE_AUTOCONN_NUM : max_cnt;
	memcpy((char *)info, (char *)nvram_reconn_info, (sizeof(struct autoconn_info)*read_cnt));
	for (i = 0; i < read_cnt; i++) {
		if (info[i].addr_valid) {
			dev_cnt++;
		}
	}
	//bt_manager_dump_paired_info();
	return dev_cnt;
}

bool bt_manager_check_tws_paired_info(void)
{
	bool paired_list = false;
    struct autoconn_info *tws_paired_info = &(nvram_reconn_info[0]);
	if (tws_paired_info->addr_valid) {
		if(tws_paired_info->tws_role != BTSRV_TWS_NONE){
			paired_list = true;
		}
	}
	return paired_list;
}

int bt_manager_check_phone_paired_info(void)
{
	int i;
	uint8_t paired_list_num = 0;
	for (i = 1; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
		if (nvram_reconn_info[i].addr_valid) {
			if(nvram_reconn_info[i].tws_role == BTSRV_TWS_NONE){
				paired_list_num++;
			}
		}
	}
	return paired_list_num;
}

int bt_manager_get_tws_paired_info(bt_tws_paired_info_t* info)
{
	uint8_t paired_list_num = 0;
    struct autoconn_info *tws_paired_info = &(nvram_reconn_info[0]);

	memset(info, 0, sizeof(bt_tws_paired_info_t));

	if (tws_paired_info->addr_valid) {
		if(tws_paired_info->tws_role != BTSRV_TWS_NONE){
			paired_list_num = 1;

			info->tws_role = tws_paired_info->tws_role;
			info->dev_num = 1;
			memcpy(&info->dev.addr, &tws_paired_info->addr, sizeof(bt_addr_t));
		}
	}

	return paired_list_num;
}

int bt_manager_get_phone_paired_info(bt_phone_paired_info_t* info)
{
	int i;
    struct autoconn_info *phone_paired_info = NULL;
	uint8_t paired_list_num = 0;
	int j = 0;

	memset(info, 0, sizeof(bt_phone_paired_info_t));

	for (i = 1; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
		phone_paired_info = &nvram_reconn_info[i];
		if (phone_paired_info->addr_valid) {
			paired_list_num++;
			info->dev_num++;
			memcpy(&info->dev[j].addr, &phone_paired_info->addr, sizeof(bt_addr_t));
			info->dev[j].a2dp = phone_paired_info->a2dp;
			info->dev[j].avrcp = phone_paired_info->avrcp;
			info->dev[j].hfp = phone_paired_info->hfp;
			info->dev[j].hfp_first = phone_paired_info->hfp_first;
			info->dev[j].hid = phone_paired_info->hid;
			j++;
		}
	}
	return paired_list_num;
}



void bt_manager_set_auto_reconnect_info(struct autoconn_info *info, uint8_t max_cnt,uint8_t mode)
{
	uint8_t write_cnt;
    uint8_t i,j;
    uint8_t update_mode = 0;

	write_cnt = (max_cnt > BT_MANAGER_SAVE_AUTOCONN_NUM) ? BT_MANAGER_SAVE_AUTOCONN_NUM : max_cnt;
    if((mode & AUTOCONN_INFO_TWS) != 0){
        for(i = 0; i < write_cnt; i++){
			if(info[i].addr_valid == 0){
				continue;
			}
		    if((info[i].tws_role == BTSRV_TWS_MASTER) || (info[i].tws_role == BTSRV_TWS_SLAVE)){
	            memcpy((char *)&nvram_reconn_info[0], (char *)&info[i], (sizeof(struct autoconn_info)));
				update_mode |= AUTOCONN_INFO_TWS;
				break;
		    }
        }
    }
    if((mode & AUTOCONN_INFO_PHONE) != 0){
		j = 1;
        for(i = 0; i < write_cnt; i++){
            if(info[i].addr_valid == 0){
				continue;
			}
		    if(info[i].tws_role == BTSRV_TWS_NONE){
	            memcpy((char *)&nvram_reconn_info[j], (char *)&info[i], (sizeof(struct autoconn_info)));
                update_mode |= AUTOCONN_INFO_PHONE;
                j++;
				if(j >= BT_MANAGER_SAVE_AUTOCONN_NUM){
					break;
				}
		    }
        }
    }
	SYS_LOG_INF("set_reconn_info_nvram:%d\n",update_mode);
	bt_manager_update_nvram_auto_conn_info(update_mode);
	//bt_manager_dump_paired_info();
}

int bt_manager_get_autoconn_dev(struct autoconn_info *info, int max_dev)
{
	struct bt_manager_context_t*  bt_manager = bt_manager_get_context();
	bt_manager_dev_info_t* dev = NULL;
	int cnt = 0;
	for (int i = 0; i < MAX_MGR_DEV; i++) {
		dev = &bt_manager->dev[i];

		if (dev->dev_type != BT_GAP_CONN_TYPE_BR) {
			continue;
		}

		if (dev->acl_connected && (dev->a2dp_connected | dev->avrcp_connected | dev->hfp_connected | dev->hid_connected)) {
			memcpy(&info[cnt].addr.val, dev->addr.val, sizeof(bt_addr_t));
			info[cnt].addr_valid = 1;
			info[cnt].tws_role = 0;
			info[cnt].active = dev->a2dp_active;
			info[cnt].a2dp = dev->a2dp_connected;
			info[cnt].avrcp = dev->avrcp_connected;
			info[cnt].hfp = dev->hfp_connected;
			info[cnt].hid = dev->hid_connected;
			if (dev->a2dp_connected && (!dev->hfp_connected)) {
				info[cnt].hfp_first = 0;
			} else {
				info[cnt].hfp_first = 1;
			}
			cnt++;
			if (cnt == max_dev) {
				return cnt;
			}
		}
	}
	return cnt;
}

void bt_manager_auto_connection_clear_device(bt_addr_t *addr)
{
	char addrstr[BT_ADDR_STR_LEN];

	hostif_bt_addr_to_str((const bt_addr_t *)addr, addrstr, BT_ADDR_STR_LEN);
	SYS_LOG_INF("autoconn clear %s ", addrstr);

	for (int i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
		if (nvram_reconn_info[i].tws_role == BTSRV_TWS_NONE &&
			nvram_reconn_info[i].addr_valid) {

			if(memcmp(&nvram_reconn_info[i].addr, addr, sizeof(bt_addr_t)) == 0){
				memset(&nvram_reconn_info[i], 0, sizeof(struct autoconn_info));
				SYS_LOG_INF("autoconn clear success");
				break;
			}
		}
	}
	bt_manager_update_nvram_auto_conn_info(AUTOCONN_INFO_PHONE);

}

void bt_manager_paired_info_update(void)
{
	struct autoconn_info *info, *tmpInfo;
    uint8_t connected_cnt, j, tws_paired = 0;
	int8_t i;
    uint8_t mode = 0;
    uint8_t phone_num = 0;

	info = bt_manager_mem_malloc(sizeof(struct autoconn_info)*BT_MANAGER_SAVE_AUTOCONN_NUM*2);
	if (!info) {
		SYS_LOG_ERR("info_update failed");
		goto update_exit;
	}

	tmpInfo = info;
	tmpInfo += BT_MANAGER_SAVE_AUTOCONN_NUM;
	memset(info, 0, (sizeof(struct autoconn_info)*BT_MANAGER_SAVE_AUTOCONN_NUM*2));
	connected_cnt = bt_manager_get_autoconn_dev(tmpInfo, BT_MANAGER_SAVE_AUTOCONN_NUM);
	if (connected_cnt == 0) {
		SYS_LOG_WRN("No device connected");
		goto update_exit;
	}
	SYS_LOG_INF("connected device %d", connected_cnt);
	/* Only save one tws device info */
	for (i = 0; i < connected_cnt; i++) {
		if((tmpInfo[i].tws_role == BTSRV_TWS_SLAVE) || (tmpInfo[i].tws_role == BTSRV_TWS_MASTER)){
			tws_paired = 1;

		#ifdef CONFIG_USE_SHARE_TWS_MAC
			if(tmpInfo[i].tws_role == BTSRV_TWS_MASTER){
				btif_dm_br_read_local_mac(&tmpInfo[i].addr); //将列表中地址替换成自己
			}
        #endif
			memcpy(&info[0],&tmpInfo[i],sizeof(struct autoconn_info));
            break;
		}
	}

	j = 1;
	//for (i = 0; i < connected_cnt; i++) {
    for (i = (connected_cnt - 1); i >= 0; i--) {
	    if(tmpInfo[i].tws_role == BTSRV_TWS_NONE){
            memcpy(&info[j],&tmpInfo[i],sizeof(struct autoconn_info));
            j++;
		    phone_num++;
		    if(j >= BT_MANAGER_SAVE_AUTOCONN_NUM){
				break;
		    }
        }
	}

	bt_manager_get_auto_reconnect_info(tmpInfo, BT_MANAGER_SAVE_AUTOCONN_NUM);

	if((tws_paired == 0) && (tmpInfo[0].addr_valid)){
		memcpy(&info[0], &tmpInfo[0], sizeof(struct autoconn_info));
	}

	for (i = 1; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++){
		if (tmpInfo[i].addr_valid){
			//for (j = 1; j < BT_MANAGER_SAVE_AUTOCONN_NUM; j++) {
			for (j = 1; j <= phone_num; j++) {
				if (!memcmp(tmpInfo[i].addr.val, info[j].addr.val, sizeof(bt_addr_t))){
					info[j].a2dp |= tmpInfo[i].a2dp;
					info[j].avrcp |= tmpInfo[i].avrcp;
					info[j].hfp |= tmpInfo[i].hfp;
					info[j].hid |= tmpInfo[i].hid;
					info[j].active |= tmpInfo[i].active;
					tmpInfo[i].addr_valid = 0;
					break;
				}
			}
			//if ((j == BT_MANAGER_SAVE_AUTOCONN_NUM) && (phone_num < (BT_MANAGER_SAVE_AUTOCONN_NUM -1))){
			if ((j == (phone_num + 1)) && (phone_num < (BT_MANAGER_SAVE_AUTOCONN_NUM -1))){
				memcpy(&info[phone_num + 1], &tmpInfo[i], sizeof(struct autoconn_info));
				phone_num++;
			}
		}
	}
	bt_manager_get_auto_reconnect_info(tmpInfo, BT_MANAGER_SAVE_AUTOCONN_NUM);
    for (j = 0; j < BT_MANAGER_SAVE_AUTOCONN_NUM; j++){
        if(memcmp(&info[j],&tmpInfo[j],sizeof(struct autoconn_info))){
            if(info[j].tws_role == BTSRV_TWS_NONE){
                mode |= AUTOCONN_INFO_PHONE;
            }
            else{
                mode |= AUTOCONN_INFO_TWS;
            }
        }
    }
#ifndef CONFIG_USE_SHARE_TWS_MAC
    if ((btif_tws_get_dev_role() == BTSRV_TWS_SLAVE) && ((mode & AUTOCONN_INFO_PHONE) != 0)) {
	    SYS_LOG_INF("mode:%d\n",mode);
	        mode &= (~AUTOCONN_INFO_PHONE);
		SYS_LOG_INF("Do not store phone info into vram:%d\n",mode);
	}
#endif
    if(mode){
	    bt_manager_set_auto_reconnect_info(info, BT_MANAGER_SAVE_AUTOCONN_NUM,mode);
    }

update_exit:
	if (info) {
		bt_manager_mem_free(info);
	}
}


void bt_manager_clear_paired_info(int mode)
{
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();
	int _mode = 0;
    SYS_LOG_INF("mode:%d ",mode);

	for (int i = 0; i < BT_MANAGER_SAVE_AUTOCONN_NUM; i++) {
		if ((nvram_reconn_info[i].tws_role != BTSRV_TWS_NONE && mode == BTSRV_BR_CONN_DEVICE_TWS)
			|| (nvram_reconn_info[i].tws_role == BTSRV_TWS_NONE && mode == BTSRV_BR_CONN_DEVICE_PHONE)
			|| (mode == BTSRV_BR_CONN_DEVICE_ALL)) {
			if(nvram_reconn_info[i].tws_role == BTSRV_TWS_NONE){
				_mode |= AUTOCONN_INFO_PHONE;
			}
            else{
			    _mode |= AUTOCONN_INFO_TWS;
            }
			memset(&nvram_reconn_info[i], 0, sizeof(struct autoconn_info));	
			continue;
		}
	}
	SYS_LOG_INF("nvram_cls:%d \n",_mode);
	bt_manager_update_nvram_auto_conn_info(_mode);

	if (cfg_feature->sp_clear_linkkey) 
	{
		btif_dm_br_clean_all_link_key();
	}

#ifdef CONFIG_TWS
	if((mode & AUTOCONN_INFO_TWS) != 0){
	   //btsrv_event_notify(MSG_BTSRV_TWS, MSG_BTSRV_TWS_CLEAR_LIST_COMPLETE, NULL);
	}
#endif

}
