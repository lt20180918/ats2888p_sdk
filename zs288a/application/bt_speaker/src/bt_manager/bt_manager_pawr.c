/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt pawr manager.
 */
#define SYS_LOG_DOMAIN "btmgr_pawr"

#include <bt_manager_pawr.h>
#include "bt_manager_internal.h"
#include "bt_manager_property.h"
#include "bt_manager_mem.h"

#include <zephyr/sys/byteorder.h>
#include <acts_ringbuf.h>
#include "bt_manager_property.h"


#define RUNNING_DIFF(end, start)	((uint32_t)((long)(end) - (long)(start)))


/******************************************************************/
//pawr  adv
#ifdef CONFIG_BT_PAWR

//#define CONFIG_PAWR_RSP_DEBUG
#define BT_MGR_PAWR_DEBUG  0

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
#define NUM_RSP_SLOTS	  1
#define NUM_SUBEVENTS	  1
#define RESPONSE_SLOT     0

static btsrv_le_adv_handle_t pawr_adv_handle = BTSRV_LE_ADV_INVALID_HANDLE;

#else
#define NUM_RSP_SLOTS	  2
#define NUM_SUBEVENTS	  2
#define RESPONSE_SLOT     1 
#endif


#define PAWR_SEND_BUFF_SIZE 512
#define PAWR_RSP_BUFF_SIZE 512
#define PAWR_RSP_DATA_COUNT 2

#define PAWR_MAX_SUBEVENT_DATA_LEN 59
#define PAWR_MAX_RSP_DATA_LEN      59

#define RSP_SLOT_SPACING       2 //((PAWR_MAX_RSP_DATA_LEN + 3)*4/125)

#define PER_SYNC_TIMEOUT  0xaa
#define PAWR_CREATE_SYNC_TIME		(20*1000)		/* 20s */
#define PAWR_SYNC_TIMEOUT_MS ((PER_SYNC_TIMEOUT-15)*10*1000) //1.55s

#define RECV_WARNING_TIME_MS		(300*1000)		/* 300ms */


#define PAWR_VND_AD_ITEM  (2)

#ifdef  CONFIG_PAWR_RSP_DEBUG
#define PAWR_VND_RSP_AD_ITEM  (4)
static uint32_t seq_number = 0;
#else
#define PAWR_VND_RSP_AD_ITEM  (3)
#endif


static uint8_t pawr_name[33];
static uint8_t pawr_force_mac[7] = {0};

static uint32_t pawr_notify_feature = 0;
static uint32_t pawr_filter_feature = 0;


struct pawr_mgr_adv_info {
	btsrv_le_adv_handle_t handle;

	uint8_t advertising : 1;
    uint8_t ea_start : 1;
	uint8_t pa_start : 1;
    uint8_t remote_dev_flag;
    uint8_t pending_release;
    bt_addr_le_t local_ble_addr;
	bt_addr_le_t remote_ble_addr;
    uint8_t pawr_subevent_data[PAWR_MAX_SUBEVENT_DATA_LEN];
    uint8_t pawr_send_buff[PAWR_SEND_BUFF_SIZE];
    uint8_t pawr_send_data_len;

    struct acts_ringbuf *pawr_send_cache_buff;
	bt_pawr_vnd_rsp_cb rsp_cb;
	uint32_t last_time;
	struct bt_data ad_data[PAWR_VND_AD_ITEM];
	bt_le_ad_data_t adv_data;
};

struct pawr_mgr_receive_info {
	btsrv_le_scan_handle_t scan_handle;
    bool per_adv_found;
	bt_addr_le_t local_ble_addr;
    uint8_t pending_release;
    uint8_t per_sid;
    uint8_t pa_synced;
    uint8_t pawr_rsp_data_len;
	uint8_t rsp_data_expect_count;
	uint8_t rsp_data_send_count;
    uint8_t pawr_rsp_data[PAWR_MAX_RSP_DATA_LEN];
    uint8_t pawr_rsp_buff[PAWR_RSP_BUFF_SIZE];
    struct acts_ringbuf *pawr_rsp_cache_buff;
	btsrv_le_pa_sync_handle_t sync_handle;
	bt_pawr_vnd_rec_cb rec_data_cb;
	struct bt_le_scan_param scan_param;
	int rssi;
	struct bt_data ad_data[PAWR_VND_RSP_AD_ITEM];
	bt_le_ad_data_t adv_data;
};

struct pawr_mgr_adv_info *pawr_adv_info = NULL;
struct pawr_mgr_receive_info *pawr_receive_info = NULL;
static os_work_delayable pawr_sync_create_work;
static bool pawr_start = false;




static struct bt_le_adv_param ext_adv_params = {
	/* BT_LE_EXT_ADV_NCONN */
	.id = BT_ID_DEFAULT,
	/* [150ms, 150ms] by default */
	.interval_min = BT_GAP_ADV_FAST_INT_MAX_2,
	.interval_max = BT_GAP_ADV_FAST_INT_MAX_2,
    .options = BT_LE_ADV_OPT_EXT_ADV | BT_LE_ADV_OPT_USE_IDENTITY,
	.sid = BT_EXT_ADV_SID_PAWR,
};


extern int tws_pawr_event_callback(int event, void* extra, int extra_len);

static bt_status_t pawr_le_adv_event_cb(btsrv_le_adv_handle_t handle, btsrv_le_adv_event_t evt, void *param);
static bt_status_t pawr_le_pa_event_cb(btsrv_le_adv_handle_t handle, btsrv_le_pa_event_t evt, void *param);


int bt_manager_get_pawr_adv_handle(void)
{
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
		return pawr_adv_handle;
#else
	if (pawr_adv_info){
		return pawr_adv_info->handle;
	}else{
		return BTSRV_LE_ADV_INVALID_HANDLE;
	}
#endif
}


int bt_manager_get_pawr_sync_handle(void)
{
	if (pawr_receive_info){
		return pawr_receive_info->sync_handle;
	}else{
		return BTSRV_LE_INVALID_PA_SYNC_HANDLE;
	}
}

static void pawr_check_remote_dev_sync_lost(void)
{
	uint32_t curr_time;
	//int err = 0;
	uint32_t diff;

	if (!pawr_adv_info){
		SYS_LOG_WRN("pawr_adv_info null\n");
		return;
	}

	curr_time = k_cycle_get_32();


	if ((pawr_adv_info->last_time) && pawr_adv_info->remote_dev_flag) {

		diff = k_cyc_to_us_floor32(RUNNING_DIFF(curr_time, pawr_adv_info->last_time));
		if (diff >= RECV_WARNING_TIME_MS) {
			SYS_LOG_INF("lost %d.%dms\n",diff/1000, diff%1000);
		}

		if (diff >= PAWR_SYNC_TIMEOUT_MS) {
			pawr_adv_info->remote_dev_flag = 0;
			pawr_adv_info->last_time = 0;
			SYS_LOG_INF("lost:\n");

			tws_pawr_event_callback(BT_PAWR_SYNC_LOST, NULL, 0);
#if 0
			if (!pawr_adv_info){
				return;
			}

			if ((pawr_adv_info->handle != BTSRV_LE_ADV_INVALID_HANDLE) && (!pawr_adv_info->pending_release)) {
				err = btif_le_adv_start(pawr_adv_info->handle, BT_LE_EXT_ADV_START_DEFAULT);
				SYS_LOG_INF("restart ext adv:%d \n",err);
			}
#endif
		}
	}
}

static void pawr_data_request_cb(bt_le_ad_data_t **data_out)
{
	uint8_t p_buf[3];
	uint8_t p_size;
	int ret;
	bt_le_ad_data_t *adv_data;
	uint8_t *buf;
	uint8_t ad_count = 0;
	uint8_t offset = 0;

	pawr_check_remote_dev_sync_lost();

	if (!pawr_adv_info){
		SYS_LOG_WRN("pawr_adv_info null\n");
		return;
	}

	os_sched_lock();

	adv_data = &pawr_adv_info->adv_data;
	buf = pawr_adv_info->pawr_subevent_data;
	
	if (acts_ringbuf_length(pawr_adv_info->pawr_send_cache_buff) < 2){
		if (pawr_adv_info->pawr_send_data_len != 0) {
			goto re_send_data;
		} else {
			goto err_exit;
		}
	}

    ret = acts_ringbuf_get(pawr_adv_info->pawr_send_cache_buff, p_buf, 1);
	if (ret != 1) {
		SYS_LOG_WRN("want read %d bytes\n", ret);
		goto err_exit;
	}
	p_size = p_buf[0];
    ret = acts_ringbuf_get(pawr_adv_info->pawr_send_cache_buff, pawr_adv_info->pawr_subevent_data, p_size);
	if (ret != p_size) {
		SYS_LOG_WRN("want read %d(%d) bytes\n", p_size,ret);
	}

	pawr_adv_info->pawr_send_data_len = p_size;

re_send_data:
	os_sched_unlock();

	adv_data->count = PAWR_VND_AD_ITEM;
	adv_data->data = pawr_adv_info->ad_data;
	offset = 0;
	for (ad_count = 0; ad_count < adv_data->count; ad_count++) {
		adv_data->data[ad_count].data_len = buf[offset] - 1;//only data len
		offset++;
		adv_data->data[ad_count].type = buf[offset];
		offset++;
		adv_data->data[ad_count].data = &buf[offset];
		offset += adv_data->data[ad_count].data_len;
#if BT_MGR_PAWR_DEBUG
		printk("pawr_data_request_cb L:%d,T:0x%x\n",adv_data->data[ad_count].data_len, adv_data->data[ad_count].type);
#endif
	}

	*data_out = adv_data;
    return;

err_exit:
    os_sched_unlock();
}

static bool get_address(struct bt_data *data, void *user_data)
{
	bt_addr_le_t *addr = user_data;

	if (data->type == BT_DATA_LE_BT_DEVICE_ADDRESS) {
		addr->type = data->data[0];
		memcpy(addr->a.val, data->data + 1, sizeof(addr->a.val));
		return false;
	}

	return true;
}

static bool data_cb(struct bt_data *data, void *user_data)
{
	char *name = user_data;
	uint8_t len;

	switch (data->type) {
	case BT_DATA_NAME_SHORTENED:
	case BT_DATA_NAME_COMPLETE:
		len = MIN(data->data_len, NAME_LEN - 1);
		memcpy(name, data->data, len);
		name[len] = '\0';
		return false;
	default:
		return true;
	}
}


static bool pawr_match_info_cb(struct bt_data *data, void *user_data)
{
	pawr_match_info_t *minfo = (pawr_match_info_t*)user_data;
	uint8_t len;

	switch (data->type) {
	case BT_DATA_PAWR_MATCH_INFO:
		len = MIN(data->data_len, sizeof(pawr_match_info_t));
		memcpy(minfo, data->data, len);
		return false;
	default:
		return true;
	}
}



static bool pawr_get_vnd_rsp_data(struct bt_data *data, void *user_data)
{
	//u16_t *ver = (u16_t *)user_data;
	//printk("vnd_type:%d\n",data->type);
	switch (data->type) {
	case BT_DATA_PAWR_TWS_DATA:
		//printk("%d,%x,%x,%x,%x\n",data->data_len,data->data[0],data->data[1],data->data[2],data->data[3]);
		//*ver = pawr_vnd_protocol_deal(data->data,data->data_len,0);
		if (pawr_adv_info->rsp_cb) {
			pawr_adv_info->rsp_cb(data->data,data->data_len);
		}
		return false;
	default:
		return true;
	} 
}
static void pawr_response_cb(bt_le_ad_data_t *adv_data)
{
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();
	bt_addr_le_t p_peer;
	char addr_str[BT_ADDR_LE_STR_LEN];
	int err = 0;
	char name[NAME_LEN];
	uint8_t idx;
	struct bt_data *ad_data;

	for (idx = 0; idx < adv_data->count; idx++) {
		ad_data = &adv_data->data[idx];
		if (!get_address(ad_data, (void *)&p_peer)) {
			break;
		}
	}

	if (0 == pawr_adv_info->remote_dev_flag) {
		if ((pair_cfg->pair_key_mode != 1) && (1 == pawr_force_mac[0])) {
			if (memcmp(&p_peer.a.val[0], &pawr_force_mac[1], 6)) {
				SYS_LOG_INF("peer addr not match[%02X:%02X:%02X:%02X:%02X:%02X]\n",
					p_peer.a.val[0],p_peer.a.val[1],p_peer.a.val[2],
					p_peer.a.val[3],p_peer.a.val[4],p_peer.a.val[5]);
				return;
			}
			SYS_LOG_INF("mac match.\n");
		} else {
			(void)memset(name, 0, sizeof(name));
			for (idx = 0; idx < adv_data->count; idx++) {
				ad_data = &adv_data->data[idx];
				if (!data_cb(ad_data, name)) {
					break;
				}
			}
			printk(":%s \n",name);
			if (strcmp(name, pawr_name)) {
				SYS_LOG_INF("name not match.\n");
				return;
			}
			SYS_LOG_INF("name match.\n");
		}
	}

    if (!(pawr_adv_info->remote_dev_flag)) {
       memcpy(&(pawr_adv_info->remote_ble_addr),&p_peer,sizeof(p_peer));
	   bt_addr_le_to_str(&p_peer, addr_str, sizeof(addr_str));
	   printk("sync_dev:%s\n", addr_str);
	   pawr_adv_info->remote_dev_flag = 1;
	   for (idx = 0; idx < adv_data->count; idx++) {
		   ad_data = &adv_data->data[idx];
		   if (!pawr_get_vnd_rsp_data(ad_data, NULL)) {
			   break;
		   }
	   }
	   //todo 1v1 : close ext adv?
	   err = btif_le_adv_stop(pawr_adv_info->handle);
	   tws_pawr_event_callback(BT_PAWR_SYNCED, &p_peer, sizeof(bt_addr_le_t));
	   
	   SYS_LOG_INF("ext adv stop:%d \n",err);
	} else {		
	   if (memcmp(&p_peer, &(pawr_adv_info->remote_ble_addr),sizeof(p_peer)) != 0) {
		/* No address found */
		return;
	   }		
	}

	os_sched_lock();
    pawr_adv_info->last_time = k_cycle_get_32();
    os_sched_unlock();

	for (idx = 0; idx < adv_data->count; idx++) {
		ad_data = &adv_data->data[idx];
		if (!pawr_get_vnd_rsp_data(ad_data, NULL)) {
			break;
		}
	}

}

static int pawr_adv_init_bufs(void)
{
    int res;

	pawr_adv_info = bt_manager_mem_malloc(sizeof(struct pawr_mgr_adv_info));
	if (!pawr_adv_info) {
		SYS_LOG_ERR("pawr adv info malloc failed\n");
		res = -ENOMEM;
		goto err_exit;		
	}
	memset(pawr_adv_info,0,sizeof(struct pawr_mgr_adv_info));

    pawr_adv_info->pawr_send_cache_buff = bt_manager_mem_malloc(sizeof(struct acts_ringbuf));

	if (!pawr_adv_info->pawr_send_cache_buff) {
		res = -ENOMEM;
		SYS_LOG_ERR("send cache malloc failed\n");
		goto err_exit;
	}
    memset(pawr_adv_info->pawr_send_cache_buff,0,sizeof(struct acts_ringbuf));
	acts_ringbuf_init(pawr_adv_info->pawr_send_cache_buff,
				pawr_adv_info->pawr_send_buff,
				PAWR_SEND_BUFF_SIZE);
    return 0;

err_exit:

	if (pawr_adv_info) {
		bt_manager_mem_free(pawr_adv_info);
		pawr_adv_info = NULL;
	}	
	return res;	
}

static int pawr_adv_deinit_bufs(void)
{
    if (!pawr_adv_info){
 		return -ENOMEM;   
	}
    
	os_sched_lock();
	if (pawr_adv_info->pawr_send_cache_buff) {
		bt_manager_mem_free(pawr_adv_info->pawr_send_cache_buff);
		pawr_adv_info->pawr_send_cache_buff = NULL;
	}
	if (pawr_adv_info){
		bt_manager_mem_free(pawr_adv_info);
		pawr_adv_info = NULL;
	}
    os_sched_unlock();

    return 0;
}

#define PAWR_EXT_AD_ITEMS (3)
int bt_manager_pawr_set_ext_adv(uint8_t *buf, uint16_t len)
{
	struct bt_data ad_data[PAWR_EXT_AD_ITEMS];
	int items = 0;
	int err;
	bt_le_ad_data_t adv_data = {0};

	if (!pawr_adv_info || (pawr_adv_info->handle == BTSRV_LE_ADV_INVALID_HANDLE)) {
		SYS_LOG_ERR("pawr_adv is null.\n");
		return -EALREADY;
	}

	//item 0
	ad_data[items].type = BT_DATA_NAME_COMPLETE;
	ad_data[items].data_len = strlen(pawr_name);
	ad_data[items].data = pawr_name;
	items++;

	//item 1
	pawr_match_info_t minfo;
	memset(&minfo, 0, sizeof(pawr_match_info_t));
	if (pawr_force_mac[0] == 1){
		memcpy((void*)&(minfo.peer),(void*)pawr_force_mac, sizeof(bt_addr_le_t));
	}
	minfo.feature = pawr_notify_feature;
	ad_data[items].type = BT_DATA_PAWR_MATCH_INFO;
	ad_data[items].data_len = sizeof(pawr_match_info_t);
	ad_data[items].data = (uint8_t*)&minfo;
	items++;

	//item 2
	ad_data[items].type = BT_DATA_PAWR_TWS_DATA;
	ad_data[items].data_len = len;
	ad_data[items].data = buf;
	items++;

	adv_data.count = items;
	adv_data.data = ad_data;
	err = btif_le_adv_set_adv_data(pawr_adv_info->handle, &adv_data);
	if (err != 0) {
		printk("set data: %d", err);
		return err;
	}

	return 0;
}

#endif /* #ifdef CONFIG_BT_PAWR */

int bt_manager_pawr_vnd_per_send(uint8_t *buf,uint8_t len, uint8_t type)
{
#ifdef CONFIG_BT_PAWR
	uint8_t ad_data[3];
	int ret = 0;
	int total_data_len = 0;
	pawr_match_info_t minfo;

	if (len > PAWR_MAX_SUBEVENT_DATA_LEN) {
		SYS_LOG_WRN("data too long \n");
		return -ENOMEM;
	}   
	if (!pawr_adv_info) {
		return -ENOMEM;
	}
	os_sched_lock();

	total_data_len = 1 + 2 + sizeof(pawr_match_info_t) + 2 + len;

	if (acts_ringbuf_space(pawr_adv_info->pawr_send_cache_buff) < total_data_len ) {
		SYS_LOG_WRN("no spc");
		goto err_exit;
	}

	memset(&minfo, 0, sizeof(pawr_match_info_t));
	memcpy((void*)&(minfo.peer),(void*)&(pawr_adv_info->remote_ble_addr), sizeof(bt_addr_le_t));

	ad_data[0] = 2 + sizeof(pawr_match_info_t) + 2 + len; //total data len

	ad_data[1] = sizeof(pawr_match_info_t) + 1; // data len + type
	ad_data[2] = BT_DATA_PAWR_MATCH_INFO;
	ret = acts_ringbuf_put(pawr_adv_info->pawr_send_cache_buff, ad_data, 3);
	if (ret != 3) {
		SYS_LOG_WRN("want write (%d) bytes\n",ret);
	}
	ret = acts_ringbuf_put(pawr_adv_info->pawr_send_cache_buff, (void*)&minfo, sizeof(pawr_match_info_t));
	if (ret != sizeof(pawr_match_info_t)) {
		SYS_LOG_WRN("want write %d(%d) bytes\n", len, ret);
	}
	//printk("%d,%x,%x,%x,%x\n",peer_addr_len,peer_addr[0],peer_addr[1],peer_addr[2],peer_addr[3]);

	ad_data[0] = len + 1; // data len + type
	ad_data[1] = type;
	ret = acts_ringbuf_put(pawr_adv_info->pawr_send_cache_buff, ad_data, 2);
#if BT_MGR_PAWR_DEBUG
	printk("vnd_per_send L:%d,T:0x%x\n",len, type);
#endif

	if (ret != 2) {
		SYS_LOG_WRN("want write (%d) bytes\n",ret);
	}
	ret = acts_ringbuf_put(pawr_adv_info->pawr_send_cache_buff, buf, len);
    os_sched_unlock();
    if (ret != len) {
		SYS_LOG_WRN("want write %d(%d) bytes\n", len, ret);
	}
	return ret;

err_exit:
    os_sched_unlock();
    return -ENOMEM;
#else

   return 0;

#endif  /*#ifdef CONFIG_BT_PAWR*/  
} 


bool bt_manager_pawr_in_adv(void)
{
	if (pawr_adv_info){
		return true;
	}else{
		return false;
	}
}

int bt_manager_pawr_adv_start(bt_pawr_vnd_rsp_cb cb, bt_mgr_pawr_start_param_t *params)
{	
#ifdef CONFIG_BT_PAWR

	int err;
	btsrv_le_pa_param_t *pa_param = &params->pa_param;
	btsrv_le_pawr_param_t *ext_pawr_param = &params->ext_pawr_param;

	if (!params) {
		SYS_LOG_ERR("params err");
		return -EINVAL;
	}

	if (pawr_adv_info){
		SYS_LOG_WRN("%p", pawr_adv_info);
	}

	if ((pawr_adv_info != NULL) && (pawr_adv_info->advertising)) {
		pawr_adv_info->rsp_cb = cb;
		SYS_LOG_INF("already");
		return -EALREADY;
	}

	err = pawr_adv_init_bufs();
	if (err) {
		SYS_LOG_ERR("Failed to init bufs (err %d)\n", err);
	}
	pawr_adv_info->rsp_cb = cb;

    err = bt_manager_property_get("PAWR_NAME", pawr_name,
			sizeof(pawr_name) - 1);
	if (err <= 0) {
		SYS_LOG_WRN("failed to get pawr name\n");
		memcpy(pawr_name, PAWR_NAME, PAWR_NAME_LEN);
	}

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	if (BTSRV_LE_ADV_INVALID_HANDLE == pawr_adv_handle){
		if (params->extadv_param){
			pawr_adv_handle = btif_le_adv_create(params->extadv_param, pawr_le_adv_event_cb);
		}else{
			pawr_adv_handle = btif_le_adv_create(&ext_adv_params, pawr_le_adv_event_cb);
		}
	}
	pawr_adv_info->handle = pawr_adv_handle;
#else
	/* Create a non-connectable non-scannable advertising set */
	if (params->extadv_param){
		pawr_adv_info->handle = btif_le_adv_create(params->extadv_param, pawr_le_adv_event_cb);
	}else{
		pawr_adv_info->handle = btif_le_adv_create(&ext_adv_params, pawr_le_adv_event_cb);
	}
#endif


	if (BTSRV_LE_ADV_INVALID_HANDLE == pawr_adv_info->handle) {
		SYS_LOG_ERR("Failed to create advertising set\n");
		return 0;
	}

	/* Set periodic advertising parameters */
	pa_param->options = 0;
	ext_pawr_param->num_subevents = NUM_SUBEVENTS;
	ext_pawr_param->response_slot_spacing = RSP_SLOT_SPACING;
	ext_pawr_param->num_response_slots = NUM_RSP_SLOTS;

	SYS_LOG_INF("per_param:%d,%d,%d,%d \n", pa_param->interval_min, ext_pawr_param->subevent_interval,
		    ext_pawr_param->response_slot_delay, ext_pawr_param->response_slot_spacing);

	err = btif_le_pa_set_param(pawr_adv_info->handle, pa_param, ext_pawr_param, pawr_le_pa_event_cb);
	if (err) {
		printk("Failed to set periodic advertising parameters (err %d)\n", err);
		return 0;
	}

	/* Enable Periodic Advertising */
	err = btif_le_pa_start(pawr_adv_info->handle);
	if (err) {
		printk("Failed to enable periodic advertising (err %d)\n", err);
		return 0;
	}

	btif_dm_le_read_local_mac(&(pawr_adv_info->local_ble_addr));

	SYS_LOG_INF("Start PADV: %s, local[%02X:%02X:%02X:%02X:%02X:%02X]\n",pawr_name,
		pawr_adv_info->local_ble_addr.a.val[0], pawr_adv_info->local_ble_addr.a.val[1],
		pawr_adv_info->local_ble_addr.a.val[2],pawr_adv_info->local_ble_addr.a.val[3],
		pawr_adv_info->local_ble_addr.a.val[4],pawr_adv_info->local_ble_addr.a.val[5]);

	err = btif_le_adv_start(pawr_adv_info->handle, BT_LE_EXT_ADV_START_DEFAULT);
	if (err) {
		printk("Failed to start extended advertising (err %d)\n", err);
		return 0;
	}
	pawr_adv_info->advertising = 1;

#endif /* #ifdef CONFIG_BT_PAWR */

	return 0;	
}

int bt_manager_pawr_adv_stop(void)
{
#ifdef CONFIG_BT_PAWR
	int err = 0;
	uint8_t timeouts = 10;

	SYS_LOG_INF("%p", pawr_adv_info);
	if (!pawr_adv_info) {
		return -ENOMEM;
	}
	pawr_adv_info->pending_release = 1;
	if (pawr_adv_info->handle != BTSRV_LE_ADV_INVALID_HANDLE) {

		/* Stop periodic advertising */
		err = btif_le_pa_stop(pawr_adv_info->handle);
		if (err) {
			SYS_LOG_ERR("per_adv: %d", err);
			return err;
		}

		/* Stop extended advertising */
		err = btif_le_adv_stop(pawr_adv_info->handle);
		if (err) {
			SYS_LOG_ERR("ext_adv: %d", err);
			//return err;
		}

#ifndef CONFIG_BT_PAWR_BIS_SHARED_PA
		btif_le_adv_delete(pawr_adv_info->handle);
#endif
		SYS_LOG_INF("ea_start:%d, pa_start:%d", pawr_adv_info->ea_start, pawr_adv_info->pa_start);
		while(pawr_adv_info->ea_start || pawr_adv_info->pa_start)
		{
			if (!timeouts){
				break;
			}
			os_sleep(5);
			timeouts--;
		}
		SYS_LOG_INF("ea_start:%d, pa_start:%d", pawr_adv_info->ea_start, pawr_adv_info->pa_start);

	}
	pawr_adv_deinit_bufs();
	return err;
#else
    return 0;
#endif /*#ifdef CONFIG_BT_PAWR*/
}


int bt_manager_pawr_deinit(void)
{
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	btif_le_adv_delete(pawr_adv_handle);
#endif
	return 0;
}



static bt_status_t pawr_le_adv_event_cb(btsrv_le_adv_handle_t handle, btsrv_le_adv_event_t evt, void *param)
{
	if (evt == BTSRV_LE_ADV_EVT_DELETE_IND){
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
		if (handle == pawr_adv_handle){
			SYS_LOG_INF("delete hdl:%d\n", handle);
			pawr_adv_handle = BTSRV_LE_ADV_INVALID_HANDLE;
		}
#endif
	}

	if (!pawr_adv_info || handle != pawr_adv_info->handle) {
		return BT_STATUS_SUCCESS;
	}
#if BT_MGR_PAWR_DEBUG
	SYS_LOG_INF("hdl:%d,evt:%d\n", handle, evt);
#endif
	switch(evt) {
		case BTSRV_LE_ADV_EVT_START_IND:
			pawr_adv_info->ea_start = 1;
			break;
		case BTSRV_LE_ADV_EVT_STOP_IND:
			pawr_adv_info->ea_start = 0;
			break;

		case BTSRV_LE_ADV_EVT_DELETE_IND:
			pawr_adv_info->handle = BTSRV_LE_ADV_INVALID_HANDLE;
			break;

		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

static bt_status_t pawr_le_pa_event_cb(btsrv_le_adv_handle_t handle, btsrv_le_pa_event_t evt, void *param)
{
	if (!pawr_adv_info || handle != pawr_adv_info->handle) {
		return BT_STATUS_SUCCESS;
	}
#if BT_MGR_PAWR_DEBUG
	SYS_LOG_INF("hdl:%d,evt:%d\n", handle, evt);
#endif
	switch(evt) {
		case BTSRV_LE_PA_EVT_START_IND:
		{
			pawr_adv_info->pa_start = 1;
			break;
		}
		case BTSRV_LE_PA_EVT_STOP_IND:
		{
			pawr_adv_info->pa_start = 0;
			break;
		}

		case BTSRV_LE_PA_EVT_PAWR_DATA_REQ:
		{
			btsrv_le_pa_evt_pawr_data_req_t *req = (btsrv_le_pa_evt_pawr_data_req_t *)param;
#if BT_MGR_PAWR_DEBUG
			SYS_LOG_INF("sub:%d\n", req->subevent);
#endif
			pawr_data_request_cb(&req->data_out);
			break;
		}

		case BTSRV_LE_PA_EVT_PAWR_RSP_DATA_REPORT_IND:
		{
			btsrv_le_pa_evt_pawr_rsp_data_report_ind_t *rep = (btsrv_le_pa_evt_pawr_rsp_data_report_ind_t *)param;
#if BT_MGR_PAWR_DEBUG
			SYS_LOG_INF("rsp sub:%d cnt:%d\n", rep->subevent, rep->data->count);
#endif
			pawr_response_cb(rep->data);
			break;
		}

		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}


/////////////////////////////////////////////////////////////////////////////

//adv_sync

#ifdef CONFIG_BT_PAWR

static bt_addr_le_t per_addr;

static bt_status_t pawr_le_scan_event_cb(btsrv_le_scan_event_t evt, void *param);
static bt_status_t pawr_le_sync_event_cb(btsrv_le_pa_sync_handle_t handle, btsrv_le_pa_sync_event_t evt, void *param);

static void pawr_sync_cb(btsrv_le_pa_sync_evt_pawr_establish_info_t *pawr_info)
{
	#define SYNC_SUBEVENT_NUM 2
	struct bt_le_per_adv_sync_subevent_params params;
	uint8_t subevents[SYNC_SUBEVENT_NUM];
	char le_addr[BT_ADDR_LE_STR_LEN];
	int err;
	uint8_t i;
	uint8_t max_subevents;

	bt_addr_le_to_str(pawr_info->info->addr, le_addr, sizeof(le_addr));

	os_delayed_work_cancel(&pawr_sync_create_work);
	pawr_receive_info->pa_synced = 1;
	printk("Synced to %s with %d subevents\n", le_addr, pawr_info->num_subevents);
	params.properties = 0;

	max_subevents = (pawr_info->num_subevents >= SYNC_SUBEVENT_NUM)?SYNC_SUBEVENT_NUM:pawr_info->num_subevents;

	params.num_subevents = max_subevents;
	params.subevents = subevents;

	/* subevent 0-n can be used */
	for(i = 0; i < max_subevents; i++ )
	{
		subevents[i] = i;
	}

	err = btif_le_pawr_sync_subevent(pawr_receive_info->sync_handle, &params);
	if (err) {
		printk("Failed to set subevents to sync to (err %d)\n", err);
	}

	if (pawr_receive_info->scan_handle != BTSRV_LE_SCAN_INVALID_HANDLE){
    	btif_le_scan_stop(pawr_receive_info->scan_handle);
		pawr_receive_info->scan_handle = BTSRV_LE_SCAN_INVALID_HANDLE;
	}

	tws_pawr_event_callback(BT_PAWR_SCAN_SYNCED, (void *)pawr_info->info->addr, sizeof(bt_addr_le_t));
}

static int pawr_scan_start(void)
{
	pawr_receive_info->scan_handle = btif_le_scan_start(&pawr_receive_info->scan_param, pawr_le_scan_event_cb);
	SYS_LOG_INF("scan hdl:%d",pawr_receive_info->scan_handle);
	if (BTSRV_LE_SCAN_INVALID_HANDLE == pawr_receive_info->scan_handle) {
		return -EINVAL;
	}
	return 0;
}

static void pawr_term_cb(btsrv_le_pa_sync_evt_terminate_ind_t *info)
{
	printk("Sync term hdl:%d(reason %d),%d\n", pawr_receive_info->sync_handle,info->reason,pawr_receive_info->pending_release);

	os_delayed_work_cancel(&pawr_sync_create_work);
    pawr_receive_info->sync_handle = BTSRV_LE_INVALID_PA_SYNC_HANDLE;

	pawr_receive_info->per_adv_found = 0;
	if ((info->reason != BT_STATUS_LOCAL_HOST_TERM) && (!pawr_receive_info->pending_release)) {
	   /*restart scan*/
       pawr_scan_start();
	}
	tws_pawr_event_callback(BT_PAWR_SCAN_SYNC_LOST, (void *)&per_addr.a.val[0], 6);
	SYS_LOG_INF(":");
}

static void pawr_sync_create_timeout(os_work *work)
{
	if (!pawr_receive_info) {
		return;
	}

	SYS_LOG_INF("Sync timeout %d\n", pawr_receive_info->pending_release);

	if (pawr_receive_info->sync_handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
		return;
	}

	btif_le_pa_sync_terminate(pawr_receive_info->sync_handle);
	pawr_receive_info->sync_handle = BTSRV_LE_INVALID_PA_SYNC_HANDLE;

	pawr_receive_info->per_adv_found = 0;
	if (!pawr_receive_info->pending_release) {
		/*restart scan*/
		pawr_scan_start();
	}
	tws_pawr_event_callback(BT_PAWR_SCAN_SYNC_LOST, NULL, 0);
	SYS_LOG_INF(":");
}

static void pawr_send_rsp_data(btsrv_le_pa_sync_evt_pawr_report_info_t *info)
{
	struct bt_le_per_adv_response_params p_rsp_params;
	uint8_t p_size;
	uint8_t p_buf[3];
	int ret;
	uint8_t ad_count = 0;
	uint8_t offset = 0;
	uint8_t *buf = NULL;
	bt_le_ad_data_t *adv_data  = NULL;

	if (!pawr_receive_info)
	{
		SYS_LOG_WRN("pawr_receive_info NULL\n");
		return;
	}

	buf = pawr_receive_info->pawr_rsp_data;
	adv_data = &pawr_receive_info->adv_data;

	os_sched_lock();
	if (acts_ringbuf_length(pawr_receive_info->pawr_rsp_cache_buff) < 2){
        if ((pawr_receive_info->pawr_rsp_data_len != 0) && 
		    ((pawr_receive_info->rsp_data_expect_count == 0) || 
			(pawr_receive_info->rsp_data_send_count < pawr_receive_info->rsp_data_expect_count))) {
          goto re_send_data;
		} else {
		  goto err_exit;
		}
	}

    ret = acts_ringbuf_get(pawr_receive_info->pawr_rsp_cache_buff, p_buf, 1);
	if (ret != 1) {
		SYS_LOG_WRN("want read %d bytes\n", ret);
		goto err_exit;
	}
	p_size = p_buf[0];
    ret = acts_ringbuf_get(pawr_receive_info->pawr_rsp_cache_buff, pawr_receive_info->pawr_rsp_data, p_size);
	if (ret != p_size) {
		SYS_LOG_WRN("want read %d(%d) bytes\n", p_size,ret);
	}
	pawr_receive_info->pawr_rsp_data_len = p_size;
    pawr_receive_info->rsp_data_send_count = 0;

re_send_data:
	os_sched_unlock();
#if 0
	if ((pawr_receive_info->rsp_data_expect_count == 0) && 
		(pawr_receive_info->rsp_data_send_count > 2 ))
	{
		int mod = pawr_receive_info->rsp_data_send_count%3;
		if (mod != 0){
			pawr_receive_info->rsp_data_send_count++;
			return;
		}
	}
#endif
	p_rsp_params.request_event = info->periodic_event_counter;
	p_rsp_params.request_subevent = info->subevent;
	p_rsp_params.response_subevent = info->subevent;
	p_rsp_params.response_slot = RESPONSE_SLOT;

	adv_data->count = PAWR_VND_RSP_AD_ITEM;
	adv_data->data = pawr_receive_info->ad_data;
	offset = 0;
	for (ad_count = 0; ad_count < adv_data->count; ad_count++) {
		adv_data->data[ad_count].data_len = buf[offset] - 1;//only data len
		offset++;
		adv_data->data[ad_count].type = buf[offset];
		offset++;
#ifdef  CONFIG_PAWR_RSP_DEBUG
		if (adv_data->data[ad_count].type == 0xfc){
			seq_number++;
			memcpy(&(buf[offset]), &(seq_number), sizeof(uint32_t));
			printk("seq(0x%x)\n", seq_number);
		}
#endif
		adv_data->data[ad_count].data = &buf[offset];

		offset += adv_data->data[ad_count].data_len;
#if BT_MGR_PAWR_DEBUG
		printk("pawr_send_rsp_data L:%d,T:0x%x\n",adv_data->data[ad_count].data_len, adv_data->data[ad_count].type);
#endif
	}


	ret = btif_le_pawr_send_rsp_data(pawr_receive_info->sync_handle, &p_rsp_params, adv_data);
	if (ret) {
		printk("Failed to send response (err %d)\n", ret);
	}

	if (!pawr_receive_info)
	{
		SYS_LOG_WRN("pawr_receive_info 2 NULL\n");
		return;
	}

	pawr_receive_info->rsp_data_send_count++;
	return;

err_exit:
   	os_sched_unlock();  

}

static bool pawr_get_vnd_per_data(struct bt_data *data, void *user_data)
{
	//printk("vnd_type:%d\n",data->type);
	switch (data->type) {
	case BT_DATA_PAWR_TWS_DATA:
		//printk("%d,%x,%x,%x,%x\n",data->data_len,data->data[0],data->data[1],data->data[2],data->data[3]);
		if (pawr_receive_info->rec_data_cb) {
			pawr_receive_info->rec_data_cb(data->data,data->data_len);
		}
		return false;
	case BT_DATA_PAWR_MATCH_INFO:{
		pawr_match_info_t* minfo = (pawr_match_info_t*)data->data;
		bt_addr_le_t* addr = (bt_addr_le_t*)&(minfo->peer);
		//printk("%d,%x,%x,%x,%x\n",data->data_len,data->data[0],data->data[1],data->data[2],data->data[3]);
		if (addr->a.val[5] == 0x0 && addr->a.val[0] == 0x0 && addr->a.val[1] == 0x0){
			return true;
		}
		if (memcmp(addr, &(pawr_receive_info->local_ble_addr), sizeof(bt_addr_le_t)) != 0) {
			SYS_LOG_WRN("conflict[%02X:%02X:%02X:%02X:%02X:%02X]\n",addr->a.val[5],addr->a.val[4],addr->a.val[3],addr->a.val[2],addr->a.val[1],addr->a.val[0]);
			tws_pawr_event_callback(BT_PAWR_SCAN_CONFLICT, NULL, 0);
			return false;
		}

		return true;
	}
	default:
		return true;
	} 
}


static void pawr_recv_check_timeout(void)
{
	uint32_t curr_time;
	static uint32_t last_time = 0;
	uint32_t diff;
	curr_time = k_cycle_get_32();

	diff = k_cyc_to_us_floor32(RUNNING_DIFF(curr_time, last_time));

	if (diff >= RECV_WARNING_TIME_MS) {
		SYS_LOG_INF("recv timeout %d.%dms\n",diff/1000, diff%1000);
	}

	last_time = curr_time;
}

static void pawr_recv_cb(btsrv_le_pa_sync_evt_pawr_report_info_t *pawr_info, bt_le_ad_data_t *adv_data)
{
    //uint8_t p_rsp_data[6];
	char le_addr[BT_ADDR_LE_STR_LEN];
	struct bt_data *ad_data;
	uint8_t idx = 0;

	pawr_recv_check_timeout();

	bt_addr_le_to_str(pawr_info->info->addr, le_addr, sizeof(le_addr));
	//printk("recv %s with %d subevent\n", le_addr, info->subevent);


	if (adv_data && adv_data->count) {
		/* Respond with own address for the advertiser to connect to */	
		for (idx = 0; idx < adv_data->count; idx++) {
			ad_data = &adv_data->data[idx];
			if (!pawr_get_vnd_per_data(ad_data, NULL)) {
				break;
			}
		}
	} else if (adv_data) {
//		printk("Rec empty ind: sub %d\n", info->subevent);
	} else {
		printk("Failed to rec ind: sub %d\n", pawr_info->subevent);
	}

	pawr_send_rsp_data(pawr_info);
}

#if 0
static bool broadcast_audio_announcement(struct bt_data *data, void *user_data)
{
	uint32_t *broadcast_id = user_data;
	uint16_t uuid;

	if (data->type != BT_DATA_SVC_DATA16) {
		return true;
	}

    /*
	 BROADCAST_AUDIO_SIZE == 5 
	*/
	if (data->data_len != 5) {
		return true;
	}

	uuid = sys_get_le16(data->data);
	if (uuid != BT_UUID_BROADCAST_AUDIO_VAL) {
		return true;
	}

	*broadcast_id = sys_get_le24(data->data + BT_UUID_SIZE_16);

	/* Stop parsing */
	return false;
}
#endif


static bool pawr_get_adv_vnd_data(struct bt_data *data, void *user_data)
{
	//printk("vnd_type:%d\n",data->type);
	switch (data->type) {
	case BT_DATA_PAWR_TWS_DATA:
		//printk("%d,%x,%x,%x,%x\n",data->data_len,data->data[0],data->data[1],data->data[2],data->data[3]);
		if (pawr_receive_info->rec_data_cb) {
			pawr_receive_info->rec_data_cb(data->data,data->data_len);
		}
		return false;
	default:
		return true;
	} 
}



static void pawr_scan_recv(btsrv_le_scan_evt_ext_adv_report_ind_t *info)
{
	char name[NAME_LEN];
	pawr_match_info_t minfo;
	uint8_t adv_peer_info_valid = 0;
	uint8_t minfo_valid = 0;
	struct bt_le_per_adv_sync_param sync_create_param;
	int err = 0;
	bt_le_ad_data_t *adv_data = info->data;
	struct bt_data *ad_data;
	uint8_t idx = 0;
	bt_manager_tws_pawr_config_t * pair_cfg = bt_manager_get_tws_pawr_config();

	if (pawr_receive_info->sync_handle != BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
		return;
	}

#if 0
	uint32_t broadcast_id;
	for (idx = 0; idx < adv_data->count; idx++) {
		ad_data = &adv_data->data[idx];
		if (!broadcast_audio_announcement(ad_data, (void *)&broadcast_id)) {
			break;
		}
	}

	/* found a broadcast audio */
	if (broadcast_id != INVALID_BROADCAST_ID) {
		return;
	}
#endif
	//SYS_LOG_INF("rssi %d.\n",info->rssi);
	if (pawr_receive_info->rssi && info->rssi < pawr_receive_info->rssi) {
		if (1 == pawr_force_mac[0]) {
			if (!memcmp(&info->addr->a.val[0], &pawr_force_mac[1], 6)) {
				SYS_LOG_INF("Addr match, but rssi %d < %d\n",info->rssi, pawr_receive_info->rssi);
			}
		}else if (!strcmp(name, pawr_name)){
			SYS_LOG_INF("Name match, but rssi %d < %d\n",info->rssi, pawr_receive_info->rssi);
		}
		return;
	}

	(void)memset(name, 0, sizeof(name));
	for (idx = 0; idx < adv_data->count; idx++) {
		ad_data = &adv_data->data[idx];
		if (!data_cb(ad_data, name)) {
			break;
		}
	}

	(void)memset(&minfo, 0, sizeof(pawr_match_info_t));
	for (idx = 0; idx < adv_data->count; idx++) {
		ad_data = &adv_data->data[idx];
		if (!pawr_match_info_cb(ad_data, &minfo)) {
			minfo_valid = 1;
			if(minfo.peer.type == 1){
				adv_peer_info_valid = 1;
			}
			break;
		}
	}

	printk("scaninfo:%s, %d, %d\n",name, adv_peer_info_valid, minfo_valid);
	if (pawr_filter_feature && minfo_valid){
		printk("feature:0x%x, 0x%x\n",pawr_filter_feature, minfo.feature);
		if (pawr_filter_feature&minfo.feature){
			return;
		}
	}

	if (1 == pawr_force_mac[0]) {
		if (memcmp(&info->addr->a.val[0], &pawr_force_mac[1], 6)) {
			return;
		}

		if (pair_cfg->pair_key_mode == 1){

			if (!adv_peer_info_valid){
				printk("ignore:%s, %d\n",name, adv_peer_info_valid);
				return;
			}else{
				printk("adv_peer_info [%02X:%02X:%02X:%02X:%02X:%02X]\n", 
					minfo.peer.a.val[0],minfo.peer.a.val[1],minfo.peer.a.val[2],
					minfo.peer.a.val[3],minfo.peer.a.val[4],minfo.peer.a.val[5]);
				if (memcmp(&pawr_receive_info->local_ble_addr, &minfo.peer, sizeof(bt_addr_le_t))) {
					return;
				}
			}
		}

		printk("match mac.\n");
	} else if (strcmp(name, pawr_name)) {
		return;
	}

	if (!(pawr_receive_info->per_adv_found) && info->interval) {
		for (idx = 0; idx < adv_data->count; idx++) {
			ad_data = &adv_data->data[idx];
			if (!pawr_get_adv_vnd_data(ad_data, NULL)) {
				break;
			}
		}

		pawr_receive_info->per_adv_found = true;

		pawr_receive_info->per_sid = info->sid;
		bt_addr_le_copy(&per_addr, info->addr);

	    printk("Creating Periodic Advertising Sync \n");
	    bt_addr_le_copy(&sync_create_param.addr, &per_addr);
	    sync_create_param.options = 0;
	    sync_create_param.sid = pawr_receive_info->per_sid;
	    sync_create_param.skip = 0;
	    sync_create_param.timeout = PER_SYNC_TIMEOUT;

		pawr_receive_info->sync_handle = btif_le_pa_sync_create(&sync_create_param);
		if (pawr_receive_info->sync_handle == BTSRV_LE_INVALID_PA_SYNC_HANDLE) {
			printk("Failed to create sync (err %d)\n", err);
			pawr_receive_info->per_adv_found = 0;
		} else {
			err = btif_le_pa_sync_register_callback(pawr_le_sync_event_cb);
			if (err != BT_STATUS_SUCCESS) {
				printk("failed to register:%d\n", err);
			}
		}

		// resp timout 20s.
		tws_pawr_event_callback(BT_PAWR_SCAN_SYNCING, (void *)&info->addr->a.val[0], 6);
		os_delayed_work_submit(&pawr_sync_create_work, PAWR_CREATE_SYNC_TIME);

	}
}

static int pawr_receive_init_bufs(void)
{
	pawr_receive_info = bt_manager_mem_malloc(sizeof(struct pawr_mgr_receive_info));
	if (!pawr_receive_info) {
		SYS_LOG_ERR("pawr rsp info malloc failed\n");
		return -ENOMEM;
	}
	memset(pawr_receive_info,0,sizeof(struct pawr_mgr_receive_info));
	SYS_LOG_INF("\n");

    pawr_receive_info->pawr_rsp_cache_buff = bt_manager_mem_malloc(sizeof(struct acts_ringbuf));

	if (!pawr_receive_info->pawr_rsp_cache_buff) {
//		res = -ENOMEM;
		goto err_exit;
	}
    memset(pawr_receive_info->pawr_rsp_cache_buff,0,sizeof(struct acts_ringbuf));
	acts_ringbuf_init(pawr_receive_info->pawr_rsp_cache_buff,
				pawr_receive_info->pawr_rsp_buff,
				PAWR_RSP_BUFF_SIZE);
    return 0;

err_exit:

	if (pawr_receive_info) {
		bt_manager_mem_free(pawr_receive_info);
		pawr_receive_info = NULL;
	}	
	return -ENOMEM;
}

static int pawr_receive_deinit_bufs(void)
{
    if (!pawr_receive_info){
 		return -ENOMEM;   
	}
	os_sched_lock();
	if (pawr_receive_info->pawr_rsp_cache_buff) {
		bt_manager_mem_free(pawr_receive_info->pawr_rsp_cache_buff);
		pawr_receive_info->pawr_rsp_cache_buff = NULL;
	}
	if (pawr_receive_info){
		bt_manager_mem_free(pawr_receive_info);
		pawr_receive_info = NULL;
	}
	os_sched_unlock();
    return 0;
}
#endif /*#ifdef CONFIG_BT_PAWR*/

int bt_manager_pawr_vnd_rsp_send(uint8_t *buf,uint8_t len, uint8_t type)
{
#ifdef CONFIG_BT_PAWR

    uint8_t ad_data[60];
    int ret = 0;
	uint8_t pawr_len;
	uint16_t offset = 0;
	uint16_t total;

	if (!pawr_receive_info) {
		return -ENOMEM;
	}	

	os_sched_lock();
	pawr_len = strlen(pawr_name);
	if (pawr_len > sizeof(pawr_name) - 1) {
		pawr_len = sizeof(pawr_name) - 1;
	}

	if (len + (2+sizeof(bt_addr_le_t)+2+pawr_len)> PAWR_MAX_RSP_DATA_LEN) {
		SYS_LOG_ERR("data too long.\n");        
		goto err_exit;
	}

#ifdef  CONFIG_PAWR_RSP_DEBUG
	total = 2+sizeof(bt_addr_le_t)+2+pawr_len+2+len + 2+sizeof(uint32_t);//total len
#else
	total = 2+sizeof(bt_addr_le_t)+2+pawr_len+2+len;//total len
#endif
	if (acts_ringbuf_space(pawr_receive_info->pawr_rsp_cache_buff) < total) {
		SYS_LOG_WRN("no spc");
		goto err_exit;
	}

	ad_data[offset++] = total;
	// le addr
	ad_data[offset++] = sizeof(bt_addr_le_t) + 1;
	ad_data[offset++] = BT_DATA_LE_BT_DEVICE_ADDRESS; 
	memcpy(&(ad_data[offset]),&(pawr_receive_info->local_ble_addr),sizeof(bt_addr_le_t));
	offset += sizeof(bt_addr_le_t);

	// name
	ad_data[offset++] = pawr_len + 1; // data len + type
	ad_data[offset++] = BT_DATA_NAME_COMPLETE;
	memcpy(&(ad_data[offset]), pawr_name, pawr_len);
	offset += pawr_len;

#ifdef  CONFIG_PAWR_RSP_DEBUG
	// seq
	ad_data[offset++] = sizeof(uint32_t) + 1; // data len + type
	ad_data[offset++] = 0xfc;
	memcpy(&(ad_data[offset]), &(seq_number), sizeof(uint32_t));
	offset += sizeof(uint32_t);
#endif

	//
	ad_data[offset++] = len + 1; // data len + type
	ad_data[offset++] = type;

	ret = acts_ringbuf_put(pawr_receive_info->pawr_rsp_cache_buff, ad_data, offset);
	if (ret != offset) {
		SYS_LOG_WRN("want write (%d) bytes (%d)\n",ret, offset);
	}
	ret = acts_ringbuf_put(pawr_receive_info->pawr_rsp_cache_buff, buf, len);
    os_sched_unlock();
#if BT_MGR_PAWR_DEBUG
	printk("vnd_rsp_send L:%d,T:0x%x\n",len, type);
#endif

	if (ret != len) {
		SYS_LOG_WRN("want write %d(%d) bytes\n", len, ret);
	}
	return ret;

err_exit:
    os_sched_unlock(); 
    return -ENOMEM;
#else
    return 0;
#endif /*#ifdef CONFIG_BT_PAWR*/     
}

int bt_manager_pawr_receive_start(bt_pawr_vnd_rec_cb cb, struct bt_le_scan_param *param, int8_t rssi)
{	
#ifdef CONFIG_BT_PAWR
	int err;

    err = pawr_receive_init_bufs();
	if (err) {
        SYS_LOG_WRN("failed to init rsp buf\n");
	}
    btif_dm_le_read_local_mac(&(pawr_receive_info->local_ble_addr));

    err = bt_manager_property_get("PAWR_NAME", pawr_name, sizeof(pawr_name) - 1);
	if (err <= 0) {
		SYS_LOG_WRN("failed to get pawr name\n");
		memcpy(pawr_name, PAWR_NAME, PAWR_NAME_LEN);
	}

	if (false == pawr_start) {
		os_delayed_work_init(&pawr_sync_create_work, pawr_sync_create_timeout);
		pawr_start = true;
	}

	if (!param) {
		pawr_receive_info->scan_param.type = BT_LE_SCAN_TYPE_PASSIVE;
		pawr_receive_info->scan_param.options = BT_LE_SCAN_OPT_NONE/*BT_LE_SCAN_OPT_FILTER_DUPLICATE*//*BT_LE_SCAN_OPT_NONE*/;
		/* [30ms, 60ms], almost 50% duty cycle by default */
		pawr_receive_info->scan_param.interval = 0x60;//176;
		pawr_receive_info->scan_param.window = 0x30;//70;
		pawr_receive_info->scan_param.timeout = 0;
	} else {
		memcpy(&pawr_receive_info->scan_param, param, sizeof(struct bt_le_scan_param));
	}

	err = pawr_scan_start();
	if (err) {
		printk("failed (err %d)\n", err);
        pawr_receive_deinit_bufs();
		return 0;
	}
	pawr_receive_info->rec_data_cb = cb;
	pawr_receive_info->rssi = rssi;

	pawr_receive_info->rsp_data_expect_count = 0/*PAWR_RSP_DATA_COUNT*/;

	SYS_LOG_INF("%s, rssi: %d local[%02X:%02X:%02X:%02X:%02X:%02X]\n",pawr_name, rssi,
		pawr_receive_info->local_ble_addr.a.val[0], pawr_receive_info->local_ble_addr.a.val[1],
		pawr_receive_info->local_ble_addr.a.val[2],pawr_receive_info->local_ble_addr.a.val[3],
		pawr_receive_info->local_ble_addr.a.val[4],pawr_receive_info->local_ble_addr.a.val[5]);

	return err;
#else
    return 0;
#endif  /*#ifdef CONFIG_BT_PAWR*/ 
	
}

int bt_manager_pawr_receive_stop(void)
{
#ifdef CONFIG_BT_PAWR
    if (!pawr_receive_info)
	{
        SYS_LOG_WRN("absent\n");
		return -ENOMEM;
	}
	int32_t prio = bt_os_thread_set_negative_prio();

	if (true == pawr_start) {
		os_delayed_work_cancel(&pawr_sync_create_work);
	}

    if (pawr_receive_info) {
		pawr_receive_info->pending_release = 1;
	}

	if (pawr_receive_info->scan_handle != BTSRV_LE_SCAN_INVALID_HANDLE){
    	btif_le_scan_stop(pawr_receive_info->scan_handle);
		pawr_receive_info->scan_handle = BTSRV_LE_SCAN_INVALID_HANDLE;
	}

    if (pawr_receive_info->sync_handle != BTSRV_LE_INVALID_PA_SYNC_HANDLE){
	   btif_le_pa_sync_terminate(pawr_receive_info->sync_handle);
	   pawr_receive_info->sync_handle = BTSRV_LE_INVALID_PA_SYNC_HANDLE;
    }
    btif_le_pa_sync_unregister_callback(pawr_le_sync_event_cb);
    pawr_receive_deinit_bufs();

	SYS_LOG_INF("exit\n");

	bt_os_thread_revert_prio(prio);

    return 0;
#else
    return 0;
#endif /*#ifdef CONFIG_BT_PAWR*/    
}

void bt_manager_pawr_match_mac_set(uint8_t *mac)
{
#ifdef CONFIG_BT_PAWR
	if (!mac) {
		pawr_force_mac[0] = 0;
		return;
	}

	if (mac[0] == 0x0 || mac[1] == 0x0 || mac[2] == 0x0){
		pawr_force_mac[0] = 0;
		SYS_LOG_INF("invalid addr");		
		return;
	}

	pawr_force_mac[0] = 1;
	memcpy(&pawr_force_mac[1],mac,6);
	SYS_LOG_INF("PEER[%02X:%02X:%02X:%02X:%02X:%02X].\n",
		pawr_force_mac[1] , pawr_force_mac[2],
		pawr_force_mac[3] , pawr_force_mac[4],
		pawr_force_mac[5] , pawr_force_mac[6]);

#endif
}


void bt_manager_pawr_set_adv_feature_info(uint32_t feature)
{
	pawr_notify_feature = feature;
	SYS_LOG_INF("pawr_notify_feature: 0x%x", pawr_notify_feature);
}


void bt_manager_pawr_set_scan_filter_feature_info(uint32_t feature)
{
	pawr_filter_feature = feature;
	SYS_LOG_INF("pawr_filter_feature: 0x%x", pawr_filter_feature);	
}


static bt_status_t pawr_le_scan_event_cb(btsrv_le_scan_event_t evt, void *param)
{
	if (evt != BTSRV_LE_SCAN_EVT_EXT_ADV_REPORT_IND && evt != BTSRV_LE_SCAN_EVT_ADV_REPORT_IND){
		SYS_LOG_INF("evt:%d\n", evt);
	}

	switch(evt) {
		case BTSRV_LE_SCAN_EVT_EXT_ADV_REPORT_IND:
		{
			btsrv_le_scan_evt_ext_adv_report_ind_t *rep = (btsrv_le_scan_evt_ext_adv_report_ind_t *)param;
			pawr_scan_recv(rep);
			break;
		}	
		case BTSRV_LE_SCAN_EVT_TERMINATE_IND:
		{
			pawr_receive_info->scan_handle = BTSRV_LE_SCAN_INVALID_HANDLE;
			break;
		}

		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

static bt_status_t pawr_le_sync_event_cb(btsrv_le_pa_sync_handle_t handle, btsrv_le_pa_sync_event_t evt, void *param)
{
	if (!pawr_receive_info || handle != pawr_receive_info->sync_handle) {
		return BT_STATUS_SUCCESS;
	}
	if (evt != BTSRV_LE_PA_SYNC_EVT_PA_REPORT_IND && evt != BTSRV_LE_PA_SYNC_EVT_BIG_INFO_REPORT_IND){
		SYS_LOG_INF("hdl:%d,evt:%d\n", handle, evt);
	}

	switch(evt) {

		case BTSRV_LE_PA_SYNC_EVT_ESTABLISH_IND:
		{
			btsrv_le_pa_sync_evt_establish_ind_t *ind = (btsrv_le_pa_sync_evt_establish_ind_t *)param;
			btsrv_le_pa_sync_evt_pawr_establish_info_t *pawr_info = NULL;
			if (BTSRV_LE_PA_SYNC_TYPE_PAWR != ind->type) {
				SYS_LOG_ERR("synced not pawr");
				break;
			}
			pawr_info = (btsrv_le_pa_sync_evt_pawr_establish_info_t *)ind->establish_info;
			SYS_LOG_INF("handle:%d, sub:%d sid:%d,pa_in:%d\n", handle, pawr_info->num_subevents, pawr_info->info->sid, pawr_info->info->interval);
			pawr_sync_cb(pawr_info);
			break;
		}

		case BTSRV_LE_PA_SYNC_EVT_TERMINATE_IND:
		{
			btsrv_le_pa_sync_evt_terminate_ind_t *ind = (btsrv_le_pa_sync_evt_terminate_ind_t *)param;
			pawr_term_cb(ind);
			break;
		}

		case BTSRV_LE_PA_SYNC_EVT_PA_REPORT_IND:
		{
			btsrv_le_pa_sync_evt_pa_report_ind_t *ind = (btsrv_le_pa_sync_evt_pa_report_ind_t *)param;
			btsrv_le_pa_sync_evt_pawr_report_info_t *pawr_info = NULL;
			if (BTSRV_LE_PA_SYNC_TYPE_PAWR != ind->type) {
				SYS_LOG_ERR("rep not pawr");
				break;
			}
			pawr_info = (btsrv_le_pa_sync_evt_pawr_report_info_t *)ind->info;
			//SYS_LOG_INF("sync_test cnt:%d,sub:%d\n",pawr_info->periodic_event_counter, pawr_info->subevent);
			pawr_recv_cb(pawr_info, ind->data);
			break;
		}

		default:
			break;
	}
	return BT_STATUS_SUCCESS;
}

