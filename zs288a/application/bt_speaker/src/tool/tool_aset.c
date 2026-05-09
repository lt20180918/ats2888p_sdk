//#include <misc/util.h>
//#include <misc/byteorder.h>
#include <dsp_hal.h>
#include <stdint.h>
#include <stdbool.h>

#include "tool_private.h"
#include <media_player.h>
#include <audio_policy.h>
#include <sdfs.h>
#include "audio_system.h"
#include "app_defines.h"
#include <bt_player.h>
#include <bt_manager.h>

//#define CONFIG_AUDIO_EFFECT_MUSIC_DRC (31)

#define ASET_DATA_BUFFER_LEN TOOL_RW_BUFFER_SIZE //2048
#define ASET_SLEEP_TIME 500 //ms
#define DAE_PARAM_SIZE   (1024) //(MEMBER_SIZE(btmusic_effect_param_t,dae_para_info_array))

typedef struct {
    u8_t param[DAE_PARAM_SIZE];
    u8_t set;
} al_param_t;

static al_param_t *p_al_param = NULL;

extern void bt_manager_register_tws_sync_vol_callback(void (*callback)(uint32_t sync_type, uint32_t media_type, uint32_t vol));
extern void bt_manager_sync_vol_callback_restore(void);
extern void bt_manager_avrcp_sync_vol_by_key(void *dev_info);
extern int system_media_player_set_volume(u32_t media_type, u32_t volume);
extern void* audio_effect_get_param_addr(void);

extern void system_audio_volume_update_music_postprocess_da(short pa, u8_t vol);
extern void system_audio_volume_update_music_da(short da, u8_t vol);
extern void system_audio_volume_update_music_da_dot2ch(const s16_t* da0, const s16_t* da1, u8_t num);
extern void system_audio_volume_reset_music_da(void);

#ifdef CONFIG_TOOL_ASET_PRINT_DEBUG
void audio_effect_music_param_print(void *dae_addr);
#endif

static u8_t *p_aset_rw_buffer = NULL;
static u8_t *p_aset_debug_buffer = NULL;
static volume_tabel_t *p_volume_table = NULL;
static u8_t ch_mode = 1; //MULTI_CH_MODE_2_1;

u8_t* audio_effect_get_aset_param_addr(void)
{
    if (p_al_param && p_al_param->set)
        return p_al_param->param;
    else
        return NULL;
}

s32_t aset_read_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
	if(!p_aset_rw_buffer){
		SYS_LOG_ERR("NULL p_aset_rw_buffer\n");
		return -1;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -1;
	}
    if(data_len > ASET_DATA_BUFFER_LEN - 6){
		SYS_LOG_ERR("%s: data_len too long\n", __func__);
        return -1;
    }

    s32_t ret_val;
	int try_times = 0;
	int invalid_pac_num = 0;
    stub_ext_param_t ext_param;

    ext_param.opcode = cmd;
    ext_param.payload_len = 0;
    ext_param.rw_buffer = p_aset_rw_buffer;
	memset(p_aset_rw_buffer, 0, ASET_DATA_BUFFER_LEN);
	

    SYS_LOG_DBG("cmd=0x%x, len=%d", cmd, data_len);
    ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

    if (0 == ret_val)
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
	            ext_param.opcode = STUB_CMD_ASET_ACK;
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

//这个函数本身就要求PC端的ACK响应，因此一旦调用该函数，必须判断其返回值为0，否则就是BUG
s32_t aset_write_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
	if(!p_aset_rw_buffer){
		SYS_LOG_ERR("NULL p_aset_rw_buffer\n");
		return -ESRCH;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
    if(data_len > ASET_DATA_BUFFER_LEN - 6){
		SYS_LOG_ERR("data_len too long: %d\n", data_len);
        return -EIO;
    }

    s32_t ret_val;
    s32_t timeout;
    stub_ext_param_t ext_param;
	u8_t try_times = 0;

try_again:
    timeout = 0;
    ext_param.opcode = cmd;		
    ext_param.payload_len = data_len;
    ext_param.rw_buffer = p_aset_rw_buffer;
	memset(p_aset_rw_buffer, 0, ASET_DATA_BUFFER_LEN);

	if(try_times++ >= 3)
	{
		SYS_LOG_INF("cmd 0x%4x failed %d times\n", cmd, try_times-1);
		SYS_LOG_INF("no ACK received from PC TOOL\n");
		return -EIO;
	}

    memcpy(&(ext_param.rw_buffer[6]), data_buffer, data_len);

    SYS_LOG_DBG("Write aset command = 0x%x", cmd);
    ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);
    if (0 == ret_val) 
	{
        while (1) 
		{
            ext_param.payload_len = 0;
			memset(p_aset_rw_buffer, 0, data_len+6);
            SYS_LOG_DBG("Write aset get ack.");
            ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);
            if (0 == ret_val) 
			{
                if ((ext_param.rw_buffer[1] == 0x03) && (ext_param.rw_buffer[2] == 0xfe)) 
				{
                    SYS_LOG_DBG("Write aset got ack.");
                    break;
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
                SYS_LOG_INF("timeout++");
                if (timeout >= 3) {
                    //If it fails to receive ACK, re-sends data.
                    SYS_LOG_INF("timeout, try again.");
                    goto try_again;
                }
            }
        }
    }
	else{
		SYS_LOG_ERR("cmd: %d write failed\n", cmd);
		goto try_again;
	}
    return 0;
}

/*#todo 待修改cur_app类型*/
static void write_application_properties(int cur_app)
{
    int ret_val = 0;

    application_properties_t application_properties = { 0 };

    SYS_LOG_INF("current app: %d\n", cur_app);

    if (BTPLAYER_MODE_LINE_IN == cur_app)
    {
        application_properties.aux_mode = AUX_MODE;
    }
    else
    {
        application_properties.aux_mode = UNAUX_MODE;
    }

    ret_val = aset_write_data(STUB_CMD_ASET_WRITE_APPLICATION_PROPERTIES,\
                                  &application_properties, sizeof(application_properties_t));
    if (ret_val)
    {
        SYS_LOG_ERR("STUB_CMD_ASET_WRITE_STATUS\n");
    }
}

static void config_pc_view(aset_interface_config_t *pCfg)
{
    const char *fw_version = "288A100";

    memset(pCfg, 0, sizeof(aset_interface_config_t));


    //Common config
    pCfg->bVBass_v_4_0 = 0;
    pCfg->bMS_v_1_0 = 1;
    pCfg->bDEQ_v_3_0 = 1;
    pCfg->bNR_v_1_0 = 1;

    pCfg->bEQ_v_1_6 = 1;
    pCfg->bUD_v_2_0 = 1;
    pCfg->bVolumeTable_v_3_0 = 1;
    pCfg->bWF_v_1_0 = 1;

    pCfg->bSurround_v_3_0 = 1;
    pCfg->bComPressor_v_4_0 = 1;
    pCfg->bVE_v_1_0 = 0;
    
//  if (CONFIG_AUDIO_EFFECT_MUSIC_DRC == 31)
//  {
//      pCfg->bMDRC_v_4_0 = 1;
//  }
//  else
//  {
//      pCfg->bMDRC_v_3_0 = 1;
//  }
    
    pCfg->bVBass_v_5_0 = 1;
    pCfg->bMDRC_v_4_1 = 1;
    pCfg->bMonoEh_v_1_0 = 1;

    if ((ch_mode != 0)) {
	    pCfg->bSW_v_4_0 = 1;
	    //pCfg->bCPS_v_1_0 = 1;
    }
    strncpy(pCfg->szVerInfo, fw_version, sizeof(pCfg->szVerInfo));
}

static s32_t aset_write_case_info(int cur_app)
{
    aset_case_info_t *aset_case_info = app_mem_malloc(sizeof(aset_case_info_t));

    if (aset_case_info == NULL)
    {
        return -1;
    }
    memset(aset_case_info, 0x00, sizeof(aset_case_info_t));
    aset_case_info->peq_point_num = 32;//audio_policy_get_output_support_multi_track(AUDIO_STREAM_KARAOKE) ? 32 : 20;
    aset_case_info->b_Max_Volumel = MAX_AUDIO_VOL_LEVEL;
    aset_case_info->bMultiChannelMode = ch_mode;

    config_pc_view(&aset_case_info->stInterface);

    if (BTPLAYER_MODE_LINE_IN == cur_app)
    {
        aset_case_info->aux_mode = AUX_MODE;
    }
    else
    {
        aset_case_info->aux_mode = UNAUX_MODE;
    }


    aset_case_info->bSupRett = 1;

    if (aset_write_data(STUB_CMD_ASET_WRITE_STATUS, aset_case_info, sizeof(aset_case_info_t)))
    {
        SYS_LOG_ERR("STUB_CMD_ASET_WRITE_STATUS\n");
        return -EIO;
    }

    app_mem_free(aset_case_info);

    return 0;
}

//从PC工具读取音量值并设置给media
static s32_t aset_volume_deal(int cur_app)
{
    int ret;
    int volume;

    ret = aset_read_data(STUB_CMD_ASET_READ_VOLUME, &volume, sizeof(volume));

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

static int aset_get_volume_table_status(void)
{
    int32_t status = -1;
    int ret = -1;
    ret = aset_read_data(STUB_CMD_ASET_READ_VOLUME_TABLE_STATUS, &status, 4);
    if (ret)
    {
        SYS_LOG_INF("read STUB_CMD_ASET_READ_VOLUME_TABLE_STATUS failed\n");
    }
    return status;
}

/*#todo 待修改cur_app类型*/
static int aset_volume_table_deal(int cur_app)
{
    s32_t ret;

    if (CONFIG_AUDIO_MULTI_CHANNEL_MODE != MULTI_CH_MODE_1_1)
    {
	ret = aset_read_data(STUB_CMD_ASET_READ_VOLUME_TABLE_DATA, p_volume_table, sizeof(volume_tabel_t));
	if (0 == ret)
	{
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
    
		    ret = aset_read_data(STUB_CMD_ASET_READ_VOLUME_TABLE_DATA_DOT2CH, p_vt0, sizeof(volume_tabel_dot2ch_t));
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
    if (CONFIG_AUDIO_MULTI_CHANNEL_MODE == MULTI_CH_MODE_1_1)
    {
        VOLUME_TABLE_011 *p_al = app_mem_malloc(sizeof(VOLUME_TABLE_011));
        if (p_al == NULL)
        {
            SYS_LOG_INF("Failed to malloc vt.");
            return -1;
        }
        ret = aset_read_data(STUB_CMD_ASET_READ_VOLUME_TABLE_0_11, p_al,
                             sizeof(VOLUME_TABLE_011));
        if (0 == ret)
        {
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
    aset_volume_deal(cur_app);

    return 0;
}


static s32_t aset_main_switch_deal(void)
{
    int ret = 0;
    int main_switch = 0;
    media_player_t *dump_player = media_player_get_current_dumpable_player();

    if (dump_player)
    {
        ret = aset_read_data(STUB_CMD_ASET_READ_MAIN_SWITCH, &main_switch, sizeof(main_switch));
        SYS_LOG_INF("main switch=%d", main_switch);
        if (!ret)
        {
            if (main_switch)
            {
                media_player_set_effect_enable(dump_player, true);
            }
            else
            {
                media_player_set_effect_enable(dump_player, false);
            }
        }
        else
        {
            SYS_LOG_INF("read STUB_CMD_ASET_READ_MAIN_SWITCH failed\n");
        }
    }
    else
    {
        ret = -1;
    }

    return ret;
}

//从PC工具读取DAE并设置给media
static s32_t aset_dae_deal(void)
{
    int ret_val = 0;

    media_player_t *dump_player = media_player_get_current_dumpable_player();

    if (!dump_player)
    {
        return -1;
    }

    ret_val = aset_read_data(STUB_CMD_ASET_READ_DAE_PARAM, p_aset_debug_buffer, DAE_PARAM_SIZE);
    if (!ret_val)
    {
#ifdef CONFIG_TOOL_ASET_PRINT_DEBUG
        audio_effect_music_param_print(p_aset_debug_buffer);
#endif

        memcpy(p_al_param->param, p_aset_debug_buffer, DAE_PARAM_SIZE);
        p_al_param->set = 1;
        SYS_LOG_INF("update para");
        media_player_update_effect_param(dump_player, p_al_param->param, 0);
    }

    //aset_write_data(STUB_CMD_ASET_WRITE_DAE_PARAM, p_aset_debug_buffer, param_size);
    return ret_val;
}

static s32_t aset_upload_file(void)
{
    int ret;
    char *name;
    ASET_FILES *file;
    void *data;
    int len;
    u8_t *buff;
    u8_t endfile[6] = { 0xFF, 0, 0, 0, 0, 0 };

    ASET_FILES files[7] = { { eExf_File, .aux = 1, "aux_16.efx" },
        { eExf_File, .aux = 0, "music_16.efx" },
        { eMusic_File, .mt = eMusic_Pa, "music_pa.bin" },
        { eMusic_File, .mt = eMusic_Da, "music_da.bin" },
        { eMusic_File, .mt = eMusic_Eda, "musiceda.bin" },
        { eMusic_File, .mt = eMusic_1_1, "music1_1.bin" },
        { eNo_File, .reserved = 0, NULL } };

    file = &files[0];
    name = file->name;
    while (name != NULL)
    {
        SYS_LOG_INF("%s", name);
        ret = sd_fmap(name, &data, &len);
        if (ret != 0)
        {
            SYS_LOG_WRN("Can not load file %s\n", name);
        }

        buff = (u8_t *)app_mem_malloc(len + 6);
        if (buff == NULL)
        {
            SYS_LOG_ERR("Not enough memory.");
            break;
        }
        buff[0] = file->t;
        if (file->t == eExf_File)
        {
            buff[1] = file->aux;
            buff[2] = 16;
            buff[3] = 0;
            buff[4] = len & 0xFF;
            buff[5] = (len >> 8) & 0xFF;
        }
        else if (file->t == eMusic_File)
        {
            buff[1] = file->mt;
            buff[2] = 0;
            buff[3] = 0;
            buff[4] = len & 0xFF;
            buff[5] = (len >> 8) & 0xFF;
        }
        else
        {
            SYS_LOG_ERR("Wrong file type.");
            app_mem_free(buff);
            break;
        }
        memcpy(buff + 6, data, len);
        if (aset_write_data(STUB_CMD_ASET_UPLOAD_FILES, buff, len + 6))
        {
            SYS_LOG_ERR("STUB_CMD_ASET_UPLOAD_FILES failed\n");
            return -EIO;
        }
        app_mem_free(buff);

        file++;
        name = file->name;
    }

    SYS_LOG_INF("End of file.");
    if (aset_write_data(STUB_CMD_ASET_UPLOAD_FILES, endfile, 6))
    {
        SYS_LOG_ERR("STUB_CMD_ASET_UPLOAD_FILES failed\n");
        return -EIO;
    }

    return 0;
}

s32_t aset_cmd_deal(aset_status_t *aset_status, int cur_app)
{
    if (aset_status->upload_case_info == true)
    {
        aset_write_case_info(cur_app);
    }

    if (aset_status->state == 1)
    {
        if (aset_status->volume_changed == true)
        {
            SYS_LOG_INF("vol changed.");
            aset_volume_deal(cur_app);
        }

        if (aset_status->main_switch_changed == true)
        {
            SYS_LOG_INF("main switch changed.");
            aset_main_switch_deal();
        }

        if (aset_status->dae_changed == true)
        {
            SYS_LOG_INF("Dae changed.");
            aset_dae_deal();
        }

        if (aset_status->upload_file == true)
        {
            SYS_LOG_INF("upload file.");
            aset_upload_file();
        }
    }

    return 0;
}

s32_t aset_set_dae_init(int cur_app)
{
    aset_status_t aset_status = { 0 };

    aset_status.state = 1;
    aset_status.volume_changed = 1;
    aset_status.dae_changed = 1;

    aset_write_case_info(cur_app);
    write_application_properties(cur_app);  //√

    aset_cmd_deal(&aset_status, cur_app);
    aset_main_switch_deal();                //√

    return 0;
}

s32_t aset_upload_dsp_info(void)
{
    system_info_t system_info;
    memset((u8_t *)&system_info, 0, sizeof(system_info_t));

    tool_get_dsp_freq_info(&system_info);

    if (aset_write_data(STUB_CMD_ASET_WRITE_SYSTEM_INFO, (void *)&system_info, sizeof(system_info_t)))
    {
        SYS_LOG_ERR("STUB_CMD_ASET_WRITE_SYSTEM_INFO failed\n");
        return -EIO;
    }
    return 0;
}

void tool_aset_loop(void)
{
    aset_status_t aset_status;
    media_player_t *dump_player;
    btplayer_mode_e cur_app = BTPLAYER_MODE_NONE;
    btplayer_mode_e new_app = BTPLAYER_MODE_NONE;
    int ret_val = 0;
    u8_t err_cnt = 0;
    bool ae_addr_configured = false;
    
    if ((CONFIG_AUDIO_MULTI_CHANNEL_MODE == MULTI_CH_MODE_2_0) || (CONFIG_AUDIO_MULTI_CHANNEL_MODE == MULTI_CH_MODE_1_0)) {
        ch_mode = 0;
    } else if (CONFIG_AUDIO_MULTI_CHANNEL_MODE == MULTI_CH_MODE_2_1) {
        ch_mode = 1;
    } else if (CONFIG_AUDIO_MULTI_CHANNEL_MODE == MULTI_CH_MODE_1_1) {
        ch_mode = 4;
        //ch_mode = 1; //1.1 use 2.1 effect params
    }

    if (!p_al_param)
    {
        p_al_param = app_mem_malloc(sizeof(al_param_t));
        if (p_al_param == NULL)
        {
            printk("p_al_param malloc failed \n");
            goto exit;
        }
    }

    if (!p_aset_rw_buffer)
    {
        //p_aset_rw_buffer = app_mem_malloc(ASET_DATA_BUFFER_LEN);
        p_aset_rw_buffer = p_tool_rw_buffer;
        if (p_aset_rw_buffer == NULL)
        {
            SYS_LOG_ERR("p_aset_rw_buffer malloc failed\n");
            goto exit;
        }
		memset(p_aset_rw_buffer, 0, ASET_DATA_BUFFER_LEN);
    }

    if (!p_aset_debug_buffer)
    {
        p_aset_debug_buffer = app_mem_malloc(1024);
        if (p_aset_debug_buffer == NULL)
        {
            SYS_LOG_ERR("p_aset_debug_buffer malloc failed\n");
            goto exit;
        }
        memset(p_aset_debug_buffer, 0, 1024);
    }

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

    //Disable volume synchnization from Phone.
    //bt_manager_register_tws_sync_vol_callback(NULL);

	//tool_file_store_init(TYPE_ASET, p_aset_rw_buffer, ASET_DATA_BUFFER_LEN);

    int support_data = 1;
    //AE 03 dd 00 0400 01000000 xxxx(check_sum)
    SYS_LOG_INF("sending support_data\n");
	
    if(aset_write_data(STUB_CMD_ASET_WRITE_SUPPORT_RETT, &support_data, sizeof(int)))
    {
        SYS_LOG_ERR("STUB_CMD_ASET_WRITE_SUPPORT_RETT failed\n");
        return;
    }

    while (1)
    {
		int pc_type = pc_connect_probe(STUB_PC_TOOL_ASET_EQ_MODE);
        if (pc_type != STUB_PC_TOOL_ASET_EQ_MODE)
        {
            SYS_LOG_ERR("exit ,pc type error %d\n", pc_type);
            break;
        }

        int aset_exit = 0;
        //AE 03 ee 00 0000 xxxx(check_sum)
        SYS_LOG_INF("try read PC TOOL_STATUS\n");
        ret_val = aset_read_data(STUB_CMD_ASET_READ_TOOL_STATUS, &aset_exit, sizeof(aset_exit));
        if (ret_val){
            SYS_LOG_ERR("aset read TOOL STATUS failed\n");
            continue;
        }
        SYS_LOG_INF("READ TOOL_STATUS: %d\n", aset_exit);
        if (aset_exit == 1){
            printk("aset_exit %d\n", aset_exit);
            break;
        }

		tool_file_store_process();	/*文件保存*/

        SYS_LOG_INF("aset_upload_dsp_info\n");
        if (aset_upload_dsp_info()){
            SYS_LOG_INF("aset_upload_dsp_info failed\n");
        }

        //check if app is changed.
        new_app = btplayer_get_mode();
        if (BTPLAYER_MODE_NONE == new_app){
            k_sleep(K_MSEC(ASET_SLEEP_TIME));
            continue;
        }

        if (new_app != cur_app)
        {
            SYS_LOG_INF("App changed.");
            cur_app = new_app;
            aset_set_dae_init(cur_app); 
            ae_addr_configured = false;
        }

        // It can get the dumpable player only when an audio stream is in processing.
        dump_player = media_player_get_current_dumpable_player();
        if (!dump_player || BTPLAYER_MODE_BR_CALL == cur_app)
        {
            ae_addr_configured = false;

            //memset(&dsp_info, 0, sizeof(dsp_info_t));

            // Read status to keep aset connecting.
            aset_read_data(STUB_CMD_ASET_READ_STATUS, &aset_status, sizeof(aset_status));
            k_sleep(K_MSEC(ASET_SLEEP_TIME));
            continue;
        }
        else if (!ae_addr_configured)
        {
            /*仅当没配置ae addr(ae_addr_configured == false)时才执行配置流程*/
            SYS_LOG_INF("To set ae Addr. 0x%p", p_al_param->param);
            ret_val = media_player_set_effect_addr(dump_player, p_al_param->param);
            if (ret_val)
            {
                SYS_LOG_ERR("set ae addr failed\n");
                continue;
            }
            else
            {
                /* update user dae again, as it's updated in
                "media_service_open->music_effect_open->music_effect_updata_param_by_volume"
                when pause/play the player.
                */
                aset_volume_table_deal(cur_app);
                aset_dae_deal();
                ae_addr_configured = true;
            }
        }

        ret_val = aset_read_data(STUB_CMD_ASET_READ_STATUS, &aset_status, sizeof(aset_status));
        if (!ret_val)
        {
            err_cnt = 0;
            aset_cmd_deal(&aset_status, cur_app);   /*命令处理*/
        }
        else if (++err_cnt > 5)
        {
            break;
        }

        ret_val = aset_get_volume_table_status();
        if (ret_val == 1)
        {
            aset_volume_table_deal(cur_app);
        }

        k_sleep(K_MSEC(ASET_SLEEP_TIME));

    }

exit:
    dump_player = media_player_get_current_dumpable_player();
    if (dump_player)
    {
        //media_player_set_effect_addr(dump_player, NULL);
    }

	tool_file_store_deinit(TYPE_ASET);
	
//  if (p_al_param)
//  {
//      app_mem_free(p_al_param);
//      p_al_param = NULL;
//  }

    if (p_aset_rw_buffer)
    {
        //app_mem_free(p_aset_rw_buffer);
        p_aset_rw_buffer = NULL;
    }

    if (p_aset_debug_buffer)
    {
        app_mem_free(p_aset_debug_buffer);
        p_aset_debug_buffer = NULL;
    }

    if (p_volume_table)
    {
        app_mem_free(p_volume_table);
        p_volume_table = NULL;
    }

    k_sleep(K_MSEC(ASET_SLEEP_TIME));

    //bt_manager_sync_vol_callback_restore();
}

void tool_aset_free_al_buffer(void)
{
    if (p_al_param)
    {
        app_mem_free(p_al_param);
        p_al_param = NULL;
    }
}
