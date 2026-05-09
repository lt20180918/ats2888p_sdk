
//#include <misc/util.h>
//#include <misc/byteorder.h>
#include <dsp_hal.h>
#include <stdint.h>
#include <stdbool.h>
#include <sys_manager.h>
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

#include <zephyr/drivers/flash.h>
#include <partition/partition.h>
#include <property_manager.h>

#define CONFIG_XSPI_NOR_ACTS_DEV_NAME DEVICE_DT_NAME(DT_NODELABEL(spinor))

#define ACT_LOG_MODEL_ID //"tool_rett"


#define AADT_DATA_BUFFER_LEN TOOL_RW_BUFFER_SIZE  //2048
#define AADT_SLEEP_TIME 500 //ms

#define AL_PARAM_SIZE   2048 //(MEMBER_SIZE(karaoke_effect_param_t, mse_para_info_array))
#define GSE_PARAM_SIZE   (1024)//(MEMBER_SIZE(guitar_effect_param_t, gse_para_info_array))
#define CPU_PARAM_SIZE   (1024)
#define MAX_PARAM_EFFECT_SIZE  (3072)
#define MSE_EQMAXPOINTCOUNT (40)

s32_t aadt_mse_write_errcode(void);   
s32_t aadt_dae_write_errcode(void);

extern void system_audio_volume_update_music_postprocess_da(short pa, u8_t vol);
extern void system_audio_volume_update_music_da(short da, u8_t vol);
extern void system_audio_volume_update_music_da_dot2ch(const s16_t* da0, const s16_t* da1, u8_t num);
extern void system_audio_volume_reset_music_da(void);

typedef struct{
	u8_t param[MAX_PARAM_EFFECT_SIZE];
	//u8_t gse_param[GSE_PARAM_SIZE];
	u8_t set;
} al_param_t;

static al_param_t *p_al_param = NULL;
//#define VOLUME_TABLE //not use
#ifdef VOLUME_TABLE
static volume_tabel_t *p_volume_table = NULL;
#endif

static u8_t *p_aadt_rw_buffer = NULL;
//#define APP_MALLOC_ADT_BUFFER
#ifdef APP_MALLOC_ADT_BUFFER
static u8_t *p_aadt_debug_buffer = NULL;
#else
static u8_t p_aadt_debug_buffer[AL_PARAM_SIZE];
#endif
static u8_t version_uploaded = 0;
static u16_t mic_support_modules_len = 0;
static u16_t dae_support_modules_len = 0;
static u16_t p_aadt_dae_effect_size = 0;
static u16_t p_aadt_read_full_flow = 0;
static u16_t p_aadt_read_full_flow_flag = 1;//default val 1 for fix connect tool first then play music tuning error
static btplayer_mode_e last_app = BTPLAYER_MODE_IDLE;

extern uint8_t tool_aadt_connected;

s32_t aadt_write_errorcode(short errcode);

enum Data_Type
{
    MUSIC = 1,
    KARAOK =2
};

enum Error_Code
{
    NO_ERR = 1,
    UNKNOWN_ERROR = -1,
    NO_ENOUGH_MEMORY = -2,
    READ_ERROR = -3,
    WRITE_ERROR = -4,
    SCENE_CHANGE = -5,
};

u8_t * audio_effect_get_aadt_param_addr(void)
{
	if(p_al_param && p_al_param->set)
		return p_al_param->param;
	else
		return NULL;
}

u8_t * audio_effect_get_aadt_music_param_addr(void)
{
	if(p_al_param && p_al_param->set)
		return p_al_param->param;
	else
		return NULL;
}

u16_t audio_effect_get_aadt_music_param_size(void)
{
	return p_aadt_dae_effect_size;
}

extern void bt_manager_avdtp_media_reinit(void);

s32_t aadt_read_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
	if(!p_aadt_rw_buffer){
		SYS_LOG_ERR("NULL p_aadt_rw_buffer\n");
		return -EIO;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
	if(data_len > AADT_DATA_BUFFER_LEN - 6){
		SYS_LOG_ERR("%s: data_len too long\n", __func__);
		return -EIO;
	}

	s32_t ret_val;
	int try_times = 0;
	int invalid_pac_num = 0;
	stub_ext_param_t ext_param;

	ext_param.opcode = cmd;
	ext_param.payload_len = 0;
	ext_param.rw_buffer = p_aadt_rw_buffer;

	ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

	if (!ret_val)
	{
		ext_param.payload_len = (u16_t)data_len;

		while(1)
		{
			if(try_times >= 3)
			{	
				SYS_LOG_ERR("aadt_read failed %d times\n", try_times);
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
	            ext_param.opcode = STUB_CMD_AADT_ACK;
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

s32_t aadt_read_data_ex(u16_t cmd, void *data_buffer, u32_t data_len, char* more_data)
{
	if(!p_aadt_rw_buffer){
		SYS_LOG_ERR("NULL p_aadt_rw_buffer\n");
		return -EIO;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
	if(data_len > AADT_DATA_BUFFER_LEN - 6){
		SYS_LOG_ERR("%s: data_len too long\n", __func__);
		return -EIO;
	}

	s32_t ret_val;
	int try_times = 0;
	int invalid_pac_num = 0;
	stub_ext_param_t ext_param;

	ext_param.opcode = cmd;
	ext_param.payload_len = 0;
	ext_param.rw_buffer = p_aadt_rw_buffer;

	ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

	if (!ret_val)
	{
		ext_param.payload_len = (u16_t)data_len;

		while(1)
		{
			if(try_times >= 3)
			{	
				SYS_LOG_ERR("aadt_read failed %d times\n", try_times);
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
				*more_data = ext_param.rw_buffer[3];
	            ext_param.opcode = STUB_CMD_AADT_ACK;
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

s32_t aadt_write_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
	if(!p_aadt_rw_buffer){
		SYS_LOG_ERR("NULL p_aadt_rw_buffer\n");
		return -EIO;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
    if(data_len > AADT_DATA_BUFFER_LEN - 6){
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
		ext_param.rw_buffer = p_aadt_rw_buffer;
		memset(p_aadt_rw_buffer, 0, AADT_DATA_BUFFER_LEN);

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
				memset(p_aadt_rw_buffer, 0, data_len+6);
				ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);

				if (!ret_val) 
				{
					if ((ext_param.rw_buffer[1] == 0x0a) && (ext_param.rw_buffer[2] == 0xfe)) 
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

static s32_t aadt_write_case_info(void)
{
	const char *szSlotionName = "288A100";
	solution_info_t	aadt_solution_info;
	memset(&aadt_solution_info, 0, sizeof(solution_info_t));
	memcpy(aadt_solution_info.bSolution_Info, szSlotionName, strlen(szSlotionName));
	aadt_solution_info.bMaxVol = MAX_AUDIO_VOL_LEVEL;
	aadt_solution_info.sMaxAdtSize = media_mem_get_cache_pool_size(ADT_MSG_BUFFER, AUDIO_STREAM_KARAOKE)-8;

	if (aadt_write_data(STUB_CMD_AADT_WRITE_SOLUTION_INFO, &aadt_solution_info, sizeof(solution_info_t)))
	{
		SYS_LOG_INF("send aadt sulotion info failed\n");
		return -EIO;
	}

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

void set_aadt_change_flag(short flag)
{
	media_player_t * dump_player = media_player_get_current_karaoke_player();

	if (!dump_player) {
		return;
	}

	dsp_info_t *dsp_info;
	dsp_info = media_player_get_dsp_info(dump_player);
	dsp_info->dsp_adt_change_flag = flag; 
}

short get_aadt_change_flag()
{
	media_player_t * dump_player = media_player_get_current_karaoke_player();

	if (!dump_player) {
		return 0;
	}

	dsp_info_t *dsp_info;
	dsp_info = media_player_get_dsp_info(dump_player);
	if (!dsp_info->dsp_adt_change_flag)
		return 0;

	int i=0;
	while (dsp_info->dsp_adt_change_flag) {
		os_sleep(10);
		i++;
		if ((!dsp_info->dsp_adt_change_flag) || (i > 5)) {
			dsp_info->dsp_adt_change_flag = 0;
			break;
		}
	}
	return dsp_info->dsp_adt_change_flag;
}

static s32_t aadt_mse_deal(int need_reinit, aadt_read_status_t *aadt_read_status)
{
	int ret_val = 0;

	media_player_t * dump_player = media_player_get_current_karaoke_player();

	if (!dump_player) {
		return -1;
	}

	if (aadt_read_status->karaoke_data_update && get_aadt_change_flag() == 0) {
		char more_data = 0;
		short all_size = 0;
		if(aadt_read_data_ex(STUB_CMD_AADT_GET_KARAOK_INFO, p_aadt_debug_buffer, AL_PARAM_SIZE, &more_data))
		{
			SYS_LOG_INF("read STUB_CMD_AADT_GET_MODULE_INFO failed\n"); 
			return -EIO;
		}
		else
		{
	//		print_buffer_lazy(p_aadt_debug_buffer,AL_PARAM_SIZE);

			short data_size = ((p_aadt_debug_buffer[1] << 8) & 0xFF00) + p_aadt_debug_buffer[0];
			memcpy(p_al_param->param, &p_aadt_debug_buffer[2], data_size);
			printk("karaok param %d %d data_size %d\n", p_aadt_debug_buffer[0], p_aadt_debug_buffer[1], data_size);
			p_al_param->set = 1; 
			

			if(need_reinit){
				media_player_stop(dump_player);
				ret_val = media_player_set_mic_effect_addr(dump_player, p_al_param->param);
				///ret_val = media_player_set_guitar_effect_addr(dump_player, p_al_param->gse_param);
				media_player_play(dump_player);
			}

			if (!more_data){
				set_aadt_change_flag(1);
				media_player_update_mic_effect_param(dump_player, NULL, data_size); 
				media_player_set_dsp_mic_update_flow(dump_player);
				printk("media_player_set_dsp_mic_update_flow ok \n"); 
			} else {
				all_size = data_size;
			}
		}
		if (more_data){
			if(aadt_read_data(STUB_CMD_AADT_GET_KARAOK_INFO, p_aadt_debug_buffer, AL_PARAM_SIZE)){
				SYS_LOG_INF("read STUB_CMD_AADT_GET_MODULE_INFO failed\n"); 
				return -EIO;
			}
			else{
				short data_size = ((p_aadt_debug_buffer[1] << 8) & 0xFF00) + p_aadt_debug_buffer[0];
				char *p = &p_al_param->param[all_size];
				all_size += data_size;
				memcpy(p, &p_aadt_debug_buffer[2], data_size);
				printk("more karaok %d %d data_size %d all_size %d\n", p_aadt_debug_buffer[0], p_aadt_debug_buffer[1], data_size, all_size);

				set_aadt_change_flag(1);
				media_player_update_mic_effect_param(dump_player, NULL, all_size); 
				media_player_set_dsp_mic_update_flow(dump_player);
				printk("media_player_set_dsp_mic_update_flow more ok \n"); 
			}
		}
	}
	if (aadt_read_status->gain_data_update){
		if(aadt_read_data(STUB_CMD_AADT_GET_SYSTEM_INFO, p_aadt_debug_buffer, CPU_PARAM_SIZE)) 
		{
			SYS_LOG_INF("read STUB_CMD_AADT_GET_SYSTEM_INFO failed\n");
			return -EIO;
		}
		else
		{
			uint16_t mic_chn = 0;
			uint16_t guitar_chn = 0;

			printk("CPU param\n");
	//		print_buffer_lazy(p_aadt_debug_buffer,sizeof(rett_solution_param_t));
			karaoke_param_t * sol_param = (void *) p_aadt_debug_buffer;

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
	}

	aadt_mse_write_errcode();
	

	return ret_val;
}

int aadt_dae_set_read_state(uint8_t stream_type)
{
    if(stream_type == 0) {
    	p_aadt_read_full_flow = MUSIC;
    } else {
        //aadt_stream_type = stream_type;
    }
	return 0;
}

int aadt_dae_read_full_flow()
{
	printk("aadt_dae_read_full_flow\n");
	short nVal = MUSIC;
	if(aadt_write_data(STUB_CMD_AADT_GET_AADT_FULL_FLOW_INFO, &nVal, sizeof(short)))
	{
		SYS_LOG_INF("send STUB_CMD_RETT_WRITE_SYSTEM_INFO failed\n");
		return -EIO;
	}
	p_aadt_read_full_flow_flag = 1;
	p_aadt_read_full_flow = 0;
	return 0;
}

static s32_t aadt_dae_deal(int need_reinit, aadt_read_status_t *aadt_read_status)
{
	int ret_val = 0;

	media_player_t *dump_player = media_player_get_current_dumpable_player();

    if (!dump_player)
    {
        return -1;
    }

	if (aadt_read_status->module_data_update && get_aadt_change_flag() == 0) {
		char more_data = 0;
		short all_size = 0;
		if(aadt_read_data_ex(STUB_CMD_AADT_GET_MODULE_INFO, p_aadt_debug_buffer, AL_PARAM_SIZE, &more_data))
		{
			SYS_LOG_INF("read STUB_CMD_AADT_GET_MODULE_INFO failed\n"); 
			return -EIO;
		}
		else
		{
	//		print_buffer_lazy(p_aadt_debug_buffer,AL_PARAM_SIZE);

			short data_size = ((p_aadt_debug_buffer[1] << 8) & 0xFF00) + p_aadt_debug_buffer[0];
			printk("music param %d %d data_size %d\n", p_aadt_debug_buffer[0], p_aadt_debug_buffer[1], data_size);
			memcpy(p_al_param->param, &p_aadt_debug_buffer[2], data_size);
			p_aadt_dae_effect_size = data_size; 

			if(need_reinit){

				media_player_stop(dump_player);
				ret_val = media_player_set_mic_effect_addr(dump_player, p_al_param->param);
				///ret_val = media_player_set_guitar_effect_addr(dump_player, p_al_param->gse_param);
				media_player_play(dump_player);
			}

			//media_player_update_mic_effect_param(dump_player, NULL, 0);
			p_al_param->set = 1;
			if (!more_data){
				set_aadt_change_flag(1);
				SYS_LOG_INF("update para");
				media_player_update_effect_param(dump_player, p_al_param->param, data_size);
				media_player_set_dsp_dae_update_flow(dump_player);
			} else {
				all_size = data_size;
			}
		}
		if (more_data){
			if(aadt_read_data(STUB_CMD_AADT_GET_MODULE_INFO, p_aadt_debug_buffer, AL_PARAM_SIZE))
			{
				SYS_LOG_INF("read STUB_CMD_AADT_GET_MODULE_INFO failed\n"); 
				return -EIO;
			}
			else
			{
				short data_size = ((p_aadt_debug_buffer[1] << 8) & 0xFF00) + p_aadt_debug_buffer[0];
				printk("music more param %d %d data_size %d\n", p_aadt_debug_buffer[0], p_aadt_debug_buffer[1], data_size);
				char *p = &p_al_param->param[all_size];
				memcpy(p, &p_aadt_debug_buffer[2], data_size); 
				all_size += data_size;
				p_aadt_dae_effect_size = all_size; 

				p_al_param->set = 1;
				set_aadt_change_flag(1);
				SYS_LOG_INF("update more");
				media_player_update_effect_param(dump_player, p_al_param->param, p_aadt_dae_effect_size);
				media_player_set_dsp_dae_update_flow(dump_player);
			}
		}
	}

	aadt_dae_write_errcode();

	return ret_val;

}

static s32_t aadt_save_tmp_dae_effect(aadt_read_status_t *aadt_read_status)
{
	media_player_t *dump_player = media_player_get_current_dumpable_player();
    if (dump_player)
    {
        return -1;
    }

	media_player_t * karaok_player = media_player_get_current_karaoke_player();
	if (!karaok_player) {
		return -1;
	}

	if (aadt_read_status->module_data_update && get_aadt_change_flag() == 0) 
	{
		if(aadt_read_data(STUB_CMD_AADT_GET_MODULE_INFO, p_aadt_debug_buffer, AL_PARAM_SIZE))
		{
			SYS_LOG_INF("read STUB_CMD_AADT_GET_MODULE_INFO failed\n"); 
			return -EIO;
		}
		else
		{
			short data_size = ((p_aadt_debug_buffer[1] << 8) & 0xFF00) + p_aadt_debug_buffer[0];
			printk("save music param %d %d %d data_size %d, flag: %d\n",
                p_aadt_debug_buffer[0], p_aadt_debug_buffer[1], p_aadt_debug_buffer[2],
                data_size, p_aadt_read_full_flow_flag);
			if (p_aadt_debug_buffer[2] == 0x05 && p_aadt_read_full_flow_flag){
				memcpy(p_al_param->param, &p_aadt_debug_buffer[2], data_size);
				p_aadt_dae_effect_size = data_size; 

				p_al_param->set = 1;
				set_aadt_change_flag(1);
			
				p_aadt_read_full_flow_flag = 0;
				media_player_update_mic_effect_param(karaok_player, NULL, data_size); 
				media_player_set_dsp_mic_save_dae_tmp_flow(karaok_player);
			}
		}
	}
	return 0;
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

static s32_t aadt_param_save(int data_id, u8_t *buf, int size, const struct device *dev)
{
	char *name = NULL;
	int off = 0;
	int ret = 0;
	uint8_t flag = 0;
	const struct partition_entry *part = partition_get_part(PARTITION_FILE_ID_OTA_TEMP);

	switch(data_id)
	{
	case AADT_DAE + 1:
		name = "AADT_DAE";
		off = 1024 * 4 * AADT_DAE;
		break;
	case AADT_MSE + 1:
		name = "AADT_MSE";
		off = 1024 * 4 * AADT_MSE;
		break;
	case AADT_CH + 1:
		name = "AADT_CH";
		off = 1024 * 4 * AADT_CH;
		break;
	case AADT_MIC + 1:
		name = "AADT_MIC";
		off = 1024 * 4 * AADT_MIC;
		break;
	case AADT_AUX + 1:
		name = "AADT_AUX";
		off = 1024 * 4 * AADT_AUX;
		break;
	default:
		SYS_LOG_ERR("err data_id:%d\n", data_id);
		break;
	}

	if(name)
	{
		flag = 0;
		ret = property_set(name, &flag, sizeof(flag));
		if(ret)
		{
			SYS_LOG_ERR("clear vram aadt:%d %s", data_id, name);
			return -1;
		}
		ret = flash_write(dev, part->offset + off, buf, size);
		if(ret)
		{
			SYS_LOG_ERR("flash wirte aadt:%d %s", data_id, name);
			property_set(name, &flag, sizeof(flag));
			return -1;
		}
		flag = 1;
		ret = property_set(name, &flag, sizeof(flag));
		if(ret)
		{
			SYS_LOG_ERR("set vram aadt:%d %s", data_id, name);
			return -1;
		}
	}
	SYS_LOG_INF("save addr:0x%x data_id:%d name:%s len:%d ok", part->offset + off, data_id, name, size);
	return 0;
}

static s32_t aadt_download_deal(aadt_read_status_t *aadt_read_status)
{
    	char more_data = 0;
	short all_size = 0;
	short data_offset = 0;
	short data_id = 0;
	short data_size = 0;
	struct device *f_dev;
	const struct partition_entry *part;
	int ret = 0;

	if(aadt_read_status->download_staus){
		f_dev = (struct device *)device_get_binding(CONFIG_XSPI_NOR_ACTS_DEV_NAME);
		part = partition_get_part(PARTITION_FILE_ID_OTA_TEMP);
		if (!part || !f_dev) {
		    printk("aadt save:%p,%p err\n", part, f_dev);
		    return -1;
		}

		if(part->size < AUDIO_EFFECT_AREA_SIZE) {
		    printk("aadt part 0x%x < 0x%x\n", part->size, AUDIO_EFFECT_AREA_SIZE);
		    return -1;
		}

		ret = flash_erase(f_dev, part->offset, AUDIO_EFFECT_AREA_SIZE);
		if(ret)
		{
			printk("erase err\n");
			return -1;
		}

		while(1){
			if(aadt_read_data_ex(STUB_CMD_AADT_GET_SYSTEM_INFO_EXT, p_aadt_debug_buffer, AL_PARAM_SIZE, &more_data)){
				SYS_LOG_ERR("STUB_CMD_AADT_GET_SYSTEM_INFO_EXT");
				return -EIO;
			}else{
				data_size = ((p_aadt_debug_buffer[1] << 8) & 0xFF00) + p_aadt_debug_buffer[0];
				data_id = ((p_aadt_debug_buffer[3] << 8) & 0xFF00) + p_aadt_debug_buffer[2];
				all_size = ((p_aadt_debug_buffer[5] << 8) & 0xFF00) + p_aadt_debug_buffer[4];

				if(all_size + 8 > sizeof(p_al_param->param))
				{
					SYS_LOG_ERR("all_size:%d", all_size);
					break;
				}

				SYS_LOG_INF("data_size:%d  data_id:%d data_offset:%d all_size:%d\n", data_size, data_id, data_offset, all_size);

				memcpy(p_al_param->param + data_offset + 8, &p_aadt_debug_buffer[8], data_size);
				data_offset += data_size;

				if(data_offset == all_size)
				{
					memcpy(p_al_param->param, &p_aadt_debug_buffer, 8);
					ret = aadt_param_save(data_id, p_al_param->param, all_size + 8, f_dev);
					all_size = 0;
					data_offset = 0;
					if(ret)
					{
						aadt_write_errorcode(NO_ERR);
						break;
					}
				}

				if (!more_data){
					printk("read ok \n");
					aadt_write_errorcode(NO_ERR);
					break;
				}else{
					if(data_size == 0)
					{
						printk("no more data\n");
						aadt_write_errorcode(NO_ERR);
					}
				}
			}
		}
		system_power_reboot(0);
	}

	return 0;
}

s32_t aadt_cmd_deal(aadt_read_status_t *aadt_read_status, int need_reinit) 
{
	printk("module_data_update 0x%x\n", aadt_read_status->module_data_update);
	printk("karaoke_data_update 0x%x\n", aadt_read_status->karaoke_data_update);
	printk("gain_data_update 0x%x adt_change_flag 0x%x\n", aadt_read_status->gain_data_update, get_aadt_change_flag());
	printk("download_staus 0x%x\n", aadt_read_status->download_staus);
	aadt_mse_deal(need_reinit, aadt_read_status);
	aadt_dae_deal(need_reinit, aadt_read_status);
	aadt_save_tmp_dae_effect(aadt_read_status);
	aadt_download_deal(aadt_read_status);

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



s32_t aadt_set_init(void)
{
	aadt_write_case_info();

	return 0;
}


s32_t aadt_upload_dsp_info(void)
{

	system_info_t system_info;
	memset((u8_t *)&system_info, 0, sizeof(system_info_t));

  	tool_get_dsp_freq_info(&system_info);

	if(aadt_write_data(STUB_CMD_AADT_WRITE_DSP_INFO, (void *)&system_info, sizeof(system_info_t)))
	{
		SYS_LOG_INF("send STUB_CMD_RETT_WRITE_SYSTEM_INFO failed\n");
		return -EIO;
	}

	/*void *dump_player = media_player_get_current_karaoke_player();
	if(dump_player)
	{
		if(version_uploaded == 0)
		{
			dsp_info_t *dsp_info;
			dsp_info = media_player_get_dsp_info(dump_player);
			u32_t len = dsp_info->dsp_version_len << 1;//dsp unit(short) transform to byte
			if(aadt_write_data(STUB_CMD_RETT_WRITE_LIB_VERSION, (void *)(dsp_info->dsp_version_dsp_addr), len))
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
	}*/

	return 0;
}

s32_t aadt_get_dsp_mic_support_modules(void) 
{
	media_player_t *dump_player = media_player_get_current_karaoke_player();
	int ret = 0;
	if (dump_player && !mic_support_modules_len){
		ret = media_player_get_dsp_mic_support_modules(dump_player);

		dsp_info_t *dsp_info;
		dsp_info = media_player_get_dsp_info(dump_player);
		printk("dsp_info->dsp_support_modules_len mic %d\n", dsp_info->dsp_support_modules_len*2);
		if (dsp_info->dsp_support_modules_len > 0){
			ret = aadt_write_data(STUB_CMD_AADT_WRITE_MIC_MODULE_INFO, dsp_info->dsp_support_modules, dsp_info->dsp_support_modules_len*2);
			if(ret)
			{
				SYS_LOG_INF("send STUB_CMD_AADT_WRITE_MIC_MODULE_INFO failed\n");
				return -EIO;
			}
			mic_support_modules_len = dsp_info->dsp_support_modules_len*2;
		}
	} 

	return ret;
}

s32_t aadt_mse_write_errcode(void)  
{
	media_player_t *dump_player = media_player_get_current_karaoke_player();
	int ret = 0;
	if (dump_player){

		dsp_info_t *dsp_info;
		dsp_info = media_player_get_dsp_info(dump_player);
		if (dsp_info->dsp_adt_mse_errcode != 0){
			ret = aadt_write_data(STUB_CMD_AADT_WRITE_ADT_ERROR_CODE, &dsp_info->dsp_adt_mse_errcode, 4); 
			printk("aadt_packet mse ret %d\n", dsp_info->dsp_adt_mse_errcode);
			dsp_info->dsp_adt_mse_errcode = 0;
			if(ret)
			{
				SYS_LOG_INF("send mse STUB_CMD_AADT_WRITE_ADT_ERROR_CODE failed\n");
				return -EIO;
			}
		}
	}

	return ret;
}

s32_t aadt_dae_write_errcode(void)  
{
	media_player_t *dump_player = media_player_get_current_karaoke_player();
	int ret = 0;
	if (dump_player){

		dsp_info_t *dsp_info;
		dsp_info = media_player_get_dsp_info(dump_player);
		if (dsp_info->dsp_adt_dae_errcode != 0){
			ret = aadt_write_data(STUB_CMD_AADT_WRITE_ADT_ERROR_CODE, &dsp_info->dsp_adt_dae_errcode, 4); 
			printk("aadt_packet dae ret %d\n", dsp_info->dsp_adt_dae_errcode);
			dsp_info->dsp_adt_dae_errcode = 0;
			if(ret)
			{
				SYS_LOG_INF("send dae STUB_CMD_AADT_WRITE_ADT_ERROR_CODE failed\n");
				return -EIO;
			}
		}
	}

	return ret;
}

s32_t aadt_write_errorcode(short errcode)
{
	int ret = 0;
	short val = errcode;
	ret = aadt_write_data(STUB_CMD_AADT_WRITE_ERROR_CODE, &val, 2); 
	printk("adt errcode %d\n", errcode);
	if(ret)
	{
		SYS_LOG_INF("send mse STUB_CMD_AADT_WRITE_ERROR_CODE failed\n");
		return -EIO;
	}
	return 0;
}

s32_t aadt_get_dsp_dae_support_modules(void) 
{
	media_player_t *dump_player = media_player_get_current_dumpable_player();
	int ret = 0;
	if (dump_player && !dae_support_modules_len){
		ret = media_player_get_dsp_dae_support_modules(dump_player);

		media_player_t *karaok_player = media_player_get_current_karaoke_player();
		dsp_info_t *dsp_info;
		dsp_info = media_player_get_dsp_info(karaok_player);
		printk("dsp_info->dsp_support_modules_len dae %d\n", dsp_info->dsp_support_modules_len*2);
		if (dsp_info->dsp_support_modules_len > 0){
			ret = aadt_write_data(STUB_CMD_AADT_WRITE_DAE_MODULE_INFO, dsp_info->dsp_support_modules, dsp_info->dsp_support_modules_len*2);
			if(ret)
			{
				SYS_LOG_INF("send STUB_CMD_AADT_WRITE_DAE_MODULE_INFO failed\n");
				return -EIO;
			}
			dae_support_modules_len = dsp_info->dsp_support_modules_len*2;
		}
	}

	return ret;
}

s32_t aadt_upload_dsp_inner_eq(void)
{
	rett_read_update_t update = {0};
	int err_cnt = 0;

	if(aadt_read_data(STUB_CMD_RETT_GET_NEED_UPLOAD_PEQ_INFO, &update, sizeof(rett_read_update_t)))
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

				if(aadt_write_data(STUB_CMD_RETT_UPLOAD_INNER_PEQ_INFO, param.ptr, param.size))
				{
					SYS_LOG_INF("send STUB_CMD_RETT_UPLOAD_INNER_PEQ_INFO failed\n");
					return -EIO;
				}
			}
		}
	}
	return 0;
}

#ifdef VOLUME_TABLE
static int aadt_get_volume_table_status(void)
{
    int32_t status = -1;
    int ret = -1;
    ret = aadt_read_data(STUB_CMD_AADT_GET_VOLUME_TABLE_STATUS, &status, 4);
    if (ret)
    {
        SYS_LOG_INF("read STUB_CMD_AADT_GET_VOLUME_TABLE_STATUS failed\n"); 
    }
    return status;
}
#endif

//从PC工具读取音量值并设置给media
static s32_t aadt_volume_deal(int cur_app)
{
    int ret;
    int volume;

    ret = aadt_read_data(STUB_CMD_AADT_GET_VOLUME, &volume, sizeof(volume));

    if (!ret)
    {
        SYS_LOG_INF("new volume: %d\n", volume);
        system_volume_update(AUDIO_STREAM_DEFAULT, volume);

        if (BTPLAYER_MODE_BR_MUSIC == cur_app)
        {
            bt_manager_avrcp_sync_vol_to_remote(volume);
        }
    }
    else
    {
        SYS_LOG_INF("read STUB_CMD_ASET_READ_VOLUME failed\n");
    }

    return 0;
}

#ifdef VOLUME_TABLE
static int aadt_volume_table_deal(int cur_app)
{
    s32_t ret;

    if (audio_policy_get_multi_channle() != MULTI_CH_MODE_1_1) 
    {
	ret = aadt_read_data(STUB_CMD_AADT_GET_VOLUME_TABLE_DATA, p_volume_table, sizeof(volume_tabel_t));
	if (0 == ret)
	{
		//p_volume_table->bEnVolumeTabel = 1;//test code
	    if (p_volume_table->bEnVolumeTabel)
	    {
		SYS_LOG_INF("update da and pa.\n");
		for (int i = 0; i < MAX_AUDIO_VOL_LEVEL + 1; i++)
		{
		    printk("level:%d da:%d pa:%d\n", i, p_volume_table->stVolumeInfo[i].sDAVal, p_volume_table->stVolumeInfo[i].sPAVal);
		    system_audio_volume_update_music_da( p_volume_table->stVolumeInfo[i].sDAVal, i);
		    system_audio_volume_update_music_postprocess_da(p_volume_table->stVolumeInfo[i].sPAVal, i);
		}
    
		if (audio_policy_get_output_support_multi_track(AUDIO_STREAM_KARAOKE))
		{
		    volume_tabel_dot2ch_t *p_vt0 = NULL;
		    p_vt0 = app_mem_malloc(sizeof(volume_tabel_dot2ch_t));
		    if (p_vt0 == NULL)
		    {
			SYS_LOG_INF("Failed to malloc.");
			return -1;
		    }
		    memset(p_vt0, 0, sizeof(volume_tabel_dot2ch_t));
    
		    ret = aadt_read_data(STUB_CMD_AADT_GET_VOLUME_TABLE_DATA_DOT2CH, p_vt0, sizeof(volume_tabel_dot2ch_t));
		    if (0 == ret)
		    {
			SYS_LOG_INF("update .2ch da.\n");
			system_audio_volume_update_music_da_dot2ch(p_vt0->da0, p_vt0->da1, MAX_AUDIO_VOL_LEVEL + 1);
		    }
		    else
		    {
			SYS_LOG_WRN("read data error.");
		    }
		    app_mem_free(p_vt0);
		}
	    }
	    else
	    {
		SYS_LOG_INF("Reset da and pa.\n");
		system_audio_volume_reset_music_da();
	    }
	}
	else
	{
	    SYS_LOG_WRN("read data error.");
	}
    }
//#if 0
    if (audio_policy_get_multi_channle() == MULTI_CH_MODE_1_1)
    {
        VOLUME_TABLE_011 *p_al = app_mem_malloc(sizeof(VOLUME_TABLE_011));
        if (p_al == NULL)
        {
            SYS_LOG_INF("Failed to malloc vt.");
            return -1;
        }
        ret = aadt_read_data(STUB_CMD_AADT_GET_VOLUME_TABLE_DATA_0_11, p_al,
                             sizeof(VOLUME_TABLE_011)); 
        if (0 == ret)
        {
			//p_al->enable = 1;//test code 
            if (p_al->enable)
            {
                SYS_LOG_INF("update eM0_1_1.\n");
                s16_t da0[MAX_AUDIO_VOL_LEVEL + 1];
                s16_t da1[MAX_AUDIO_VOL_LEVEL + 1];
                PADA_0_11 *p_a = (PADA_0_11 *)p_al->table;
                for (int i = 0; i <= MAX_AUDIO_VOL_LEVEL; i++)
                {
                    da0[i] = p_a->pa0;
                    da1[i] = p_a->pa1;
		    printk("level:%d pa0:%d pa1:%d, da0:%d da1:%d\n", i, (s16_t)p_a->pa0, (s16_t)p_a->pa1, (s16_t)p_a->da0, (s16_t)p_a->da1);
		    system_audio_volume_update_music_da(p_a->da0, i);
		    system_audio_volume_update_music_postprocess_da(p_a->da1, i);
                    p_a++;
                }
		system_audio_volume_update_music_da_dot2ch(da0, da1, MAX_AUDIO_VOL_LEVEL + 1); 
            }
            else
            {
                SYS_LOG_INF("Reset eM0_1_1\n");
		system_audio_volume_reset_music_da();
            }
        }
        else
        {
            SYS_LOG_WRN("read data error.");
        }
        app_mem_free(p_al);
    }
//#endif
    aadt_volume_deal(cur_app);

    return 0;
}
#endif

static int aadt_get_volume_status(void)
{
    int32_t status = 0;
    int ret = -1;
    ret = aadt_read_data(STUB_CMD_AADT_GET_VOLUME_STATUS, &status, 4);
    if (ret)
    {
        SYS_LOG_INF("read STUB_CMD_AADT_GET_VOLUME_STATUS failed\n"); 
    }
    return status;
}

static short aadt_get_multi_channel(void)
{
    int16_t multi_ch = 1;
    int ret = -1;
    ret = aadt_read_data(STUB_CMD_AADT_GET_MULTI_CHANNEL, &multi_ch, 2);
    if (ret)
    {
        SYS_LOG_INF("read STUB_CMD_AADT_GET_MULTI_CHANNEL failed\n"); 
    }
	SYS_LOG_INF("get multi channel %d\n", multi_ch);
    return multi_ch;
}


void tool_aadt_loop(void)
{
	aadt_read_status_t aadt_read_status;
	aadt_read_status.module_data_update = 0;
	aadt_read_status.gain_data_update = 0;

	rett_read_status_t rett_read_status;
	rett_read_status.param_change = 0;
	media_player_t *dump_player;
	btplayer_mode_e cur_app = BTPLAYER_MODE_NONE;
	int ret_val = 0;
	u8_t err_cnt;
	bool rett_addr_configed = false;
	p_aadt_read_full_flow_flag = 1;
	mic_support_modules_len = 0;
	dae_support_modules_len = 0;
    last_app = BTPLAYER_MODE_IDLE;

	err_cnt = 0;

	version_uploaded = 0;

	if(!p_aadt_rw_buffer)
	{
		//p_aadt_rw_buffer = app_mem_malloc(AADT_DATA_BUFFER_LEN);
		p_aadt_rw_buffer = p_tool_rw_buffer;
		if (p_aadt_rw_buffer == NULL)
		{
			printk("p_aadt_rw_buffer1 = NULL \n");
			goto exit;
		}
		memset(p_aadt_rw_buffer, 0, AADT_DATA_BUFFER_LEN);
	}

	if(!p_al_param){
		p_al_param = app_mem_malloc(sizeof(al_param_t));
		if(p_al_param == NULL)
		{
			printk("p_al_param malloc failed \n");
			aadt_write_errorcode(NO_ENOUGH_MEMORY);
			goto exit;
		}
	}

#ifdef APP_MALLOC_ADT_BUFFER
	if(!p_aadt_debug_buffer)
	{
		p_aadt_debug_buffer = app_mem_malloc(AL_PARAM_SIZE);
		if (p_aadt_debug_buffer == NULL)
		{
			printk("p_aadt_rw_buffer2 = NULL \n");
			goto exit;
		}
		memset(p_aadt_debug_buffer, 0, AL_PARAM_SIZE);
	}
#else
	memset(p_aadt_debug_buffer, 0, AL_PARAM_SIZE);
#endif

#ifdef VOLUME_TABLE
	if (!p_volume_table) 
    {
        p_volume_table = app_mem_malloc(sizeof(volume_tabel_t));
        if (p_volume_table == NULL)
        {
            SYS_LOG_ERR("p_volume_table malloc failed\n");
            goto exit;
        }
        memset(p_volume_table, 0, sizeof(volume_tabel_t));
    }
#endif
	
	aadt_set_init(); 
	short multi_ch = aadt_get_multi_channel(); 
	audio_policy_set_multi_channel(multi_ch);
	if (aadt_get_dsp_dae_support_modules())
	{
		SYS_LOG_INF("aadt_get_dsp_dae_support_modules failed\n");
	}
	if(aadt_get_dsp_mic_support_modules()) 		
	{
		SYS_LOG_INF("aadt_get_dsp_mic_support_modules failed\n");
	}

	media_player_set_aadt_callback(aadt_dae_set_read_state);
	set_aadt_change_flag(0);
    tool_aadt_connected = 1;

	while (1)
	{
		int pc_type = pc_connect_probe(STUB_PC_TOOL_AADT_MODE);				
		if(pc_type != STUB_PC_TOOL_AADT_MODE)
		{
			SYS_LOG_ERR("exit ,pc type error %d\n",pc_type);
			break;
		}
	
		//check if app is changed.
		cur_app = btplayer_get_mode();

		if(aadt_upload_dsp_info())		
		{
			SYS_LOG_INF("upload dsp info failed, exit aadt\n");
			break;
		}

		if (aadt_get_dsp_dae_support_modules())
		{
			SYS_LOG_INF("aadt_get_dsp_dae_support_modules failed\n");
		}

		if(aadt_get_dsp_mic_support_modules()) 		
		{
			SYS_LOG_INF("aadt_get_dsp_mic_support_modules failed\n");
		}

		if (p_aadt_read_full_flow != 0 )
		{
			aadt_dae_read_full_flow();
		}
        if(last_app != cur_app) {
            SYS_LOG_INF("cur_app: %d", cur_app);
            if(last_app != BTPLAYER_MODE_IDLE) {
                aadt_write_errorcode(SCENE_CHANGE);
            }
            last_app = cur_app;
        }

		// It can only get dumpable player when there is audio stream in processing.
		dump_player = media_player_get_current_karaoke_player(); 
		if (!dump_player || BTPLAYER_MODE_BR_CALL == cur_app)
		{
			//memset(&dsp_info, 0, sizeof(dsp_info_t));		
			rett_addr_configed = false;
			k_sleep(K_MSEC(AADT_SLEEP_TIME));
			continue;
		}
		else
		{
			if (!rett_addr_configed)
			{
				printk("To set aadt Addr.");
				ret_val = media_player_set_mic_effect_addr(dump_player, p_al_param->param);
				///ret_val = media_player_set_guitar_effect_addr(dump_player, p_al_param->gse_param);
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
					//aadt_mse_deal(0, &aadt_read_status);			//#todo
					//aadt_gse_deal();
					rett_addr_configed = true;
				}
			}
		} 

		if(aadt_read_data(STUB_CMD_AADT_GET_STATUS, &aadt_read_status, sizeof(aadt_read_status_t)))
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
			aadt_cmd_deal(&aadt_read_status, 0);
		}

#ifdef VOLUME_TABLE
		ret_val = aadt_get_volume_table_status();
        if (ret_val == 1) 
        {
            aadt_volume_table_deal(cur_app);
        }
#endif

		ret_val = aadt_get_volume_status();
		if (ret_val == 1)
		{
			aadt_volume_deal(cur_app);
		}

		//aadt_upload_dsp_inner_eq();
		k_sleep(K_MSEC(AADT_SLEEP_TIME));

	}
exit:
	dump_player = media_player_get_current_karaoke_player();
	if (dump_player)
	{
		//media_player_set_mic_effect_addr(dump_player, NULL);
	}

	printk("%s exit \n", __func__);
    tool_aadt_connected = 0;
	if (p_aadt_rw_buffer)
	{
		//app_mem_free(p_aadt_rw_buffer);
		p_aadt_rw_buffer = NULL;
	}
#ifdef APP_MALLOC_ADT_BUFFER
	if (p_aadt_debug_buffer)
	{
		app_mem_free(p_aadt_debug_buffer);
		p_aadt_debug_buffer = NULL;
	}
#endif
//      if(p_al_param)
//      {
//      	app_mem_free(p_al_param);
//      	p_al_param = NULL;
//      }

#ifdef VOLUME_TABLE
	if (p_volume_table)
    {
        app_mem_free(p_volume_table);
        p_volume_table = NULL;
    }
#endif

	k_sleep(K_MSEC(AADT_SLEEP_TIME));

}

void tool_aadt_free_al_buffer(void)
{
	if(p_al_param)
	{
		app_mem_free(p_al_param);
		p_al_param = NULL;
	}
}
