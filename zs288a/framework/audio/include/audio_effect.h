/********************************************************************************
 *                            USDK(ZS283A)
 *                            Module: SYSTEM
 *                 Copyright(c) 2003-2017 Actions Semiconductor,
 *                            All Rights Reserved.
 *
 * History:
 *      <author>      <time>                      <version >          <desc>
 *      wuyufan   2019-5-20-下午2:45:40             1.0             build this file
 ********************************************************************************/
/*!
 * \file     audio_effect.h
 * \brief
 * \author
 * \version  1.0
 * \date  2019-5-20-下午2:45:40
 *******************************************************************************/

#ifndef AUDIO_EFFECT_H_
#define AUDIO_EFFECT_H_


#define AUDIO_EFFECT_AREA_SIZE  (32*1024)


#define BTCALL_EFFECT_PARA_LEN  81

#include <dsp_hal.h>

typedef enum{
        AADT_DAE,
        AADT_MSE,
        AADT_CH,
        AADT_MIC,
        AADT_AUX,
}audio_aadt_id;

//static const char *mic_effec_name[] = {"karaok", "mic","shift"};
typedef enum{
	MIC_EFFECT_KARAOK,
	MIC_EFFECT_MIC,
	MIC_EFFECT_SHIFT,
}audio_mic_effect_type;

typedef enum
{
	L_R_NORMAL_MODE = 0,
	L_R_SWITCH_MODE = 1,
	L_R_MIX_MODE = 2,
	L_ONLY_MODE = 3,
	R_ONLY_MODE = 4,
	L_INV_MODE = 0x0100,
	R_INV_MODE = 0x0200,
}audio_effect_output_mode_e;

typedef enum{
    MEDIA_EFFECT_TYPE_NULL = 0,
    MEDIA_EFFECT_TYPE_BTSPEECH,
    MEDIA_EFFECT_TYPE_MUSIC,
}media_effect_type_e;

typedef enum{
    MEDIA_EFFECT_SUB_TYPE_MUSIC = 0,
    MEDIA_EFFECT_SUB_TYPE_LINEIN,
}media_effect_sub_type_e;

typedef enum
{
	MEDIA_EFFECT_UPDATE_BY_INIT,
	MEDIA_EFFECT_UPDATE_BY_VOLUME,
	MEDIA_EFFECT_UPDATE_BY_SCENE,
}media_effect_update_type_e;

typedef struct
{
    /** point to the param data*/
    void *ptr;
    /** size of parama*/
    int size;
} media_effect_param_t;

typedef struct
{
    uint8_t stream_id;
    uint8_t effect_type;
    uint8_t effect_sub_type;
    uint8_t volume_level;
    uint8_t output_sr;
    uint8_t channel_num;
    uint16_t output_mode;
    uint8_t effect_state;
}effect_init_param_t;

typedef struct
{
	unsigned int  type;
	unsigned int  version;
	void* (*open)(effect_init_param_t *init_param);
	int (*close)(void *effect_handle);
	int (*enable)(void *effect_handle);
	int (*disable)(void *effect_handle);
	int (*ext_config)(void *effect_handle, int ext_type, void *param, int param_len);
	int (*debug)(void *pdata);
}effect_info_t;

/* dae switch config user param */
struct dae_switch_config {
	short fade_enable;//default: 0, disable; 1, enable;
	short fade_out_ms;//default:200		0~200
	short mute_ms;//default:30			0~200
	short fade_in_ms;//default:100		0~200
};


typedef struct
{
  short  pcm_mode;   //0:上传pcm, 1:不上传；2:清0
  short  hfp_connect_mod;// 0 没接通   1 接通
  short  Change_flag;   //音效change标志
  short  mic_channel;       //   0: 左声道，   1： 右声道。
  short  speak_volume;     //0-31级软音量
  short  asrc_out;
  short  reserve[16];
#if (1 == CONFIG_DSP_HFP_VERSION)
    //HFP block (TFLV_HEAD + Value)
    u8_t sv_para[4 + 0x258 + 8];
#else
    /** dsp used 81 * 4 byts , last 4 bytes save short max_analog_volume and  short ain_volume*/
    int sv_para[84];
#endif
}effect_param_t;

typedef struct{
    /******0***dae config reg *******************/
    short pp_enable;                //后处理使能位,0,disable, 1,enable
    short pp_reset;             //后处理复位, 0:不做任何事情，1,复位，dsp复位完会清零，预留
    short pp_change_flag;           //后处理参数变更，预留
    short pp_status;                //后处理状态，预留
    short pp_pa_volume;            //bit 15 for volume change, bit 0-14 PA volume level
    short pp_subwoofer_volume;     //subwoofer da volume
    int   pp_da_volume;

    /******1***dae inpput pcm config reg *******************/
    int   pp_input_sample_rate;            //采样率，输入声音的采样率
    short pp_input_channels;               //通道数，目前都是按双通道处理，就是2
    short pp_input_bit_depth;              //位宽，目前是16bit，预留
    short pp_input_channel_layout;         //通道组织方式，比方说左右交织（目前），还是左一块，右一块，预留
    short pp_input_block_size;             //帧长，目前为可变长度，预留
    short pp_input_config_reserve[2];      //预留做功能升级使用

    /*****2****dae output pcm config reg *******************/
    int   pp_output_sample_rate;            //采样率，预留
    short pp_output_channels;               //通道数，目前都是按双通道处理，预留
    short pp_output_bit_depth;              //位宽，目前是16bit，预留
    short pp_output_channel_layout;         //通道组织方式，比方说左右交织（目前），还是左一块，右一块，预留
    short pp_output_block_size;             //帧长，目前为可变长度
    short pp_output_mode_config;            //输出配置，预留
    short pp_output_config_reserve[1];      //预留做功能升级使用;

    /****3*****dae post process before(such as ennergy caculation,TimeDomainEnergy) config reg *******************/
    short tde_enable;      //预留
    short tde_version;     //预留
    short tde_mean;         //mean,
    short tde_max;          //pcm abs max value
    short tde_reserve[4];   //预留

    /**************freq spetrum display*********************/
    short fsd__enable;
    short fsd__version;
    short duration_ms;                  //统计时长，单位ms
    short num_band;                     //频段数,算法内部最多支持10段
    short f_c[12];                      //带通中心频率
    short energys[12];                  //计算出来的频段能量，供方案端读!!!

    /**************Multi-freq band energy*********************/
    short mfbe_enable;
    short mfbe_version;
    short num_freq_point;               //频点数,算法内部最多支持12点
    short mfbe_Reserve0;
    short freq_point[16];               //default:0 各频点数组，单位Hz
    short freq_point_mag[8];            //每个频点只占用一个byte，计算出来的频点能量, [0, 157], 取负值代表能量的db值, 值越大，能量越大, 0代表最大值，-157代表最小值

    /****4****dae post process end(such as fade in/out and mute) config reg *******************/
    short pp_end_version;
    short fade_in_flag;                 //淡入标志位，置1表示下一帧开始淡入
    short fade_in_time_ms;              //淡入长度，[50 100 200 300 400 500]ms
    short fade_out_flag;                //淡出标志位，置1表示下一帧开始淡出
    short fade_out_time_ms;             //淡出长度，[50 100 200 300 400 500]ms
    short mute_flag;                    //静音标志位，置1表示下一帧开始静音
    short mute_time_ms;                 //静音长度，长度没有限制，单位ms
    short pp_end_reserve[1];   //预留

    /****5* resever such as debug info ****/
    //Pre-cut模块后，有一个交叉混音的模块，即Lout = Lin * a + Rin * b, Rout=Lin * c + Rin * d, 其中a,b,c,d为-1~1之间的系数，为简单起见，可以a=d，b=c
    short pp_ext_mode; //0 for disable, 1 for cross mix, others TBD
    short cross_mix_a; //[-1,1),0.15 signed format, 32767 for 0.999.., -32768 for -1.0
    short cross_mix_b; //[-1,1),0.15 signed format, 32767 for 0.999.., -32768 for -1.0
    short cross_mix_c; //[-1,1),0.15 signed format, 32767 for 0.999.., -32768 for -1.0
    short cross_mix_d; //[-1,1),0.15 signed format, 32767 for 0.999.., -32768 for -1.0
    short PostProcess_ext_reserve[3];

    /**********dae module infomation from tools or bin file *******************/
    short dae_enable;                   //1:enable, 0:disable for bypass
    short dae_reset;                    //1:need reset, 0: no need reset or finish reset
    short dae_change_flag;              //1: has been changed, 0: not changed
    short dae_para_info_len;            //len of dae para info, unit:byte
    void  *dae_para_info_addr_mcu;      //address for dae para info at mcu side
    void  *dae_para_info_addr_dsp;      //address for dae para info at mcu side
    short dae_IP_vendor;                //indicate dae ip vendor, 0 for acts, 1,....
    short dae_x_p1_xx_vol;              //default:0 step: 0.1db
    short dae_x_xx_p1_vol;              //default:0 step: 0.1db

    short dae_config_info_reserve[3];   //reserve
    void  *dae_switch_conf_info_addr_dsp;

	unsigned int adt_msg_buffer_addr_mcu; 
	unsigned int adt_msg_buffer_addr_dsp;     
	unsigned int adt_msg_buffer_size;   
	unsigned int adt_msg_buffer_info_len;  
    //short dae_para_info_array[512];    //0x60400
}btmusic_effect_param_t;

typedef struct {
	short enable;
    short reserved0;
    short change_flag;
    short reserved1;
    short left_ratio; //0~10, default: 10
    short right_ratio; //0~10, default: 10
    short low_ratio; //0~10, default: 0
    short high_ratio; //0~10, default: 0
}vr_param_t;

typedef struct {
	/******0***mse config reg *******************/
	short kk_enable;                //default:1; 1:enable, 0:disable for bypass
	short kk_reset;                 //default:0; 1:need reset, 0: no need to reset or finish reset
	short kk_change_flag;           //default:0; 1:has been changed, 0: not changed, change flag for param exclude mse_para_info_array
	short kk_status;                //reserve
	short kk_volume_0;				//reserve
	short kk_volume_1;				//reserve
	short kk_volume_2;				//reserve

	/******1***mse inpput pcm config reg *******************/
	int   kk_input_sample_rate;            //input sample rate, unit: Hz
	short kk_input_mic_ratio;               //reserve, mic ratio
	short kk_input_music_ratio;              //reserve, music ratio
	short kk_input_reserve3;         //reserve
	short kk_input_reserve4;             //reserve
	short kk_input_config_reserve[2];      //reserve

	/*****2****mse output pcm config reg *******************/
	int   kk_output_sample_rate;            //reserve
	short kk_output_reserve1;               //reserve
	short kk_output_reserve2;              //reserve
	short kk_output_reserve3;				//reserve
	short kk_output_reserve4;             //reserve
	short kk_output_reserve5;            //reserve
	short kk_output_config_reserve[1];      ///reserve

	/****3*****mse vr config reg *******************/
	short vr_enable;       //reserve
	short mic_insert;      //reserve
	int endout_energy;         //mean valude,
    vr_param_t vr_params;

	/**************mse fsd config reg *********************/
	short fsd_reserve1[24];		//reserve

	/**************mse mfbe config reg *********************/
	short mfbe_reserve1;		//reserve
	short mfbe_reserve2;		//reserve
	short mfbe_reserve3;   //reserve
	short mfbe_reserve4;	//reserve
	short mfbe_reserve5[16];   //reserve
	short mfbe_reserve6[8];//reserve

	/****4****mse post process end(such as fade in/out and mute) config reg *******************/
	short kk_end_version;
	short fade_in_flag;                 //default:0
	short fade_in_time_ms;              //default:100
	short fade_out_flag;                //default:0
	short fade_out_time_ms;             //default:100
	short mute_flag;                    //default:0
	short mute_time_ms;                 //default:100
	short kk_end_reserve[1];            //reserve

	/****5* resever such as debug info ****/
	int mic_energy;

    //mix2: mic and guitar, mic primary
	short guitar_mixer_primary_ratio;
	short guitar_mixer_secondary_ratio;
    //mix1: mic and bgmusic, mic primary
	short mic_mixer_primary_ratio;
	short mic_mixer_secondary_ratio;
    //mix3: mic and music for recorder, mic primary
	short record_mixer_primary_ratio;
	short record_mixer_secondary_ratio;
    //mix4: bgmusic and uac live down, bgmusic primary
	short uac_download_mixer_primary_ratio;
	short uac_download_mixer_secondary_ratio;
    //mix5: mic and bgmusic, mic primary
	short uac_upload_mixer_primary_ratio;
	short uac_upload_mixer_secondary_ratio;
    //mix6: bgmusic and uac live down for recorder, bgmusic primary
	short record_uac_mixer_primary_ratio;
	short record_uac_mixer_secondary_ratio;
    //mix7: mic and music for monitor, mic primary
	short monitor_mixer_primary_ratio;
	short monitor_mixer_secondary_ratio;

	/********** mse para info *******************/
	short mse_enable;                   //default:1; 1:enable, 0:disable for bypass
	short mse_reset;                    //default:0; 1:need reset, 0: no need to reset or finish reset
	short mse_change_flag;              //1: has been changed, 0: not changed, change flag for mse_para_info_array
	short mse_para_info_len;            //actual length of effect parameters data, unit:byte
	void  *mse_para_info_addr_mcu;      //reserve
	void  *mse_para_info_addr_dsp;      //reserve

	unsigned int adt_msg_buffer_addr_mcu; 
	unsigned int adt_msg_buffer_addr_dsp;     
	unsigned int adt_msg_buffer_size;   
	unsigned int adt_msg_buffer_info_len;   
	//short mse_para_info_array[512];
}karaoke_effect_param_t;

typedef struct {
	/******0***gse config reg *******************/
	short kk_enable;                    ///< default:1; 1:enable, 0:disable for bypass
	short kk_reset;                     ///< default:0; 1:need reset, 0: no need to reset or finish reset
	short kk_change_flag;               ///< default:0; 1:has been changed, 0: not changed, change flag for param exclude gse_para_info_array
	short kk_status;                    ///< reserve
	short kk_volume_0;            	    ///< reserve
	short kk_volume_1;            	    ///< reserve
	short kk_volume_2;            	    ///< reserve

	/******1***gse inpput pcm config reg *******************/
	int   kk_input_sample_rate;          ///< input sample rate, unit: Hz
	short kk_input_reserve1;             ///< reserve, mic ratio
	short kk_input_reserve2;             ///< reserve, music ratio
	short kk_input_reserve3;             ///< reserve
	short kk_input_reserve4;             ///< reserve
	short kk_input_config_reserve[2];    ///< reserve

	/*****2****gse output pcm config reg *******************/
	int   kk_output_sample_rate;          ///< reserve
	short kk_output_reserve1;             ///< reserve
	short kk_output_reserve2;             ///< reserve
	short kk_output_reserve3;         	  ///< reserve
	short kk_output_reserve4;             ///< reserve
	short kk_output_reserve5;             ///< reserve
	short kk_output_config_reserve[1];    ///< reserve

	/****3*****gse tde config reg *******************/
	short tde_reserve1;                   ///< reserve
	short tde_reserve2;                   ///< reserve
	short tde_reserve3;                   ///< mean valude,
	short tde_reserve4;                   ///< max value
	short tde_reserve[4];                 ///< reserve

	/**************gse fsd config reg *********************/
	short fsd_reserve1;		              ///< reserve
	short fsd_reserve2;		              ///< reserve
	short fsd_reserve3;                   ///< reserve
	short fsd_reserve4;                   ///< reserve
	short fsd_reserve5[12];               ///< reserve
	short fsd_reserve6[12];               ///< reserve

	/**************gse mfbe config reg *********************/
	short mfbe_reserve1; 		          ///< reserve
	short mfbe_reserve2;		          ///< reserve
	short mfbe_reserve3;                  ///< reserve
	short mfbe_reserve4;	              ///< reserve
	short mfbe_reserve5[16];              ///< reserve
	short mfbe_reserve6[8];               ///< reserve

	/****4****gse post process end(such as fade in/out and mute) config reg *******************/
	short kk_end_version;
	short fade_in_flag;                    ///< default:0
	short fade_in_time_ms;                 ///< default:100
	short fade_out_flag;                   ///< default:0
	short fade_out_time_ms;                ///< default:100
	short mute_flag;                       ///< default:0
	short mute_time_ms;                    ///< default:100
	short kk_end_reserve[1];               ///< reserve

    /****5* resever such as debug info ****/
    int fc_h;                  ///< Cut-off frequency of the high-pass filter
	int fc_l;                  ///< Cut-off frequency of the low-pass filter
	short fc_change_flag;
	short fc_enable;
    short ext_reserve[10];                  ///< reserve

	/********** gse para info *******************/
	short gse_enable;                      ///< default:1; 1:enable, 0:disable for bypass
	short gse_reset;                       ///< default:0; 1:need reset, 0: no need to reset or finish reset
	short gse_change_flag;                 ///< 1: has been changed, 0: not changed, change flag for gse_para_info_array
	short gse_para_info_len;               ///< actual length of effect parameters data, unit:byte
	void  *gse_para_info_addr_mcu;         ///< reserve
	void  *gse_para_info_addr_dsp;         ///< reserve
	short gse_reserve1;                    ///< reserve
	short gse_config_info_reserve[7];      ///< reserve

	//short gse_para_info_array[512];
}guitar_effect_param_t;

typedef struct{
    int fc_h;                  ///< Cut-off frequency of the high-pass filter
    int fc_l;                  ///< Cut-off frequency of the low-pass filter
    short enable;
    short reserve1;
    int reserve2;
}freq_cut_param_t;


struct eq_band_setting
{
    /*center frequency, step 1Hz, 1000 for 1000Hz, 20~18000*/
    short cutoff;
    /*q value, step 0.01, 70 for 0.70, 0.30~3.0*/
    short q;
    /*gain, step 0.1 db, 60 for 6.0db*/
    short gain;
    /*filter type, 1 for peak filter*/
    short type;
};

typedef struct
{
    short version;              ///<  default: 0, reserve
    short band1_gain;           ///<  default: 0, suggest 0 ~ 120, user gain for band1, step 0.1db, 6 for 6.0db
    //short band2_gain;           ///<  default: 0, suggest 0 ~ 120, user gain for band2, step 0.1db, 6 for 6.0db
    //short band3_gain;           ///<  default: 0, suggest 0 ~ 120, user gain for band3, step 0.1db, 6 for 6.0db
}user_deq_para_t;

enum
{
	EQ_TYPE_NULL,
	EQ_TYPE_SPEAKER,
	EQ_TYPE_POST,
	EQ_TYPE_SUBWOOFER,
	EQ_TYPE_USEREQ,
};


typedef struct
{
	/*中心频点（或者高通滤波器的截止频率），单位Hz*/
	short cutoff;
	/*Q值，单位0.1，推荐范围是3到30*/
	short q;
	/*增益，单位0.1db，推荐范围是-240到+120*/
	short gain;
	/*滤波器类型：0是无效，1是peakding，2是highpass,3是low pass, 4是lowshelf, 5是highshelf, 其它值为reserve*/
	short type;
}mic_eq_band_t;

typedef enum
{
	MIC_EQ_TYPE_DISABLE,
	MIC_EQ_TYPE_PEAK,
	MIC_EQ_TYPE_HIGHPASS,
	MIC_EQ_TYPE_LOWPASS,
	MIC_EQ_TYPE_LOWSHELF,
	MIC_EQ_TYPE_HIGHSHELF,
	MIC_EQ_TYPE_MAX,
} mic_eq_type_e;

typedef enum
{
	MIC_EQ_POSITION_DISABLE,
	MIC_EQ_POSITION_BYPASS,
	MIC_EQ_POSITION_REVERB,
	MIC_EQ_POSITION_MIC_OUT,
	MIC_EQ_POSITION_ECHO,
	MIC_EQ_POSITION_MAX,
} mic_eq_position_e;


typedef struct
{
	mic_eq_position_e position;
	mic_eq_band_t eq;
}mic_eq_info_t;


typedef enum
{
	MIC_EQ_NAME_BASS,
	MIC_EQ_NAME_TREBLE,
	MIC_EQ_NAME_MAX,
} mic_eq_name_e;

typedef struct
{
	uint8_t num;
	short gain;
}eq_param_t;

typedef enum{
	EQ_MODE_DEFAULT = 0,
	EQ_MODE_FLAT,
	EQ_MODE_CHILL,
	EQ_MODE_VOICE,
	EQ_MODE_MAX_FIXED_NUM,
	EQ_MODE_CUSTOM = EQ_MODE_MAX_FIXED_NUM,
}eq_mode_e;

typedef enum{
	EQ_BASS_MODE_ON,
	EQ_BASS_MODE_OFF,
}eq_bass_mode_e;

typedef struct
{
	uint8_t eq_mode;
	uint8_t eq_bass_mode;
	eq_param_t param[3];
}eq_info_t;

void *audio_policy_get_dae_switch_config(void);

typedef struct {
	short mixer_position;
	short m_percent;
	short s_percent;
} mixer_param_t;

typedef enum {
	MSE_REVERB_WET_RATIO,
	MSE_REVERB_LOW_FRE_TIME,
	MSE_REVERB_MID_FRE_TIME,
	MSE_REVERB_HIGH_FRE_TIME,
	MSE_ECHO_DELAY_TIME,
	MSE_ECHO_GAIN,
	MSE_REVERB_DRY_GAIN,
	MSE_MIC_OUT_GAIN,
	MSE_MIC_IN_GAIN,
	MSE_MODFIY_TONE_COEF,
	MSE_ECHO_DECAY,
	MSE_PARAM_MAX,
} mse_param_e;

typedef struct
{
    s8_t flow_type;
    s8_t size;
	u16_t offset;
	s16_t min;
	s16_t max;
}mse_set_info_t;

typedef struct
{
	mse_param_e id;
	s16_t increase;
	s16_t val;
	int result;
}mse_set_param_t;

typedef struct {
	s16_t val;
	u8_t set;
}mse_user_info_t;


typedef enum {
	GSE_GUITAR_OUT_GAIN,
	GSE_GUITAR_IN_GAIN,
	GSE_EQ_GAIN1,
	GSE_EQ_GAIN2,
	GSE_PARAM_MAX,
} gse_param_e;

typedef struct
{
	u16_t offset;
	s16_t min;
	s16_t max;
}gse_set_info_t;

typedef struct
{
	gse_param_e id;
	s16_t increase;
	s16_t val;
	int result;
}gse_set_param_t;

typedef struct {
	short	module_ID; //module ID
	short	offset; //Each module needs to determine the offset of the parameters, which cannot be changed arbitrarily after being determined
	int		bytes; //parameter size
	void*	param; //only for dsp libs
	uint8_t payload[0]; //variable-length array of parameter payload
} usrparam_info_t;
#define MAX_USR_PARAM_LEN (128)

/* effect set user parameters */
typedef struct { 
	uint32_t info_size;
	uint8_t  info_buf[128]; /*max 128 bytes*/
}effect_set_user_params;

typedef enum {
	geq_peaking = 1,
	geq_highpass = 2,
	geq_lowpass = 3,
	geq_lowshelf = 4,
	geq_highshelf = 5,
}geq_filter_type;

typedef struct
{
	short cutoff;           ///<  frequency, default 70 for 70Hz,range 30~20000,step 1Hz
	short gain;             ///<  gain, default 0 for (0.0)，range -120~120 for (-12.0~12.0),step 0.1db
	short q;                ///<  q value, default 71 for (0.71)，range 30~30000 for (0.30~300.00)，step 0.01
	short type;             ///<  filter type, default 1 for geq_peaking, see geq_filter_type above
}geq_point_t;

typedef struct
{
    int band_num;                ///<  start index of the first user eq point, 1~32
    geq_point_t *eq_points_info; ///<  dsp address for user eq points array
}user_geq_para_t;

typedef struct {
	char tag[4]; //"TAG\0"
	uint32_t flow_param_size;
	uint32_t flow_node_offset;
	uint32_t flow_node_size;
	uint32_t geq_list_offset;
	uint32_t geq_list_size;
	uint32_t reserved[2]; //0
}adt_tag_info;

typedef struct {
    char flow_node_name[28];
    uint32_t flow_id;
}adt_module_id;

typedef struct {
    char flow_node_name[28];
    char geq_type_name[20];
    uint32_t geq_type_id;
    uint32_t offset;
    uint32_t size;
    uint32_t pad_size;
}adt_geq_header;

/** Soft Volume param */
typedef struct
{
	int level;                              ///< 0~max_level.
	int mode;                               ///< 0-fade, 1-not fade.
}svol_param_t;

/**
* User Control Param Info.
*/
/** Digital Gain param */
#define ADT_REVERB_DRY_GAIN_MODULE_NAME "Gain reverb dry gain"
#define ADT_MIC_IN_GAIN_MODULE_NAME "Gain mic in"
#define ADT_MIC_OUT_GAIN_MODULE_NAME "Gain mic out gain"
#define DGAIN_ONOFF_OFFSET	(1)
#define DGAIN_ONOFF_SIZE	(sizeof(int))    ///< 1-enable, 0-disable.
#define DGAIN_GAIN_OFFSET	(2)
#define DGAIN_GAIN_SIZE		(sizeof(int))  ///< -720~200 means -72.0~20.0dB.
#define DGAIN_TIME_OFFSET	(3)
#define DGAIN_TIME_SIZE		(sizeof(int))    ///< 1~50000 means 0.01~500ms.

/** Soft Volume param */
#define ADT_SVOL_MODULE_NAME "Volume stereo_1"
#define	SVOL_ONOFF_OFFSET	(1)
#define	SVOL_ONOFF_SIZE		(sizeof(int))    ///< 1-enable, 0-disable.
#define	SVOL_LEVEL_OFFSET	(2)
#define SVOL_LEVEL_SIZE		(sizeof(svol_param_t)) ///< refer to svol_param_t.

/** GEQ params */
#define ADT_USER_GEQ_MODULE_NAME "USER GEQ_1"
#define GEQ_PARA_OFFSET 	(4)
//#define GEQ_PARA_SIZE		(sizeof(geq_point_t)*points)    ///<  geq_point array, see geq_point_t above, and dsp sizeof() for dsp words

/** DEQ params */
#define ADT_DEQ_MODULE_NAME "DEQ mono v1.0_1"
#define DEQ_GAIN_OFFSET		(2)
#define DEQ_GAIN_SIZE		(sizeof(int))         ///<  gain1, default 0 for (0.0)��range -400~120 for (-40.0~12.0),step 0.1db

/** Phase Adjust params */
#define ADT_PHASE_L_MODULE_NAME "Phase shifter mono v1.0_1"
#define ADT_PHASE_R_MODULE_NAME "Phase shifter mono v1.0_2"
#define PHASE_ADJUST_DEGREE_OFFSET		(4)
#define PHASE_ADJUST_DEGREE_SIZE		(sizeof(int))         ///< 0~360

/** reverb params */
#define ADT_REVERB_MODULE_NAME "Reverb v1.0_1"
#define REVERB_WET_RATIO_OFFSET 	(2)
#define REVERB_WET_RATIO_SIZE	 	(sizeof(int))  ///< reverb wet gain, -720~120, default: -31.
#define REVERB_LBAND_RATIO_OFFSET	(3)
#define REVERB_LBAND_RATIO_SIZE		(sizeof(int))  ///< reverb LowBand Ratio, 10~200, default: 100.
#define REVERB_MID_FRE_TIME_OFFSET	(4)
#define REVERB_MID_FRE_TIME_SIZE	(sizeof(int))  ///< reverb MidBandRT60, 40~500, default: 120.
#define REVERB_HBAND_RATIO_OFFSET	(5)
#define REVERB_HBAND_RATIO_SIZE		(sizeof(int))  ///< reverb HighBand Ratio, 10~200, default:50.

/** Echo params */
#define ADT_ECHO_MODULE_NAME "Echo v1.0_1"
#define ECHO_DELAY_TIME_OFFSET		(2)
#define ECHO_DELAY_TIME_SIZE		(sizeof(int))   ///< echo delay time, 0~300, default: 200.
#define ECHO_WET_GAIN_OFFSET		(3) 
#define ECHO_WET_GAIN_SIZE			(sizeof(int))   ///< echo wet gain, -720~50, default: 0.
#define ECHO_DECAY_OFFSET			(4)
#define ECHO_DECAY_SIZE				(sizeof(int))   ///< echo decay, 1~100, default:50.

#define ADT_PITCH_SHIFTER_MODULE_NAME "PitchShifter v1.0_1"
#define PITCH_FACTOR_OFFSET		(2)
#define PITCH_FACTOR_SIZE		(sizeof(int))  ///< pitch shift factor, -64~64, default: 0.


typedef enum {
    ADT_MUSIC_FLOW_TYPE_SVOL,
    ADT_MUSIC_FLOW_TYPE_USER_GEQ,
    ADT_MUSIC_FLOW_TYPE_DEQ,
    ADT_MUSIC_FLOW_TYPE_PHASE_L,
    ADT_MUSIC_FLOW_TYPE_PHASE_R,
    ADT_MUSIC_FLOW_TYPE_NUM,
}adt_music_flow_type_e;

typedef enum {
    ADT_KARAOKE_FLOW_TYPE_REVERB,
    ADT_KARAOKE_FLOW_TYPE_ECHO,
    ADT_KARAOKE_FLOW_TYPE_REVERB_DRY_GAIN,
    ADT_KARAOKE_FLOW_TYPE_MIC_IN_GAIN,
    ADT_KARAOKE_FLOW_TYPE_MIC_OUT_GAIN,
    ADT_KARAOKE_FLOW_TYPE_PITCH_SHIFTER,
    ADT_KARAOKE_FLOW_TYPE_USER_GEQ,
    ADT_KARAOKE_FLOW_TYPE_NUM,
}adt_karaoke_flow_type_e;

#define MEIDA_EFFECT_REGISTER(effect_info) \
    static const effect_info_t effect_info __attribute__((section(".audio_effect_info"))) __attribute__((used))

extern int audio_policy_get_effect_param_aadt(media_effect_param_t *param, void *addr, int subtype);
extern int audio_policy_get_effect_param(media_effect_param_t *param,
                                    media_effect_type_e type, int sub_type, int volume, int sample_rate);
extern int32_t audio_policy_get_adt_music_flow_id(adt_music_flow_type_e type);

extern void audio_policy_get_user_btcall_effect(void *effect_param);

extern int audio_effect_music_get_precut_version(void *param);

extern int audio_effect_music_get_eq_version(void *param);

extern int audio_effect_get_precut_ratio(void *param, int *precut_ratio);

extern int audio_effect_set_precut_ratio(void *param, int ratio);

extern int audio_effect_set_peq_param(void *param, int index, int eq_type, struct eq_band_setting *setting);

extern int audio_effect_get_peq_param(void *param, int index, int *eq_type, struct eq_band_setting *setting);

extern void audio_effect_music_param_print(void *param);

void* audio_effect_policy_update_FEP_table(void);
int audio_policy_get_mic_param_aadt(media_effect_param_t *param, void *addr);
int audio_policy_get_mic_param(media_effect_param_t *param,int sub_type, int volume, int samplerate);
int32_t audio_policy_get_adt_karaoke_flow_id(adt_karaoke_flow_type_e type);

uint8_t * audio_effect_get_aset_param_addr(void);
uint8_t * audio_effect_get_rett_param_addr(void);

int audio_effect_policy_set_mixer_param(uint32_t index, uint8_t *buf, uint8_t buf_len);
int audio_effect_policy_get_mixer_param(uint32_t index, uint8_t *buf, uint8_t buf_len);

int audio_effect_policy_set_mse_user_info(u8_t id, int val);
int audio_effect_policy_get_mse_user_info(u8_t id, int *val);

u8_t audio_effect_policy_change_mse_sub_type(s8_t change, u8_t set);
u8_t audio_effect_policy_set_mse_sub_type(s8_t sub_type);
u8_t audio_effect_policy_get_mse_sub_type(void);

u8_t * audio_effect_get_aadt_param_addr(void);
u8_t * audio_effect_get_aadt_music_param_addr(void);
u16_t audio_effect_get_aadt_music_param_size(void);

int audio_effect_policy_get_open_effect(void);

//tobe remove
inline int audio_effect_policy_set_mic_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_set_mixer_param(1, buf, buf_len);
}

inline int audio_effect_policy_set_guitar_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_set_mixer_param(2, buf, buf_len);
}

inline int audio_effect_policy_set_record_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_set_mixer_param(3, buf, buf_len);
}

inline int audio_effect_policy_set_uac_download_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_set_mixer_param(4, buf, buf_len);
}

inline int audio_effect_policy_set_uac_upload_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_set_mixer_param(5, buf, buf_len);
}

inline int audio_effect_policy_set_record_uac_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_set_mixer_param(6, buf, buf_len);
}

int audio_effect_policy_get_mic_mixer_param(u8_t* buf, u8_t buf_len);

inline int audio_effect_policy_get_guitar_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_get_mixer_param(2, buf, buf_len);
}

inline int audio_effect_policy_get_record_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_get_mixer_param(3, buf, buf_len);
}

inline int audio_effect_policy_get_uac_download_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_get_mixer_param(4, buf, buf_len);
}

inline int audio_effect_policy_get_uac_upload_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_get_mixer_param(5, buf, buf_len);
}

inline int audio_effect_policy_get_record_uac_mixer_param(u8_t* buf, u8_t buf_len)
{
	return audio_effect_policy_get_mixer_param(6, buf, buf_len);
}

#endif /* AUDIO_EFFECT_H_ */

