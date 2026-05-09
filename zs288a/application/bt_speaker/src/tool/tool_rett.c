
//#include <misc/util.h>
//#include <misc/byteorder.h>
#include <dsp_hal.h>
#include <stdint.h>
#include <stdbool.h>

#include <media_player.h>
#include <audio_policy.h>
#include <sdfs.h>
#include <media_player.h>
#include <bt_player.h>
#include "audio_system.h"
#include "app_defines.h"

#include "tool_private.h"
//#include <logging/sys_log.h>
//#include <board.h>


#define ACT_LOG_MODEL_ID //"tool_rett"


#define RETT_DATA_BUFFER_LEN TOOL_RW_BUFFER_SIZE  //2048
#define RETT_SLEEP_TIME 500 //ms

#define AL_PARAM_SIZE   (1024)//(MEMBER_SIZE(karaoke_effect_param_t, mse_para_info_array))
#define GSE_PARAM_SIZE   (1024)//(MEMBER_SIZE(guitar_effect_param_t, gse_para_info_array))
#define CPU_PARAM_SIZE   (1024)
#define MSE_EQMAXPOINTCOUNT (40)


typedef struct{
	u8_t param[AL_PARAM_SIZE];
	u8_t gse_param[GSE_PARAM_SIZE];
	u8_t set;
} al_param_t;

static al_param_t *p_al_param = NULL;

static u8_t *p_rett_rw_buffer = NULL;
static u8_t *p_rett_debug_buffer = NULL;
static u8_t version_uploaded = 0;

u8_t * audio_effect_get_rett_param_addr(void)
{
	if(p_al_param && p_al_param->set)
		return p_al_param->param;
	else
		return NULL;
}

extern void bt_manager_avdtp_media_reinit(void);

s32_t rett_read_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
	if(!p_rett_rw_buffer){
		SYS_LOG_ERR("NULL p_aset_rw_buffer\n");
		return -EIO;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
	if(data_len > RETT_DATA_BUFFER_LEN - 6){
		SYS_LOG_ERR("%s: data_len too long\n", __func__);
		return -EIO;
	}

	s32_t ret_val;
	int try_times = 0;
	int invalid_pac_num = 0;
	stub_ext_param_t ext_param;

	ext_param.opcode = cmd;
	ext_param.payload_len = 0;
	ext_param.rw_buffer = p_rett_rw_buffer;

	ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

	if (!ret_val)
	{
		ext_param.payload_len = (u16_t)data_len;

		while(1)
		{
			if(try_times >= 3)
			{	
				SYS_LOG_ERR("aset_read failed %d times\n", try_times);
				return -EIO;
			}

			ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);
	        
			if(-EBADMSG == ret_val)
			{
				SYS_LOG_INF("drop duplicated data\n");
				invalid_pac_num++;
				if(invalid_pac_num == 10){
					invalid_pac_num = 0;
					try_times++;
				}
			}
			else if (0 != ret_val)
	        {
	        	//没读到数据
	        	k_busy_wait(10);
				try_times++;
	        }
			else
	        {
	            memcpy((u8_t *)data_buffer, &(ext_param.rw_buffer[6]), data_len);
	            ext_param.opcode = STUB_CMD_RETT_ACK;
	            ext_param.payload_len = 0;
	            ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);
				if (ret_val != 0){
					SYS_LOG_INF("send ACK failed\n");
					return -EIO;
				}
				break;
	        }
	
		}
		
	}
	else{
		SYS_LOG_INF("send request failed\n");
		return -EIO;
	}

	return 0;
}

s32_t rett_write_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
	if(!p_rett_rw_buffer){
		SYS_LOG_ERR("NULL p_aset_rw_buffer\n");
		return -EIO;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
    if(data_len > RETT_DATA_BUFFER_LEN - 6){
		SYS_LOG_ERR("data_len too long: %d\n", data_len);
        return -EIO;
    }

	s32_t ret_val;
	s32_t timeout;
	stub_ext_param_t ext_param;
	s8_t try_times = 0;

	while(1)
	{
//try_again:
		timeout = 0;
		ext_param.opcode = cmd;
		ext_param.payload_len = data_len;
		ext_param.rw_buffer = p_rett_rw_buffer;
		memset(p_rett_rw_buffer, 0, RETT_DATA_BUFFER_LEN);

		if(try_times++ >= 3)
		{
			SYS_LOG_INF("cmd 0x%4x failed %d times\n", cmd, try_times-1);
			SYS_LOG_INF("no ACK received from PC TOOL\n");
			return -ETIME;
		}

		memcpy(&(ext_param.rw_buffer[6]), data_buffer, data_len);

		//SYS_LOG_INF("Write rett command = 0x%x", cmd);
		ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

		if (!ret_val) 
		{
			while (1) 
			{
				ext_param.payload_len = 0;
				memset(p_rett_rw_buffer, 0, data_len+6);
				ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);

				if (!ret_val) 
				{
					if ((ext_param.rw_buffer[1] == 0x08) && (ext_param.rw_buffer[2] == 0xfe)) 
					{
						//SYS_LOG_INF("Write rett got ack.");
						break;
					}
					else
					{
						SYS_LOG_INF("ack err\n");
						ret_val = -EBADMSG;
					}
				} 
				else if(-EBADMSG == ret_val)
				{
					SYS_LOG_INF("drop duplicated data\n");
				}
				else 
				{
					k_busy_wait(10);
					timeout++;
					SYS_LOG_INF("cmd 0x%04x timeout++", cmd);
					if (timeout >= 3) 
					{
						//If it fails to receive ACK, re-sends data.
						SYS_LOG_INF("timeout, try again.");
						break;
						//goto try_again;
					}
				}
			}
			
			if(!ret_val){
				break;
			}
			
		}
		else
		{
			SYS_LOG_ERR("write 0x%x err \n", cmd);
			//goto try_again;
		}
	}

	return 0;
}


static void config_pc_view(rett_interface_config_t *pCfg)
{
	const char* fw_version = "288A100";

	memset(pCfg, 0, sizeof(rett_interface_config_t));

	//Common config
	pCfg->bEQ_Version = 1;
	pCfg->bReverb_Version = 1;
	pCfg->bEcho_Version = 1;
	pCfg->bNhs_Version = 1;
	pCfg->bVolume_Version = 1;
	pCfg->bFlow_Version = 1;
	pCfg->bDrcVersion = 1;
	pCfg->bNoiseGateVersion = 1;
	pCfg->bAudioMix = 3;
	pCfg->bMicVolume_Version = 1;
	pCfg->bVocalRemover_Version = 1;
	pCfg->bHec_Version = 1;
    pCfg->bXov_Version = 1;

#ifdef CONFIG_COMMON_RAM
    //eagle C has more ram for mic psh
	pCfg->bPitchShifter_Version = 1;
#else
    pCfg->bPitchShifter_Version = 0;
#endif

	strncpy(pCfg->szVerInfo, fw_version, sizeof(pCfg->szVerInfo));
}

static s32_t rett_write_case_info(void)
{
	rett_case_info_t *rett_case_info = app_mem_malloc(sizeof(rett_case_info_t));

	if (rett_case_info == NULL){
		return -1;
	}
	memset(rett_case_info, 0x00, sizeof(rett_case_info_t));
	rett_case_info->max_eq_point_num = MSE_EQMAXPOINTCOUNT;
	rett_case_info->data_flow_version =4;

	config_pc_view(&rett_case_info->stInterface);

	if(rett_write_data(STUB_CMD_RETT_WRITE_STATUS, rett_case_info, sizeof(rett_case_info_t)))
	{
		SYS_LOG_INF("send STUB_CMD_RETT_UPLOAD_INNER_PEQ_INFO failed\n");
		return -EIO;
	}

	app_mem_free(rett_case_info);

	return 0;
}



#if 0
static s32_t rett_main_switch_deal(void)
{
	int ret = 0;
	int main_switch = 0;
	media_player_t * dump_player = media_player_get_current_dumpable_player();

	if(dump_player) {

		ret = rett_read_data(STUB_CMD_RETT_READ_MAIN_SWITCH, &main_switch, sizeof(main_switch));
		SYS_LOG_INF("main switch=%d", main_switch);
		if (ret == 0) {
			if(main_switch){
				media_player_set_effect_enable(dump_player, true);
			}else{
				media_player_set_effect_enable(dump_player, false);
			}
		}
	}
	else{
		ret = -1;
	}

	return ret;
}
#endif

static s32_t rett_gse_deal(void)
{
	media_player_t * dump_player = media_player_get_current_karaoke_player();

	if (!dump_player) {
		return -1;
	}

	if (rett_read_data(STUB_CMD_RETT_GET_GSE_PARAM, p_rett_debug_buffer, AL_PARAM_SIZE))
	{
		SYS_LOG_ERR("read STUB_CMD_RETT_GET_GSE_PARAM failed\n");
	}else{
		printk("gse param\n");
		memcpy(p_al_param->gse_param, p_rett_debug_buffer, AL_PARAM_SIZE);

		media_player_update_guitar_effect_param(dump_player);
	}

	if (rett_read_data(STUB_CMD_RETT_GET_GSE_FREQ_CUT, p_rett_debug_buffer, sizeof(freq_cut_param_t)))
	{
		SYS_LOG_ERR("read STUB_CMD_RETT_GET_GSE_FREQ_CUT failed\n");
	}else{
		printk("gse freq_cut param\n");
		media_player_set_guitar_freq_cut_param(dump_player, p_rett_debug_buffer, sizeof(freq_cut_param_t));
	}

	return 0;
}

s32_t rett_cmd_gse_deal(rett_read_status_t *rett_read_status)
{
	if (rett_read_status->param_change == 1) {
		SYS_LOG_INF("gse changed.");
		rett_gse_deal();
	}

	return 0;
}

static s32_t rett_mse_deal(int need_reinit)
{
	int ret_val = 0;

	media_player_t * dump_player = media_player_get_current_karaoke_player();

	if (!dump_player) {
		return -1;
	}

	if(rett_read_data(STUB_CMD_RETT_GET_AL_PARAM, p_rett_debug_buffer, AL_PARAM_SIZE))
	{
		SYS_LOG_INF("read STUB_CMD_RETT_GET_AL_PARAM failed\n");
		return -EIO;
	}
	else
	{
		printk("AL param\n");
//		print_buffer_lazy(p_rett_debug_buffer,AL_PARAM_SIZE);

		memcpy(p_al_param->param, p_rett_debug_buffer, AL_PARAM_SIZE);
		p_al_param->set = 1;

		if(need_reinit){
//			bt_manager_avdtp_media_reinit();
//			btplayer_media_close();
//			btplayer_media_open();
			media_player_stop(dump_player);
//                        do{
////				k_sleep(10);
//				k_sleep(K_MSEC(10));
//				dump_player = media_player_get_current_karaoke_player();
//			}while(dump_player);

//			dump_player = media_player_get_current_karaoke_player();

//			do{
//				k_sleep(K_MSEC(10));
//				dump_player = media_player_get_current_karaoke_player();
//			}while(!dump_player);
			ret_val = media_player_set_mic_effect_addr(dump_player, p_al_param->param);
			ret_val = media_player_set_guitar_effect_addr(dump_player, p_al_param->gse_param);
//			k_sleep(K_MSEC(200));
			media_player_play(dump_player);
		}

		media_player_update_mic_effect_param(dump_player, NULL, 0);
	}

	if(rett_read_data(STUB_CMD_RETT_GET_CPU_PARAM, p_rett_debug_buffer, CPU_PARAM_SIZE))
	{
		SYS_LOG_INF("read STUB_CMD_RETT_GET_CPU_PARAM failed\n");
		return -EIO;
	}
	else
	{
		uint16_t mic_chn = 0;
		uint16_t guitar_chn = 0;

		printk("CPU param\n");
//		print_buffer_lazy(p_rett_debug_buffer,sizeof(rett_solution_param_t));
		karaoke_param_t * sol_param = (void *) p_rett_debug_buffer;

		mic_param_t* mic = &(sol_param->mic_gain);
		mic_param_t* guitar = &(sol_param->guitar_gain);
		SYS_LOG_INF("mic ch: %d, dig:%d\n", mic->channel_gain, mic->digital_gain);
		SYS_LOG_INF("guitar ch: %d, dig:%d\n", guitar->channel_gain, guitar->digital_gain);

		audio_policy_get_record_channel_configs(NULL, NULL, &mic_chn, &guitar_chn);

		audio_system_set_input_channel_gain(AUDIO_STREAM_KARAOKE, mic_chn, mic->digital_gain * 10, mic->channel_gain * 10);
		audio_system_set_input_channel_gain(AUDIO_STREAM_KARAOKE, guitar_chn, guitar->digital_gain * 10, guitar->channel_gain * 10);

		if(dump_player)
		{
			media_player_set_adc_gain(dump_player, mic_chn, mic->channel_gain * 10);
			media_player_set_adc_gain(dump_player, guitar_chn, guitar->channel_gain * 10);

            audio_effect_policy_set_mixer_param(1, (uint8_t*)&sol_param->mic_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(2, (uint8_t*)&sol_param->guitar_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(3, (uint8_t*)&sol_param->record_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(4, (uint8_t*)&sol_param->uac_download_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(5, (uint8_t*)&sol_param->uac_upload_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(6, (uint8_t*)&sol_param->record_uac_mixer, sizeof(mixer_param_t));
            audio_effect_policy_set_mixer_param(7, (uint8_t*)&sol_param->mixer7, sizeof(mixer_param_t));

            media_player_set_mixer_params(dump_player, 1, (mixer_param_t*)&sol_param->mic_mixer);
            media_player_set_mixer_params(dump_player, 2, (mixer_param_t*)&sol_param->guitar_mixer);
            media_player_set_mixer_params(dump_player, 3, (mixer_param_t*)&sol_param->record_mixer);
            media_player_set_mixer_params(dump_player, 4, (mixer_param_t*)&sol_param->uac_download_mixer);
            media_player_set_mixer_params(dump_player, 5, (mixer_param_t*)&sol_param->uac_upload_mixer);
            media_player_set_mixer_params(dump_player, 6, (mixer_param_t*)&sol_param->record_uac_mixer);
            media_player_set_mixer_params(dump_player, 7, (mixer_param_t*)&sol_param->mixer7);
		}
	}

	return ret_val;
}

#if 0
static s32_t rett_upload_file(void)
{
	int ret;
	char *name;
	RETT_FILES *file;
	void *data;
	int len;
	u8_t *buff;
	u8_t endfile[6] = { 0xFF, 0, 0, 0, 0, 0 };

	RETT_FILES files[7] = { { eExf_File, .aux=1, "aux_16.efx" },
		{ eExf_File, .aux=0, "music_16.efx" },
		{ eMusic_File, .mt=eMusic_Pa, "music_pa.bin" },
		{ eMusic_File, .mt=eMusic_Da, "music_da.bin" },
		{ eMusic_File, .mt=eMusic_Eda, "musiceda.bin" },
		{ eMusic_File, .mt=eMusic_1_1, "music1_1.bin" },
		{ eNo_File, .reserved=0, NULL } };

	file = &files[0];
	name = file->name;
	while (name != NULL) {
		SYS_LOG_INF("%s", name);
		ret = sd_fmap(name, &data, &len);
		if (ret != 0) {
			SYS_LOG_WRN("Can not load file %s\n", name);
		}

		buff = (u8_t *)app_mem_malloc(len + 6);
		if (buff == NULL) {
			SYS_LOG_ERR("Not enough memory.");
			break;
		}
		buff[0] = file->t;
		if (file->t == eExf_File) {
			buff[1] = file->aux;
			buff[2] = 16;
			buff[3] = 0;
			buff[4] = len & 0xFF;
			buff[5] = (len >> 8) & 0xFF;
		} else if (file->t == eMusic_File) {
			buff[1] = file->mt;
			buff[2] = 0;
			buff[3] = 0;
			buff[4] = len & 0xFF;
			buff[5] = (len >> 8) & 0xFF;
		} else {
			SYS_LOG_ERR("Wrong file type.");
			app_mem_free(buff);
			break;
		}
		memcpy(buff + 6, data, len);
		rett_write_data(STUB_CMD_RETT_UPLOAD_FILES, buff, len + 6);
		app_mem_free(buff);

		file++;
		name = file->name;
	}

	SYS_LOG_INF("End of file.");
	rett_write_data(STUB_CMD_RETT_UPLOAD_FILES, endfile, 6);

	return 0;
}
#endif

s32_t rett_cmd_deal(rett_read_status_t *rett_read_status, int need_reinit)
{
	//printk("param_change 0x%x\n", rett_read_status->param_change);

	if (rett_read_status->param_change == 1) {
		SYS_LOG_INF("mse changed.");
		rett_mse_deal(need_reinit);
	}

	return 0;
}

#if 0
static void write_application_properties(void *fg_app)
{
	int ret_val = 0;

	application_properties_t application_properties;

	SYS_LOG_INF("current ap: %s\n", (char *)fg_app);

	memset(&application_properties, 0x00, sizeof(application_properties));
	if ((memcmp(fg_app, APP_ID_LINEIN, strlen(APP_ID_LINEIN)) != 0))  {

		application_properties.aux_mode = UNAUX_MODE;

	} else {

		application_properties.aux_mode = AUX_MODE;

	}

	ret_val = aset_write_data(STUB_CMD_ASET_WRITE_APPLICATION_PROPERTIES, \
			&application_properties, sizeof(application_properties_t));
	if (ret_val) {
		//ACT_LOG_ID_INF(ALF_STR_write_application_properties__ASET_WRITE_APP_PRO_F, 1, ret_val);
	}else {
		//ACT_LOG_ID_INF(ALF_STR_write_application_properties__AUX_MODEDN, 1, application_properties.aux_mode);
	}

	SYS_LOG_INF("cur_func_id:%s\n", (char *)fg_app);
}
#endif



s32_t rett_set_mse_init(void)
{
	rett_write_case_info();

	return 0;
}


s32_t rett_upload_dsp_info(void)
{

	system_info_t system_info;
	memset((u8_t *)&system_info, 0, sizeof(system_info_t));

  	tool_get_dsp_freq_info(&system_info);

	if(rett_write_data(STUB_CMD_RETT_WRITE_SYSTEM_INFO, (void *)&system_info, sizeof(system_info_t)))
	{
		SYS_LOG_INF("send STUB_CMD_RETT_WRITE_SYSTEM_INFO failed\n");
		return -EIO;
	}

	void *dump_player = media_player_get_current_karaoke_player();
	if(dump_player)
	{
		if(version_uploaded == 0)
		{
			dsp_info_t *dsp_info;
			dsp_info = media_player_get_dsp_info(dump_player);
			u32_t len = dsp_info->dsp_version_len << 1;//dsp unit(short) transform to byte
			if(rett_write_data(STUB_CMD_RETT_WRITE_LIB_VERSION, (void *)(dsp_info->dsp_version_dsp_addr), len))
			{
				SYS_LOG_INF("send STUB_CMD_RETT_WRITE_LIB_VERSION failed\n");
				return -EIO;
			}
  			print_buffer_lazy("rett dsp version info:", (void *)dsp_info, len);
		}

		if(++version_uploaded > 10)
			version_uploaded = 0;

	}
	else{
		version_uploaded = 0;
	}

	return 0;
}

s32_t rett_upload_dsp_inner_eq(void)
{
	rett_read_update_t update = {0};
	int err_cnt = 0;

	if(rett_read_data(STUB_CMD_RETT_GET_NEED_UPLOAD_PEQ_INFO, &update, sizeof(rett_read_update_t)))
	{
		if (err_cnt > 5)
		{
			return -EIO;
		}
		else
		{
			err_cnt++;
		}
		SYS_LOG_INF("read STUB_CMD_RETT_GET_NEED_UPLOAD_PEQ_INFO failed %d times\n", err_cnt);
	}
	else
	{
		err_cnt = 0;
		//printk("%s read update %d\n",__func__, update.update);
		if(update.update)
		{
			void *dump_player = media_player_get_current_karaoke_player();
			if(dump_player)
			{
				media_effect_param_t param = {0};
				audio_policy_get_mic_param(&param, audio_effect_policy_get_mse_sub_type(), 0, 0);
				printk("%s read ptr 0x%x\n",__func__, (int)param.ptr);

				if(rett_write_data(STUB_CMD_RETT_UPLOAD_INNER_PEQ_INFO, param.ptr, param.size))
				{
					SYS_LOG_INF("send STUB_CMD_RETT_UPLOAD_INNER_PEQ_INFO failed\n");
					return -EIO;
				}
			}
		}
	}
	return 0;
}


void tool_rett_loop(void)
{
	rett_read_status_t rett_read_status;
	rett_read_status.param_change = 0;
	int rett_diff_version_flag = 0;
	media_player_t *dump_player;
	btplayer_mode_e cur_app = BTPLAYER_MODE_NONE;
	int ret_val = 0;
	u8_t err_cnt;
	bool rett_addr_configed = false;

	err_cnt = 0;

	version_uploaded = 0;

	if(!p_al_param){
		p_al_param = app_mem_malloc(sizeof(al_param_t));
		if(p_al_param == NULL)
		{
			printk("p_al_param malloc failed \n");
			goto exit;
		}
	}

	if(!p_rett_rw_buffer)
	{
		//p_rett_rw_buffer = app_mem_malloc(RETT_DATA_BUFFER_LEN);
		p_rett_rw_buffer = p_tool_rw_buffer;
		if (p_rett_rw_buffer == NULL)
		{
			goto exit;
		}
		memset(p_rett_rw_buffer, 0, RETT_DATA_BUFFER_LEN);
	}

	if(!p_rett_debug_buffer)
	{
		p_rett_debug_buffer = app_mem_malloc(AL_PARAM_SIZE);
		if (p_rett_debug_buffer == NULL)
		{
			goto exit;
		}
		memset(p_rett_debug_buffer, 0, AL_PARAM_SIZE);
	}
	
	rett_set_mse_init(); 

	while (1)
	{
		int pc_type = pc_connect_probe(STUB_PC_TOOL_RETT_REVERB_MODE);				
		if(pc_type != STUB_PC_TOOL_RETT_REVERB_MODE)
		{
			SYS_LOG_ERR("exit ,pc type error %d\n",pc_type);
			break;
		}
	
		//check if app is changed.
		cur_app = btplayer_get_mode();

//      	SYS_LOG_INF("rett_upload_dsp_info\n");
		if(rett_upload_dsp_info())		
		{
			SYS_LOG_INF("upload dsp info failed, exit rett\n");
			break;
		}

		int exit_status = 0;
		if(rett_read_data(STUB_CMD_RETT_EXIT, &exit_status, sizeof(exit_status)))	
		{
			SYS_LOG_INF("read STUB_CMD_RETT_EXIT failed, exit rett\n");
			break;
		}else{
			//SYS_LOG_INF("STUB_CMD_RETT_EXIT: %d\n", exit_status);
			//tool_rett_ack();	
		}

		if(exit_status == 1)
		{
			SYS_LOG_INF("exiting_rett %d\n", exit_status);
			//k_sleep(5*RETT_SLEEP_TIME);
			break;
		}

		// It can only get dumpable player when there is audio stream in processing.
		dump_player = media_player_get_current_karaoke_player();
		if (!dump_player || BTPLAYER_MODE_BR_CALL == cur_app)
		{
			//memset(&dsp_info, 0, sizeof(dsp_info_t));		
			rett_addr_configed = false;
			k_sleep(K_MSEC(RETT_SLEEP_TIME));
			continue;
		}
		else
		{
			if (!rett_addr_configed)
			{
				printk("To set rett Addr.");
				ret_val = media_player_set_mic_effect_addr(dump_player, p_al_param->param);
				ret_val = media_player_set_guitar_effect_addr(dump_player, p_al_param->gse_param);
				if (ret_val)
				{
					continue;
				}
				else
				{
					/* update user mse again, as it's updated in
					   "media_service_open->music_effect_open->music_effect_updata_param_by_volume"
					   when pause/play the player.
					   */
					rett_mse_deal(0);			//#todo
					rett_gse_deal();
					rett_addr_configed = true;
				}
			}
		}

		if(rett_read_data(STUB_CMD_RETT_GET_DIFF_VERSION_PARAM, &rett_diff_version_flag, sizeof(rett_diff_version_flag)))
		{
			SYS_LOG_INF("read STUB_CMD_RETT_GET_DIFF_VERSION_PARAM failed\n");
			rett_diff_version_flag = 0;
		}

		if(rett_read_data(STUB_CMD_RETT_GET_STATUS, &rett_read_status, sizeof(rett_read_status_t)))
		{
			if (err_cnt >= 5)
			{
				SYS_LOG_INF("read STUB_CMD_RETT_GET_STATUS failed 5 times, exit\n");
				break;
			}
			else
			{
				err_cnt++;
			}
			printk("read timeout %d\n", err_cnt);
		}
		else
		{
			err_cnt = 0;
			rett_cmd_deal(&rett_read_status, rett_diff_version_flag);
		}

		if (rett_read_data(STUB_CMD_RETT_GET_GSE_STATUS, &rett_read_status, sizeof(rett_read_status_t)))
		{
			if (err_cnt >= 5)
			{
				SYS_LOG_INF("read STUB_CMD_RETT_GET_GSE_STATUS failed 5 times, exit\n");
				break;
			}
			else
			{
				err_cnt++;
			}
			printk("gse read timeout %d\n", err_cnt);
		}
		else
		{
			rett_cmd_gse_deal(&rett_read_status);
		}

		rett_upload_dsp_inner_eq();
		k_sleep(K_MSEC(RETT_SLEEP_TIME));

	}
exit:
	dump_player = media_player_get_current_karaoke_player();
	if (dump_player)
	{
		//media_player_set_mic_effect_addr(dump_player, NULL);
	}

	printk("%s exit \n", __func__);
	if (p_rett_rw_buffer)
	{
		//app_mem_free(p_rett_rw_buffer);
		p_rett_rw_buffer = NULL;
	}
	if (p_rett_debug_buffer)
	{
		app_mem_free(p_rett_debug_buffer);
		p_rett_debug_buffer = NULL;
	}
//      if(p_al_param)
//      {
//      	app_mem_free(p_al_param);
//      	p_al_param = NULL;
//      }

}

void tool_rett_free_al_buffer(void)
{
	if(p_al_param)
	{
		app_mem_free(p_al_param);
		p_al_param = NULL;
	}
}
