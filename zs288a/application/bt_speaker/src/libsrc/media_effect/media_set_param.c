#include "media_effect_private.h"

#define USEREQ_MAX_BANDS  12

/*void media_music_effect_set_geq(const char * adt_file_name, const char * flow_name, const char * geq_type_name, media_player_t *player)
{
	void * geq_params = NULL;
	int geq_params_size = 0;

	SYS_LOG_INF("geq update: %s-%s in %s\n", flow_name, geq_type_name, adt_file_name);

	geq_params_size = adt_file_match_geq(adt_file_name, flow_name, geq_type_name, &geq_params);
	if (geq_params_size > 0) {
		media_player_set_music_effect_param(player, geq_params, geq_params_size);
	} else {
		SYS_LOG_INF("media_music_effect_set_geq failed\n");
	}	
}

void media_music_effect_set_usereq(const char * adt_file_name, const char * flow_name, struct eq_band_setting *bands, int bands_num, media_player_t *player)
{
	usr_geq_info_t * p_usr_geq_info = NULL;
	int info_len = sizeof(usr_geq_info_t) + sizeof(struct eq_band_setting) * USEREQ_MAX_BANDS;
	int flow_id;

	if (bands_num > USEREQ_MAX_BANDS) {
		SYS_LOG_ERR("bands too more!");
		return;
	}

	SYS_LOG_INF("usereq update: %s in %s\n", flow_name, adt_file_name);

	flow_id = adt_file_match_flow(adt_file_name, flow_name);
	if (flow_id >= 0) {
		p_usr_geq_info = mem_malloc(info_len);
		if (p_usr_geq_info) {
			memset(p_usr_geq_info, 0x0, info_len);

			p_usr_geq_info->module_ID = flow_id;
			p_usr_geq_info->num = USEREQ_MAX_BANDS;
			for (int i = 0; i < USEREQ_MAX_BANDS; i++) {
				p_usr_geq_info->eq_bands[i].cutoff = 20;
				p_usr_geq_info->eq_bands[i].q = 700;
				p_usr_geq_info->eq_bands[i].gain = 0;
				p_usr_geq_info->eq_bands[i].type = PEAK;
			}
			for (int i = 0; i < bands_num; i++) {
				p_usr_geq_info->eq_bands[0].cutoff = bands[i].cutoff;
				p_usr_geq_info->eq_bands[0].q = bands[i].q;
				p_usr_geq_info->eq_bands[0].gain = bands[i].gain;
				p_usr_geq_info->eq_bands[0].type = bands[i].type;
			}

			SYS_LOG_INF("update UserEQ:%x,%d\n", p_usr_geq_info->module_ID, info_len);
			media_player_set_music_effect_user_eq(player, p_usr_geq_info, info_len);

			mem_free(p_usr_geq_info);
		}
	} else {
		SYS_LOG_INF("media_music_effect_set_usereq failed\n");
	}
}

void media_voice_us_effect_set_geq(const char * adt_file_name, const char * flow_name, const char * geq_type_name, media_player_t *player)
{
	void * geq_params = NULL;
	int geq_params_size = 0;

	SYS_LOG_INF("geq update: %s-%s in %s\n", flow_name, geq_type_name, adt_file_name);

	geq_params_size = adt_file_match_geq(adt_file_name, flow_name, geq_type_name, &geq_params);
	if (geq_params_size > 0) {
		media_player_set_voice_us_effect_param(player, geq_params, geq_params_size);
	} else {
		SYS_LOG_INF("media_voice_us_effect_set_geq failed\n");
	}	
}

void media_voice_us_effect_set_usereq(const char * adt_file_name, const char * flow_name, struct eq_band_setting *bands, int bands_num, media_player_t *player)
{
	usr_geq_info_t * p_usr_geq_info = NULL;
	int info_len = sizeof(usr_geq_info_t) + sizeof(struct eq_band_setting) * USEREQ_MAX_BANDS;
	int flow_id;

	if (bands_num > USEREQ_MAX_BANDS) {
		SYS_LOG_ERR("bands too more!");
		return;
	}

	SYS_LOG_INF("usereq update: %s in %s\n", flow_name, adt_file_name);

	flow_id = adt_file_match_flow(adt_file_name, flow_name);
	if (flow_id >= 0) {
		p_usr_geq_info = mem_malloc(info_len);
		if (p_usr_geq_info) {
			memset(p_usr_geq_info, 0x0, info_len);

			p_usr_geq_info->module_ID = flow_id;
			p_usr_geq_info->num = USEREQ_MAX_BANDS;
			for (int i = 0; i < USEREQ_MAX_BANDS; i++) {
				p_usr_geq_info->eq_bands[i].cutoff = 20;
				p_usr_geq_info->eq_bands[i].q = 700;
				p_usr_geq_info->eq_bands[i].gain = 0;
				p_usr_geq_info->eq_bands[i].type = PEAK;
			}
			for (int i = 0; i < bands_num; i++) {
				p_usr_geq_info->eq_bands[0].cutoff = bands[i].cutoff;
				p_usr_geq_info->eq_bands[0].q = bands[i].q;
				p_usr_geq_info->eq_bands[0].gain = bands[i].gain;
				p_usr_geq_info->eq_bands[0].type = bands[i].type;
			}

			SYS_LOG_INF("update UserEQ:%x,%d\n", p_usr_geq_info->module_ID, info_len);
			media_player_set_voice_us_effect_user_eq(player, p_usr_geq_info, info_len);

			mem_free(p_usr_geq_info);
		}
	} else {
		SYS_LOG_INF("media_voice_us_effect_set_usereq failed\n");
	}
}

#if 0
void media_voice_ds_effect_set_geq()
{
	media_player_set_voice_ds_effect_param
}
void media_voice_ds_effect_set_usereq(struct eq_band_setting *bands, int bands_num)
{
	media_player_set_voice_ds_effect_user_eq
}
#endif

void media_voice_ds_effect_alc_onoff(const char * adt_file_name, const char * flow_name, int alc_onoff, media_player_t *player)
{
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(usrparam_info_t) + 4;
	int flow_id = adt_file_match_flow(adt_file_name, flow_name);
	if (flow_id >= 0) {
		p_usrparam_info = mem_malloc(info_size);
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = ALC_OFFSET_ONOFF;
		p_usrparam_info->bytes = ALC_SIZE_ONOFF;
		p_usrparam_info->param = 0;
		memcpy(p_usrparam_info->payload, &alc_onoff, 4);
		SYS_LOG_INF("set usrparam_info:%d\n", alc_onoff);
		media_player_set_voice_ds_effect_user_param(player, p_usrparam_info, info_size);
		mem_free(p_usrparam_info);
	}
}*/


int media_music_set_usr_effect_test(media_player_t *player, int offset, int val)  
{
#if 0
	int ret = 0;

	effect_set_user_params *p_effect_set_user_params;
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(effect_set_user_params);
	int flow_id = adt_file_match_flow("music_16.efx", "Gain stereo_1");
	printk(" flow_id %d\n", flow_id);
	int size = sizeof(int);
	if (flow_id >= 0) {
		p_effect_set_user_params = mem_malloc(info_size);
		p_usrparam_info = (usrparam_info_t *)(p_effect_set_user_params->info_buf);
		p_effect_set_user_params->info_size = sizeof(usrparam_info_t) + 4;
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = offset;
		p_usrparam_info->bytes = size; 
		p_usrparam_info->param = 0;
		memcpy(p_usrparam_info->payload, &val, size);  

		media_player_set_dsp_dae_adt_usr_param(player, p_effect_set_user_params, info_size);
		
		mem_free(p_effect_set_user_params);
	}

	return ret;
#endif
#if 0
	const int nums = 4;
	geq_point_t bands[nums];
	for (int i = 0; i < nums; i++) {
		bands[i].cutoff = 200;
		bands[i].q = 70;
		bands[i].gain = 0;
		bands[i].type = geq_peaking;
	}
	media_effect_set_usereq("music_16.efx", "USER GEQ_1", &bands[0], 2, player);
	return 0;
#endif
#if 1
	
	//media_set_usr_effect_deq_gain("music_16.adx", "DEQ mono v1.0_1", val, player);
	media_set_usr_effect_svol_level("music_16.adx", "Volume stereo_1", val, player);
	return 0;
#endif
}

int media_set_usr_effect_dgain_gain(const char * adt_file_name, const char * flow_name, int gain, media_player_t *player)  
{ 
	int ret = 0;

	effect_set_user_params *p_effect_set_user_params;
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(effect_set_user_params);
	int flow_id = adt_file_match_flow(adt_file_name, flow_name); 
	if (flow_id >= 0) {
		p_effect_set_user_params = mem_malloc(info_size);
		p_usrparam_info = (usrparam_info_t *)(p_effect_set_user_params->info_buf);
		p_effect_set_user_params->info_size = sizeof(usrparam_info_t) + DGAIN_GAIN_SIZE;
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = DGAIN_GAIN_OFFSET;
		p_usrparam_info->bytes = DGAIN_GAIN_SIZE;
		p_usrparam_info->param = 0;
		if (gain >= -720 && gain <= 200){
			memcpy(p_usrparam_info->payload, &gain, DGAIN_GAIN_SIZE);  
			media_player_set_dsp_dae_adt_usr_param(player, p_effect_set_user_params, info_size);
		} else {
			SYS_LOG_INF("error dgain_gain out of range %d (-720~200)\n", gain);
		}
		
		
		mem_free(p_effect_set_user_params);
	}

	return ret;
}

int media_set_usr_effect_svol_level(const char * adt_file_name, const char * flow_name, int level, media_player_t *player)  
{ 
	int ret = 0;

	effect_set_user_params *p_effect_set_user_params;
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(effect_set_user_params);
	int flow_id = adt_file_match_flow(adt_file_name, flow_name); 
	if (flow_id >= 0) {
		p_effect_set_user_params = mem_malloc(info_size);
		p_usrparam_info = (usrparam_info_t *)(p_effect_set_user_params->info_buf);
		p_effect_set_user_params->info_size = sizeof(usrparam_info_t) + SVOL_LEVEL_SIZE;
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = SVOL_LEVEL_OFFSET;
		p_usrparam_info->bytes = SVOL_LEVEL_SIZE;
		p_usrparam_info->param = 0;
		if (level >= 0 && level <= 16){
			memcpy(p_usrparam_info->payload, &level, SVOL_LEVEL_SIZE);  
			media_player_set_dsp_dae_adt_usr_param(player, p_effect_set_user_params, info_size);
		} else {
			SYS_LOG_INF("error svol level out of range %d (0~16)\n", level);
		}
		
		
		mem_free(p_effect_set_user_params);
	} 

	return ret;
}

void media_effect_set_usereq(const char * adt_file_name, const char * flow_name, geq_point_t *bands, int bands_num, media_player_t *player)
{
	if (bands_num > USEREQ_MAX_BANDS) {
		SYS_LOG_ERR("bands too more!");
		return;
	}

	effect_set_user_params *p_effect_set_user_params;
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(effect_set_user_params);
	SYS_LOG_INF("usereq update: %s in %s\n", flow_name, adt_file_name);

	int flow_id = adt_file_match_flow(adt_file_name, flow_name);
	SYS_LOG_INF("flow_id %d\n", flow_id);
	if (flow_id >= 0) {
		p_effect_set_user_params = mem_malloc(info_size);
		p_usrparam_info = (usrparam_info_t *)(p_effect_set_user_params->info_buf);
		int eq_band_size = sizeof(geq_point_t) * bands_num;
		p_effect_set_user_params->info_size = sizeof(usrparam_info_t) + eq_band_size;
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = GEQ_PARA_OFFSET;
		p_usrparam_info->bytes = eq_band_size;
		p_usrparam_info->param = 0;
		memcpy(p_usrparam_info->payload, bands, eq_band_size);   

		media_player_set_dsp_dae_adt_usr_param(player, p_effect_set_user_params, info_size);
		
		mem_free(p_effect_set_user_params);
	} else {
		SYS_LOG_INF("media_music_effect_set_usereq failed\n");
	}
}

int media_set_usr_effect_deq_gain(const char * adt_file_name, const char * flow_name, int gain, media_player_t *player)  
{ 
	int ret = 0;

	effect_set_user_params *p_effect_set_user_params;
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(effect_set_user_params);
	int flow_id = adt_file_match_flow(adt_file_name, flow_name); 
	if (flow_id >= 0) {
		p_effect_set_user_params = mem_malloc(info_size);
		p_usrparam_info = (usrparam_info_t *)(p_effect_set_user_params->info_buf);
		p_effect_set_user_params->info_size = sizeof(usrparam_info_t) + DEQ_GAIN_SIZE;
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = DEQ_GAIN_OFFSET;
		p_usrparam_info->bytes = DEQ_GAIN_SIZE;
		p_usrparam_info->param = 0;
		if (gain >= -400 && gain <= 120){
			memcpy(p_usrparam_info->payload, &gain, DEQ_GAIN_SIZE);  
			media_player_set_dsp_dae_adt_usr_param(player, p_effect_set_user_params, info_size);
		} else {
			SYS_LOG_INF("error deq_gain out of range %d (-400~120)\n", gain);
		}
		
		mem_free(p_effect_set_user_params);
	}

	return ret;
}

int media_set_usr_effect_phase_adjust_degree(const char * adt_file_name, const char * flow_name, int degree, media_player_t *player)  
{ 
	int ret = 0;

	effect_set_user_params *p_effect_set_user_params;
	usrparam_info_t *p_usrparam_info;
	int info_size = sizeof(effect_set_user_params);
	int flow_id = adt_file_match_flow(adt_file_name, flow_name); 
	if (flow_id >= 0) {
		p_effect_set_user_params = mem_malloc(info_size);
		p_usrparam_info = (usrparam_info_t *)(p_effect_set_user_params->info_buf);
		p_effect_set_user_params->info_size = sizeof(usrparam_info_t) + PHASE_ADJUST_DEGREE_SIZE;
		p_usrparam_info->module_ID = flow_id;
		p_usrparam_info->offset = PHASE_ADJUST_DEGREE_OFFSET;
		p_usrparam_info->bytes = PHASE_ADJUST_DEGREE_SIZE;
		p_usrparam_info->param = 0;
		if (degree >= 0 && degree <= 360){
			memcpy(p_usrparam_info->payload, &degree, PHASE_ADJUST_DEGREE_SIZE);  
			media_player_set_dsp_dae_adt_usr_param(player, p_effect_set_user_params, info_size);
		} else{
			SYS_LOG_INF("error adjust_degree out of range %d (0~360)\n", degree);
		}
		
		mem_free(p_effect_set_user_params);
	}

	return ret;
}