/*
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt manager auracast profile.
 */


#include "bt_manager_internal.h"
#include "bt_manager_mem.h"

static bool is_tws_shared_pa = false;




static struct bt_broadcast_conn *find_broadcast2(uint32_t handle, uint8_t role)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio->broadcast_list, broadcast, node) {
		if (broadcast->handle == handle && broadcast->role == role) {
			os_sched_unlock();
			return broadcast;
		}
	}

	os_sched_unlock();

	return NULL;
}


static struct bt_broadcast_conn *find_broadcast3(uint8_t role)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio->broadcast_list, broadcast, node) {
		if (broadcast->role == role) {
			os_sched_unlock();
			return broadcast;
		}
	}

	os_sched_unlock();

	return NULL;
}


bool bt_manager_in_auracast(void)
{
	struct bt_broadcast_conn *broadcast;
	int cnt = 0;

	broadcast = find_broadcast3(BT_ROLE_BROADCASTER);

	if (broadcast){
		cnt++;
	}

	broadcast = find_broadcast3(BT_ROLE_RECEIVER);

	if (broadcast){
		cnt++;
	}

	return (cnt > 0)?true:false;
}



int bt_manager_bms_create(struct bt_manager_bms_create_param *param)
{
	if (!param || !param->qos || !param->num_subgroups || !param->subgroup) {
		return -EINVAL;
	}

	struct bt_broadcast_conn *broadcast = find_broadcast2(param->broadcast_id,BT_ROLE_BROADCASTER);
	if(broadcast){
		if(broadcast->is_stopping)
			SYS_LOG_ERR("wait last broadcast releasing\n");
		else
			SYS_LOG_ERR("already exist\n");

		return -EINVAL;
	}


	struct bt_broadcast_source_create_param create_param = {0};
	btsrv_le_pa_param_t per_adv_param = {0};

	create_param.broadcast_id = param->broadcast_id;
	create_param.local_name = param->local_name;
	create_param.broadcast_name = param->broadcast_name;

	create_param.qos = param->qos;
	create_param.encryption = param->encryption;
	memcpy(create_param.broadcast_code, param->broadcast_code, sizeof(param->broadcast_code));

	is_tws_shared_pa = false;
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	if (bt_manager_pawr_in_adv()){
		create_param.adv_handle = bt_manager_get_pawr_adv_handle();
		is_tws_shared_pa = true;
	}
#endif
	create_param.appearance = 0x885;	/* Audio Source + Broadcasting Device */

	create_param.num_subgroups = param->num_subgroups;

	create_param.subgroup = (struct bt_broadcast_subgroup *)param->subgroup;

	per_adv_param.interval_min = param->periodic_adv_interval;
	per_adv_param.interval_max = param->periodic_adv_interval;
	create_param.pa_param = &per_adv_param;
	create_param.big_param = param->big_param;

	return btif_broadcast_source_create(&create_param);
}


int bt_manager_bms_enable(uint32_t handle)
{
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	int err = 0;

	if (is_tws_shared_pa && bt_manager_get_pawr_adv_handle() != BTSRV_LE_ADV_INVALID_HANDLE) {
	  err = btif_le_adv_start(bt_manager_get_pawr_adv_handle(), BT_LE_EXT_ADV_START_DEFAULT);
	  SYS_LOG_INF("restart adv:%d \n",err);
	}
#endif
	return btif_broadcast_source_enable(handle);
}


int bt_manager_bms_disable(uint32_t handle)
{
	struct bt_broadcast_conn *broadcast;
	os_sched_lock();

	if (!handle){
		broadcast = find_broadcast3(BT_ROLE_BROADCASTER);
		if (broadcast && !broadcast->is_stopping){
			broadcast->is_stopping = 1;
			os_sched_unlock();
			btif_broadcast_source_disable(broadcast->handle);
			return btif_broadcast_source_release(broadcast->handle);
		}
	}

	broadcast = find_broadcast2(handle,BT_ROLE_BROADCASTER);
	if (!broadcast) {
		os_sched_unlock();
		SYS_LOG_ERR("no conn (0x%x)", handle);
		return -ENODEV;
	}
	broadcast->is_stopping = 1;
	os_sched_unlock();

	return btif_broadcast_source_disable(handle);
}

int bt_manager_bms_release(uint32_t handle)
{
	struct bt_broadcast_conn *broadcast;
	os_sched_lock();
	broadcast = find_broadcast2(handle,BT_ROLE_BROADCASTER);
	if (!broadcast) {
		os_sched_unlock();
		SYS_LOG_ERR("no conn (0x%x)", handle);
		return -ENODEV;
	}
	broadcast->is_stopping = 1;
	os_sched_unlock();

	return btif_broadcast_source_release(handle);
}


int bt_manager_bms_start_adv(uint32_t handle)
{
	struct bt_broadcast_conn *broadcast;
	uint32_t _handle = handle;
	os_sched_lock();

	if (!handle){
		broadcast = find_broadcast3(BT_ROLE_BROADCASTER);
		if (broadcast && !broadcast->is_stopping){
			_handle = broadcast->handle;
		}
	}

	broadcast = find_broadcast2(_handle,BT_ROLE_BROADCASTER);
	if (!broadcast) {
		os_sched_unlock();
		SYS_LOG_ERR("no conn (0x%x)", handle);
		return -ENODEV;
	}
	os_sched_unlock();

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	int err = 0;
	
	if (bt_manager_get_pawr_adv_handle() != BTSRV_LE_ADV_INVALID_HANDLE && is_tws_shared_pa) {
		err = btif_le_adv_start(bt_manager_get_pawr_adv_handle(), BT_LE_EXT_ADV_START_DEFAULT);
		SYS_LOG_INF("start adv:%d \n",err);
	}
#endif

	return btif_broadcast_source_start_adv(_handle);
}



int bt_manager_bms_stop_adv(uint32_t handle)
{
	struct bt_broadcast_conn *broadcast;
	uint32_t _handle = handle;
	os_sched_lock();

	if (!handle){
		broadcast = find_broadcast3(BT_ROLE_BROADCASTER);
		if (broadcast && !broadcast->is_stopping){
			_handle = broadcast->handle;
		}
	}

	broadcast = find_broadcast2(_handle,BT_ROLE_BROADCASTER);
	if (!broadcast) {
		os_sched_unlock();
		SYS_LOG_ERR("no conn (0x%x)", handle);
		return -ENODEV;
	}
	os_sched_unlock();

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	int err = 0;
	
	if (bt_manager_get_pawr_adv_handle() != BTSRV_LE_ADV_INVALID_HANDLE && is_tws_shared_pa) {
		err = btif_le_adv_stop(bt_manager_get_pawr_adv_handle());
		SYS_LOG_INF("stop adv:%d \n",err);
	}
#endif

	return btif_broadcast_source_stop_adv(_handle);

}



int bt_manager_bms_vnd_ext_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type)
{
	return btif_broadcast_source_ext_adv_send(handle, buf, len, type);
}

int bt_manager_bms_vnd_per_adv_send(uint32_t handle, uint8_t *buf,
				uint16_t len, uint8_t type)
{
	return btif_broadcast_source_per_adv_send(handle, buf, len, type);
}


int bt_manager_bmr_sync(uint32_t handle, uint32_t bis_indexes,
				const uint8_t broadcast_code[16])
{
	return btif_broadcast_sink_sync(handle, bis_indexes, broadcast_code);
}


int bt_manager_bmr_register_ext_adv_rx_cb(bt_broadcast_vnd_rx_cb cb)
{
	return btif_broadcast_sink_register_ext_rx_cb(cb);
}

int bt_manager_bmr_register_periodic_adv_rx_cb(uint32_t handle,
				bt_broadcast_vnd_rx_cb cb)
{
	return btif_broadcast_sink_register_per_rx_cb(handle, cb);
}


int bt_manager_bmr_start(struct bt_manager_bmr_create_param* param)
{
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	bt_audio->broadcast_sink_enable = 1;
	bt_manager_audio_disconnect_inactive_audio_conn();

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	btif_broadcast_set_sync_handle(bt_manager_get_pawr_sync_handle());
#endif
	if (param->sync_by_locations){
		btif_broadcast_sink_sync_loacations(param->sync_locations);
	}	

	if (param->filter_by_local_name){
		btif_broadcast_filter_local_name(param->local_name);
	}	

	if (param->filter_by_broadcast_name){
		btif_broadcast_filter_broadcast_name(param->broadcast_name);
	}
	if (param->filter_by_broadcast_id){
		btif_broadcast_filter_broadcast_id(param->broadcast_id);
	}
	if (param->filter_by_company_id){
		btif_broadcast_filter_company_id(param->company_id);
	}
	if (param->filter_by_uuid16){
		btif_broadcast_filter_uuid16(param->uuid16);
	}
	if (param->filter_by_rssi){
		btif_broadcast_filter_rssi(param->rssi);
	}

	if (param->scan_filter_cb){
		btif_broadcast_register_scan_filter_cb(param->scan_filter_cb);
	}

	struct bt_le_scan_param scan_param = {0};
	scan_param.type = BT_LE_SCAN_TYPE_PASSIVE;
	scan_param.options = BT_LE_SCAN_OPT_NONE;
	/* [65ms, 110ms], almost 60% duty cycle by default */
	scan_param.interval = 176;
	scan_param.window = 104;
	scan_param.timeout = 0;

	btif_broadcast_scan_param_init(&scan_param);
	
	return btif_broadcast_scan_start();
}

int bt_manager_bmr_stop(void)
{
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();
	struct bt_broadcast_conn *broadcast;
	os_sched_lock();
	
	btif_broadcast_scan_stop();

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio->broadcast_list, broadcast, node) {
		if (broadcast->role == BT_ROLE_RECEIVER) {
			SYS_LOG_INF("handle: 0x%x\n", broadcast->handle);
			btif_broadcast_sink_release(broadcast->handle);
		}
	}

	bt_audio->broadcast_sink_enable = 0;
	os_sched_unlock();

	return 0;
}



static struct bt_broadcast_conn *find_broadcast(uint32_t handle)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&bt_audio->broadcast_list, broadcast, node) {
		if (broadcast->handle == handle) {
			os_sched_unlock();
			return broadcast;
		}
	}

	os_sched_unlock();

	return NULL;
}

static struct bt_broadcast_conn *new_broadcast(uint32_t handle, uint8_t role)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	broadcast = bt_manager_mem_malloc(sizeof(struct bt_broadcast_conn));
	if (!broadcast) {
		SYS_LOG_ERR("no mem");
		return NULL;
	}

	broadcast->handle = handle;
	broadcast->role = role;

	os_sched_lock();
	sys_slist_append(&bt_audio->broadcast_list, &broadcast->node);
	os_sched_unlock();

	SYS_LOG_INF("handle: 0x%x, role: %d\n", handle, role);

	return broadcast;
}

static int delete_broadcast(uint32_t handle, uint8_t role)
{
	struct bt_broadcast_channel *channel, *ch;
	struct bt_broadcast_conn *broadcast;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	broadcast = find_broadcast2(handle, role);
	if (!broadcast) {
		SYS_LOG_ERR("not found (0x%x)", handle);
		return -ENODEV;
	}

	os_sched_lock();

	/* remove all channel */
	SYS_SLIST_FOR_EACH_CONTAINER_SAFE(&broadcast->chan_list, channel, ch, node) {
		sys_slist_remove(&broadcast->chan_list, NULL, &channel->node);
		bt_manager_mem_free(channel);
	}

	sys_slist_find_and_remove(&bt_audio->broadcast_list, &broadcast->node);

	bt_manager_mem_free(broadcast);

	os_sched_unlock();

	return 0;
}

static struct bt_broadcast_channel *find_broadcast_channel(uint32_t handle, uint8_t id)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_broadcast_channel *channel;

	broadcast = find_broadcast(handle);
	if (!broadcast) {
		return NULL;
	}

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&broadcast->chan_list, channel, node) {
		if (channel->id == id) {
			os_sched_unlock();
			return channel;
		}
	}

	os_sched_unlock();

	return NULL;
}

static struct bt_broadcast_channel *find_broadcast_channel2(struct bt_broadcast_conn *broadcast, uint8_t id)
{
	struct bt_broadcast_channel *channel;

	os_sched_lock();

	SYS_SLIST_FOR_EACH_CONTAINER(&broadcast->chan_list, channel, node) {
		if (channel->id == id) {
			os_sched_unlock();
			return channel;
		}
	}

	os_sched_unlock();

	return NULL;
}

static struct bt_broadcast_channel *new_broadcast_channel(struct bt_broadcast_conn *broadcast)
{
	struct bt_broadcast_channel *channel;

	channel = bt_manager_mem_malloc(sizeof(struct bt_broadcast_channel));
	if (!channel) {
		SYS_LOG_ERR("no mem");
		return NULL;
	}

	os_sched_lock();
	sys_slist_append(&broadcast->chan_list, &channel->node);
	os_sched_unlock();

	return channel;
}


int bt_manager_broadcast_stream_info(struct bt_broadcast_chan *chan,
				struct bt_broadcast_chan_info *info)
{
	struct bt_broadcast_channel *channel;

	if (!chan || !info) {
		return -EINVAL;
	}

	channel = find_broadcast_channel(chan->handle, chan->id);
	if (!channel) {
		SYS_LOG_ERR("no chan\n");
		return -ENODEV;
	}

	os_sched_lock();

	info->format = channel->format;
	info->channels = channel->channels;
	info->octets = channel->octets;
	info->sample = channel->sample;
	info->interval = channel->interval;
	info->kbps = channel->kbps;
	info->sdu = channel->sdu;
	info->locations = channel->locations;
	info->contexts = channel->audio_contexts;

	info->duration = channel->duration;
	info->transport_latency = channel->transport_latency;
	info->sync_delay = channel->sync_delay;	
	info->presentation_delay = channel->presentation_delay;
	info->rtn = channel->rtn;
	info->phy = channel->phy;
	info->framing = channel->framing;
	info->audio_handle = channel->audio_handle; 
	info->big_handle = channel->big_handle;
	info->bn = channel->bn;

	os_sched_unlock();

	return 0;
}


static int broadcast_config(bool source, void *data, int size)
{
	struct bt_broadcast_channel *channel;
	struct bt_braodcast_configured *rep;
	struct bt_broadcast_conn *broadcast;
	uint16_t duration;
	uint8_t role;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	rep = (struct bt_braodcast_configured *)data;

	os_sched_lock();
	if(!source && !bt_audio->broadcast_sink_enable){
		btif_broadcast_sink_release(rep->handle);
		os_sched_unlock();
		SYS_LOG_INF("release broadcast if sink disabled\n");
		return 0;
	}

	if (source) {
		role = BT_ROLE_BROADCASTER;
	} else {
		role = BT_ROLE_RECEIVER;
	}

	broadcast = find_broadcast2(rep->handle, role);
	if (!broadcast) {
		broadcast = new_broadcast(rep->handle, role);
		if (!broadcast) {
			SYS_LOG_ERR("no conn");
			os_sched_unlock();
			return -ENOMEM;
		}
		
		if(role == BT_ROLE_BROADCASTER){
			bt_manager_audio_disconnect_inactive_audio_conn();
		}
	}

	channel = new_broadcast_channel(broadcast);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		os_sched_unlock();
		return -ENOMEM;
	}

	channel->format = rep->format;
	channel->id = rep->id;
	channel->state = BT_BROADCAST_STREAM_CONFIGURED;
	channel->duration = bt_frame_duration_to_ms(rep->frame_duration);
	channel->sample = rep->sample_rate;
	channel->octets = rep->octets;
	channel->locations = rep->locations;
	channel->channels = bt_channels_by_locations(rep->locations);

	channel->interval = rep->interval;
	channel->framing = rep->framing;
	channel->presentation_delay = rep->delay;
	channel->sdu = rep->max_sdu;
	channel->phy = rep->phy;
	channel->rtn = rep->rtn;
	channel->bn = rep->bn;

	if (channel->duration == 7) {
		duration = 7500;
	} else {
		duration = channel->duration * 1000;
	}
	channel->kbps = bt_manager_audio_get_kbps(channel->sample, channel->sdu,
				duration, channel->channels);

	os_sched_unlock();

	SYS_LOG_INF("%s: id %d, sdu %d, interval %d, bn %d", source?"source":"sink", channel->id, channel->sdu, channel->interval, channel->bn);

	if (source) {
		return bt_manager_event_notify(BT_BMS_CONFIG, data, size);
	}

	return bt_manager_event_notify(BT_BMR_CONFIG, data, size);
}

static int broadcast_source_enable(void *data, int size)
{
	struct bt_broadcast_channel *channel;
	struct bt_broadcast_conn *broadcast;
	struct bt_broadcast_report *rep;
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	rep = (struct bt_broadcast_report *)data;

	broadcast = find_broadcast2(rep->handle, BT_ROLE_BROADCASTER);
	if (!broadcast) {
		SYS_LOG_ERR("no conn (0x%x)", rep->handle);
		return -ENODEV;
	}

	channel = find_broadcast_channel2(broadcast, rep->id);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	channel->state = BT_BROADCAST_STREAM_STREAMING;

	if (cfg_feature->sp_exit_sniff_when_bis){
		bt_manager_enable_sniff(false);
	}

	return bt_manager_event_notify(BT_BMS_ENABLE, data, size);
}

static int broadcast_source_update(void *data, int size)
{
	struct bt_broadcast_channel *channel;
	struct bt_broadcast_conn *broadcast;
	struct bt_broadcast_report *rep;

	rep = (struct bt_broadcast_report *)data;

	broadcast = find_broadcast2(rep->handle, BT_ROLE_BROADCASTER);
	if (!broadcast) {
		SYS_LOG_ERR("no conn (0x%x)", rep->handle);
		return -ENODEV;
	}

	channel = find_broadcast_channel2(broadcast, rep->id);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	channel->audio_contexts = rep->audio_contexts;

	return 0;
}

static int broadcast_source_disable(void *data, int size)
{
	struct bt_broadcast_channel *channel;
	struct bt_broadcast_conn *broadcast;
	struct bt_broadcast_report *rep;
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	rep = (struct bt_broadcast_report *)data;

	broadcast = find_broadcast2(rep->handle, BT_ROLE_BROADCASTER);
	if (!broadcast) {
		SYS_LOG_ERR("no conn (0x%x)", rep->handle);
		return -ENODEV;
	}

	channel = find_broadcast_channel2(broadcast, rep->id);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}	

	channel->state = BT_BROADCAST_STREAM_CONFIGURED;


	if (cfg_feature->sp_exit_sniff_when_bis){
		bt_manager_enable_sniff(true);
	}

	return bt_manager_event_notify(BT_BMS_DISABLE, data, size);
}

static int broadcast_source_release(void *data, int size)
{
	struct bt_broadcast_report *rep;

	rep = (struct bt_broadcast_report *)data;

	delete_broadcast(rep->handle, BT_ROLE_BROADCASTER);

#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	if (bt_manager_get_pawr_adv_handle() != BTSRV_LE_ADV_INVALID_HANDLE &&
		!bt_manager_pawr_in_adv() && is_tws_shared_pa) {
		SYS_LOG_INF("delete shared adv:%d \n",bt_manager_get_pawr_adv_handle());
		btif_le_adv_delete(bt_manager_get_pawr_adv_handle());
	}
#endif

	return bt_manager_event_notify(BT_BMS_RELEASE, data, size);
}

static int broadcast_sink_enable(void *data, int size)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_broadcast_channel *channel;
	struct bt_broadcast_report *rep;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	rep = (struct bt_broadcast_report *)data;

	broadcast = find_broadcast2(rep->handle, BT_ROLE_RECEIVER);
	if (!broadcast) {
		SYS_LOG_ERR("no conn (0x%x)", rep->handle);
		return -ENODEV;
	}

	channel = find_broadcast_channel2(broadcast, rep->id);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	SYS_LOG_INF("handle:0x%x,id:%d,audio_handle:0x%x", rep->handle, rep->id, channel->audio_handle);

	channel->state = BT_BROADCAST_STREAM_STREAMING;
	channel->audio_contexts = rep->audio_contexts;

	bt_audio->broadcast_sink_enabled = 1;
	if (cfg_feature->sp_exit_sniff_when_bis){
		bt_manager_enable_sniff(false);
	}

	return bt_manager_event_notify(BT_BMR_ENABLE, data, size);
}

static int broadcast_sink_update(void *data, int size)
{
	struct bt_broadcast_conn *broadcast;
	struct bt_broadcast_channel *channel;
	struct bt_broadcast_report *rep;

	rep = (struct bt_broadcast_report *)data;

	broadcast = find_broadcast2(rep->handle, BT_ROLE_RECEIVER);
	if (!broadcast) {
		SYS_LOG_ERR("no conn (0x%x)", rep->handle);
		return -ENODEV;
	}

	channel = find_broadcast_channel2(broadcast, rep->id);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}

	channel->audio_contexts = rep->audio_contexts;

	return bt_manager_event_notify(BT_BMR_ENABLE, data, size);
}

static int broadcast_sink_disable(void *data, int size)
{
	struct bt_broadcast_report *rep;
    int ret;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();
	bt_manager_feature_config_t *cfg_feature = bt_manager_get_feature_config();

	bt_audio->broadcast_sink_enabled = 0;

	rep = (struct bt_broadcast_report *)data;

	ret = delete_broadcast(rep->handle, BT_ROLE_RECEIVER);

	if (cfg_feature->sp_exit_sniff_when_bis){
		bt_manager_enable_sniff(true);
	}

	return bt_manager_event_notify(BT_BMR_DISABLE, data, size);
}

static int broadcast_sink_release(void *data, int size)
{
	struct bt_broadcast_report *rep;
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	bt_audio->broadcast_sink_enabled = 0;

	rep = (struct bt_broadcast_report *)data;

	delete_broadcast(rep->handle, BT_ROLE_RECEIVER);

	SYS_LOG_INF("reason:%d",rep->reason);

	return bt_manager_event_notify(BT_BMR_RELEASE, data, size);
}

static int broadcast_sink_base_config(void *data, int size)
{
	btif_broadcast_scan_stop();

	return bt_manager_event_notify(BT_BMR_BASE_CONFIG, data, size);
}

static int broadcast_param(bool source, void *data, int size)
{
	struct bt_broadcast_iso_params *rep = (struct bt_broadcast_iso_params *)data;
	struct bt_broadcast_channel *channel;
	struct bt_broadcast_conn *broadcast;
	uint8_t role;

	if (source) {
		role = BT_ROLE_BROADCASTER;
	} else {
		role = BT_ROLE_RECEIVER;
	}

	broadcast = find_broadcast2(rep->broadcast_id, role);
	if (!broadcast) {
		SYS_LOG_ERR("no conn (0x%x)", rep->broadcast_id);
		return -ENODEV;
	}	

	channel = find_broadcast_channel2(broadcast, rep->bis_index);
	if (!channel) {
		SYS_LOG_ERR("no chan");
		return -ENODEV;
	}
	SYS_LOG_INF("broadcast_id:0x%x,big_handle:0x%x, bis_index:%d,bis_handle:0x%x, sync_delay:%d", 
		rep->broadcast_id, rep->big_handle,rep->bis_index, rep->bis_handle,rep->sync_delay);
	
	channel->audio_handle = rep->bis_handle;
	channel->big_handle = rep->big_handle;
	channel->transport_latency = rep->latency;
	channel->sync_delay = rep->sync_delay;
	
	return 0;
}


static int broadcast_sink_sync(void *data, int size)
{
	struct bt_broadcast_conn *broadcast;
	uint32_t handle;

	handle = *(uint32_t *)data;

	os_sched_lock();

	broadcast = new_broadcast(handle, BT_ROLE_RECEIVER);
	if (!broadcast) {
		SYS_LOG_ERR("no conn");
		os_sched_unlock();
		return -ENOMEM;
	}
	os_sched_unlock();

	SYS_LOG_INF("0x%x\n",handle);

	return bt_manager_event_notify(BT_BMR_SYNC, data, size);
}



void bt_manager_broadcast_event(int event, void *data, int size)
{
	if (event != BTEV_BROADCAST_SYNC_PA_REPORT){
		SYS_LOG_INF("%d", event);
	}

	switch (event) {
	/* broadcast source */
	case BTEV_BROADCAST_SOURCE_CONFIG:
		broadcast_config(true, data, size);
		break;
	case BTEV_BROADCAST_SOURCE_ENABLE:
		broadcast_source_enable(data, size);
		break;
	case BTEV_BROADCAST_SOURCE_UPDATE:
		broadcast_source_update(data, size);
		break;
	case BTEV_BROADCAST_SOURCE_DISABLE:
		broadcast_source_disable(data, size);
		break;
	case BTEV_BROADCAST_SOURCE_RELEASE:
		broadcast_source_release(data, size);
		break;
	case BTEV_BROADCAST_SOURCE_ISO_PARAMS:
		broadcast_param(true, data, size);
		break;	

	/* broadcast sink */
	case BTEV_BROADCAST_SINK_CONFIG:
		broadcast_config(false, data, size);
		break;
	case BTEV_BROADCAST_SINK_ENABLE:
		broadcast_sink_enable(data, size);
		break;
	case BTEV_BROADCAST_SINK_UPDATE:
		broadcast_sink_update(data, size);
		break;
	case BTEV_BROADCAST_SINK_DISABLE:
		broadcast_sink_disable(data, size);
		break;
	case BTEV_BROADCAST_SINK_RELEASE:
		broadcast_sink_release(data, size);
		break;
	case BTEV_BROADCAST_SINK_BASE_CONFIG:
		broadcast_sink_base_config(data, size);
		break;
	case BTEV_BROADCAST_SINK_SYNC:
		broadcast_sink_sync(data, size);
		break;
	case BTEV_BROADCAST_SINK_ISO_PARAMS:
		broadcast_param(false, data, size);
		break;
	case BTEV_BROADCAST_SYNC_PA_REPORT:
		break;
	default:
		SYS_LOG_WRN("UNKNOWN event:%d\n",event);
		break;
	}
}



int bt_manager_pawr_bis_shared_pa_proc(int event)
{
#ifdef CONFIG_BT_PAWR_BIS_SHARED_PA
	struct bt_audio_runtime * bt_audio = bt_audio_get_context();

	switch(event){
		case BT_PAWR_SYNCED:
			break;
		case BT_PAWR_SYNC_LOST:{
		}
			break;
		case BT_PAWR_SCAN_SYNCED:{
			if (bt_audio->broadcast_sink_enable && !bt_audio->broadcast_sink_enabled){
				btif_broadcast_scan_stop();
				btif_broadcast_set_sync_handle(bt_manager_get_pawr_sync_handle());
				btif_broadcast_scan_start();
			}
		}
			break;
		case BT_PAWR_SCAN_SYNC_LOST:{
			if (bt_audio->broadcast_sink_enable){
				//btif_broadcast_scan_stop();		
			}
		}
			break;
		default:
			break;
	}
#endif
	return 0;
}


