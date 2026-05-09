/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager genarate bt mac and name.
 */
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"


#define MAC_STR_LEN		(12+1)	/* 12(len) + 1(NULL) */
#define BT_NAME_LEN		(32+1)	/* 32(len) + 1(NULL) */
#define BT_PRE_NAME_LEN	(20+1)	/* 10(len) + 1(NULL) */

static void bt_manager_bt_name(uint8_t *mac_str)
{
	uint8_t bt_name[BT_NAME_LEN];
	uint8_t len = 0;
	uint8_t *cfg_name = CFG_BT_NAME;
	int ret;
	bt_manager_base_config_t *cfg_base = bt_manager_get_base_config();

	memset(bt_name, 0, BT_NAME_LEN);
	ret = bt_manager_property_get(cfg_name, bt_name, (BT_NAME_LEN-1));
	if (ret < 0) {
	    len = strlen(cfg_base->bt_device_name);
		if (len > 0) {
	        memcpy(bt_name, cfg_base->bt_device_name, len);
	        bt_manager_property_set_factory(cfg_name, cfg_base->bt_device_name, len);
		}
	}
	else
	{
		len = MIN(strlen(bt_name), sizeof(cfg_base->bt_device_name) - 1);
		if (len > 0)
		{
           memcpy(cfg_base->bt_device_name,bt_name,len);
		   cfg_base->bt_device_name[len] = '\0';
		}	
	}
	SYS_LOG_INF("%s: %s", cfg_name, bt_name);

	cfg_name = CFG_BLE_NAME;
	memset(bt_name, 0, BT_NAME_LEN);
	ret = bt_manager_property_get(cfg_name, bt_name, (BT_NAME_LEN-1));
	//SYS_LOG_INF("%s: %s: %d", cfg_name, bt_name,ret);
	if (ret < 0) {
	    len = strlen(cfg_base->bt_device_name);
		if (len > 0) {
	        memcpy(bt_name, cfg_base->bt_device_name, len);
			if ((len + 3) <= BT_NAME_LEN) {
				memcpy(&bt_name[len], "_LE", 3);
				len += 3;
			}
	        bt_manager_property_set_factory(cfg_name, bt_name, len);
		}
	}
	SYS_LOG_INF("%s: %s", cfg_name, bt_name);
}


void bt_manager_bt_mac(uint8_t *mac_str)
{
	uint8_t mac[6], i, used_random;
	int ret;
	bt_manager_base_config_t *cfg_base = bt_manager_get_base_config();

	ret = bt_manager_property_get(CFG_BT_MAC, mac_str, (MAC_STR_LEN-1));
	if (ret < (MAC_STR_LEN-1)) {
		//SYS_LOG_WRN("ret: %d", ret);
		used_random = bt_manager_config_get_gen_mac_method(mac);
		if (used_random) {
			bt_manager_config_set_pre_bt_mac(mac);
			memcpy(&mac[3], &cfg_base->bt_random_number, 3);
			for (i = 3; i < 6; i++) {
				if (mac[i] == 0)
					mac[i] = 0x01;
			}
		}

		bin2hex(mac, 6, mac_str, 13);
		bt_manager_property_set_factory(CFG_BT_MAC, mac_str, (MAC_STR_LEN-1));
	} else {
		hex2bin(mac_str, 12, mac, 6);
		bt_manager_updata_pre_bt_mac(mac);
	}

	memcpy(cfg_base->bt_address,mac,6);

	SYS_LOG_INF("BT MAC: %s", mac_str);
}

void bt_manager_check_mac_name(void)
{
	uint8_t mac_str[MAC_STR_LEN];

	memset(mac_str, 0, MAC_STR_LEN);
	bt_manager_bt_mac(mac_str);
	bt_manager_bt_name(mac_str);
}

static int bt_manager_get_name(uint8_t *cfg_name, uint8_t *buffer, int buffer_len)
{
	int ret = 0;
	uint8_t bt_name[BT_NAME_LEN];
	
	if (!cfg_name || !buffer){
		return -1;
	}

	memset(bt_name, 0, BT_NAME_LEN);
	memset(buffer, 0, buffer_len);
	
	ret = bt_manager_property_get(cfg_name, bt_name, (BT_NAME_LEN-1));
	if ((ret > 0) && (ret <= buffer_len)) {
		memcpy(buffer, bt_name, ret);
		ret = 0;
	}else{

		ret = -1;
	}
	SYS_LOG_INF("%s: %s, %d", cfg_name, bt_name, ret);
	return ret;
}


static int bt_manager_set_name(uint8_t *cfg_name, uint8_t *name)
{
	uint8_t len = 0;

    if (!cfg_name || !name)
	{
		return -1;
	}

	len = strlen(name);
	if (len > (BT_NAME_LEN-1)){
		SYS_LOG_ERR("name too long");
		return -1;
	}

	if (len > 0) {
		bt_manager_property_set_factory(cfg_name, name, len);
	}
	
	SYS_LOG_INF("%s: %s", cfg_name, name);
	return 0;
}


int bt_manager_br_set_name(uint8_t *name)
{
	bt_manager_set_name(CFG_BT_NAME, name);
	btif_dm_br_write_local_device_name(name, strlen(name));
	return 0;
}

int bt_manager_br_get_name(uint8_t *name, int name_len)
{
	return bt_manager_get_name(CFG_BT_NAME, name, name_len);
}


int bt_manager_ble_set_name(uint8_t *name)
{
	return bt_manager_set_name(CFG_BLE_NAME, name);
}

int bt_manager_ble_get_name(uint8_t *name, int name_len)
{
	return bt_manager_get_name(CFG_BLE_NAME, name, name_len);
}


int bt_manager_umr_set_name(uint8_t *name)
{
	return bt_manager_set_name(CFG_BLE_AUDIO, name);
}

int bt_manager_umr_get_name(uint8_t *buffer, int buffer_len)
{
	
	return bt_manager_get_name(CFG_BLE_AUDIO, buffer, buffer_len);
}


int bt_manager_get_bt_mac(uint8_t *buffer, int buffer_len)
{
	if (buffer_len < 6){
		SYS_LOG_ERR("buffer length too short\n");
		return -1;
	}
		
	uint8_t mac_str[MAC_STR_LEN];
	memset(buffer, 0, buffer_len);
	bt_manager_bt_mac(mac_str); 	
	hex2bin(mac_str, 12, buffer, 6);

	return 0;
}




