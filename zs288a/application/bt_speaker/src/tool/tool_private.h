/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __TOOL_PRIVATE_H__
#define __TOOL_PRIVATE_H__

#include <zephyr/logging/log.h>

#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <acts_ringbuf.h>
#include <mem_manager.h>
#include <stub_hal.h>
#include <volume_manager.h>
#include <app_defines.h>
#include <app_manager.h>
#include <media_player.h>
#include <audio_effect.h>
#include <audio_policy.h>
#include <stub_command.h>
#include <zephyr/linker/section_tags.h>

#include "./file_store/file_store.h"

//#include <misc/util.h>
//#include <misc/byteorder.h>
//#include <mic_cfg.h>

typedef unsigned char       BYTE;

/*to deal with USB CDC stack overread problem & the shortage of memory capacity*/

#define TOOL_RW_BUFFER_SIZE		(2048+64)//1088
extern u8_t *p_tool_rw_buffer;

#define MEMBER_SIZE(type, member) \
	sizeof(((type *)0)->member)

typedef enum {
	sNotReady = 0,		/* not ready or after user stop */
	sReady,			/* parameter filled, or configuration file selected */
	sRunning,		/* debugging and running normally */
	sUserStop,		/* user stop state */
	sUserUpdate,		/* user update the parameter */
	sUserStart,		/* user testing state */
	sUserSetParam		/* download the parameter to the board */
} PC_curStatus_e;

typedef struct {
	struct stub_device *dev_stub;
	os_sem init_sem;

	char *stack;
	u16_t quit:1;
	u16_t quited:1;
	u16_t type:8;
} act_tool_data_t;

extern act_tool_data_t g_tool_data;

static inline struct stub_device *tool_stub_dev_get(void)
{
	return g_tool_data.dev_stub;
}

static inline int tool_is_quitting(void)
{
	return g_tool_data.quit;
}

int pc_connect_probe(u16_t pc_type);

void tool_aset_loop(void);
void tool_rett_loop(void);
void tool_asqt_loop(void);
void tool_ectt_loop(void);
void tool_att_loop(void);
void tool_aadt_loop(void);
void tool_rett_ack(void);
void tool_rett_free_al_buffer(void);
void tool_aset_free_al_buffer(void);
void tool_aadt_free_al_buffer(void);


#ifdef CONFIG_TOOL_BACKEND_BT
typedef struct {
	os_sem close_sem;
    struct tool_backend *dae_backend_bt;
	char *stack;
    int working;
    int states;
} dae_sppble_tool_data_t;
#endif




/*******************************************************************************
 * ASQT specific structure
 ******************************************************************************/
typedef struct {
	uint32_t eq_point_nums;	/* maximum PEQ point num */
	/* PEQ version. 0: speaker and mic share one view; 1: speaker and mic use different views */
	uint32_t eq_version;
	uint8_t fw_version[8];	/* case name, with line ending "0" */
	uint8_t sample_rate;	/* 0: 8kHz, 1: 16kHz */
	uint8_t reserve[15];	/* reserved */
} asqt_interface_config_t;

typedef struct {
#if (1 == CONFIG_DSP_HFP_VERSION)
	u8_t speaker_vol; // [0, 1, 2, … 31]
	u8_t reserved1[3]; //reserved to 0
	u8_t mic0_a_gain;
	u8_t mic0_d_gain;
	u8_t mic1_a_gain;
	u8_t mic1_d_gain;
	u8_t pa_sel; //speaker channel select [0, 1, 2, 3] 0 –stero; 1-left; 2-right
	u8_t pa_dec_left; // [0-40]
	u8_t pa_dec_right; //[0-40]
	u8_t reserved2; // reserved to 0
	u32_t volume_levels; // [17, 32, …]
	struct {
		u16_t pa_val;
		u16_t da_val;
	}vol_table[MAX_AUDIO_VOL_LEVEL + 1];
#else
	short sMaxVolume;
	short sAnalogGain;
	short sDigitalGain;
#endif
} asqt_stControlParam;

typedef struct {
	int16_t sMaxVolume;
	int16_t sAnalogGain;
	int16_t sDigitalGain;
	int16_t sRev[28];
	int16_t sDspDataLen;
} asqt_stControl_BIN;

/* maximum data streams to upload, only 6 at present */
#define ASQT_MAX_OPT_COUNT  10

typedef struct {
	uint8_t bSelArray[ASQT_MAX_OPT_COUNT];
} asqt_ST_ModuleSel;

/*******************************************************************************
 * ASET specific structure
 ******************************************************************************/
//#ifdef CONFIG_DSP_DOT2CH_MUSIC_EFFECT_LIB
//#define EQMAXPOINTCOUNT_ALL      32
//#else
//#define EQMAXPOINTCOUNT_ALL      20
//#endif

#define MAX_VOLUME_TABEL_LEVEL   100

typedef enum {
	UNAUX_MODE = 0,
	AUX_MODE = 1,
} aux_mode_e;

//aset related structures
typedef struct {
	u8_t aux_mode;		//aux_mode_e
	u8_t reserved[7];
} application_properties_t;

typedef struct {
	u8_t state;		//0: not start 1:start
	u8_t upload_data;	//0: not upload 1:upload
	u8_t volume_changed;	//0:not changed 1:changed
	u8_t download_data;	//0:not download 1:download

	u8_t upload_case_info;	//0:not upload 1:upload
	u8_t main_switch_changed;	//0:not changed 1:changed
	u8_t update_audiopp;	//0:not update 1:update
	u8_t dae_changed;	//0:not update 1:update
} common_dae_status_t;

typedef struct {
	u8_t state;		//0: not start 1:start
	u8_t upload_data;	//0: not upload 1:upload
	u8_t volume_changed;	//0:not changed 1:changed
	u8_t download_data;	//0:not download 1:download

	u8_t upload_case_info;	//0:not upload 1:upload
	u8_t main_switch_changed;	//0:not changed 1:changed
	u8_t update_audiopp;	//0:not update 1:update
	u8_t dae_changed;	//0:not update 1:update

	u8_t upload_file;

	u8_t reserved1[23];
} aset_status_t;


typedef struct {
	s8_t bEQ_v_1_0;			//均衡器
	s8_t bVBass_v_1_0;		//低音增强
	s8_t bTE_v_1_0;			//高音增强
	s8_t bSurround_v_1_0;   //环绕声

	s8_t bLimiter_v_1_0;	//限幅器
	s8_t bMDRC_v_Int;		//智能动态范围控制，283F不支持
	s8_t bSRC_v_1_0;		//声场重整
	s8_t bSEE_v_1_0;		//音效增强

	s8_t bSEW_v_1_0;		//音效减弱
	s8_t bSD_v_1_0;			//信号检测
	s8_t bEQ_v_1_1;			//均衡器
	s8_t bMS_v_1_0;			//主体增益

	s8_t bVBass_v_1_1;		//低音增强
	s8_t bTE_v_1_1;			//高音增强

	s8_t bEQ_v_1_2;			//均衡器
	s8_t bMDRC_v_1_1;		//动态范围控制
	s8_t bComPressor_v_1_0; //压缩器
	s8_t bMDRC_v_2_0;		//动态范围控制
	s8_t bDEQ_v_1_0;		//动态均衡器
	s8_t bNR_v_1_0;			//噪声抑制
	s8_t bUD_v_1_0;			//自定义
	s8_t bEQ_v_1_3;			//均衡器
	s8_t bSW_v_1_0;			//低音炮
	s8_t bSurround_v_2_0;   //环绕声
	s8_t bVolumeTable_v_1_0;//音量曲线

	s8_t bSurround_v_3_0;	//环绕声
	s8_t bMDRC_v_3_0;		//动态范围控制
	s8_t bComPressor_v_2_0; //压缩器

	s8_t bEQ_v_1_4;			//均衡器
	s8_t bSW_v_2_0;			//低音炮
	s8_t bVolumeTable_v_2_0;   //音量曲线
	s8_t bUD_v_2_0;			//自定义

	s8_t bEQ_v_1_5;			//均衡器
	s8_t bSW_v_3_0;			//多路音效
	s8_t bVolumeTable_v_3_0;//音量曲线
	s8_t bCPS_v_1_0;		//补偿滤波器
	s8_t bMDRC_v_3_1;		//动态范围控制
	s8_t bWF_v_1_0;			//流程控制模块
	s8_t bDEQ_v_2_0;		//动态均衡器
	s8_t bEQ_v_1_6;			//均衡器
	s8_t bVBass_v_2_0;		//虚拟低音

	s8_t bMDRC_v_3_1_2;		//3.1的基础上修改，兼容sony xe案
	s8_t bVBass_v_3_0;		//虚拟低音
	s8_t bComPressor_v_3_0; //压缩器
	s8_t bVBass_v_4_0;		//虚拟低音
	s8_t bComPressor_v_4_0;	//压缩器
	s8_t bMDRC_v_4_0;		//动态范围控制
	s8_t bDEQ_v_3_0;		//动态均衡器
	s8_t bVE_v_1_0;			//人声激励
	s8_t bSW_v_4_0;		    //多路音效v4.0--
	s8_t bVBass_v_5_0;
	s8_t bMDRC_v_4_1;
	s8_t bMonoEh_v_1_0;
	s8_t szRev[83];


	s8_t szVerInfo[8];		//Case's name and version. Shall be all UP characters.
} aset_interface_config_t;

typedef struct {
	s8_t peq_point_num;
	s8_t download_data_over;
	s8_t aux_mode;		//1-aux
	s8_t b_Max_Volumel;
	u8_t bMultiChannelMode; //enum MULTICH_MODE
	u8_t reserved[26];
	u8_t bSupRett;
	aset_interface_config_t stInterface;
} aset_case_info_t;

typedef struct {
	short sIndex;
	short sPAVal;
	short sDAVal;
	short reserve;
} volume_per_info_t;

typedef struct {
	volume_per_info_t stVolumeInfo[MAX_VOLUME_TABEL_LEVEL];
	u8_t bEnVolumeTabel;
	u8_t bRev[7];
} volume_tabel_t;

typedef struct {
	u16_t dsp_Mhz;
	u16_t dae_Mhz;
	u16_t mse_Mhz;
	u16_t res_Mhz;
	u16_t dec_Mhz;
	u16_t al_total_Mhz;
	u16_t warn_percent;//0~90
	u16_t error_percent;//warn_percent~100

	s32_t adt_mse_total_size;  //karaok adt total memory (bytes)
    s32_t adt_mse_remain_size; // karaok adt remain memory (bytes)
    s32_t adt_dae_total_size;  //music adt total memory (bytes)
    s32_t adt_dae_remain_size; // karaok adt remain memory (bytes)
	s16_t bRev[16];
} system_info_t;

#define MAX_VOLUME_TABEL_LEVEL_DOT2CH   100
typedef struct {
     s16_t vol[MAX_VOLUME_TABEL_LEVEL_DOT2CH];
     s16_t da0[MAX_VOLUME_TABEL_LEVEL_DOT2CH];
     s16_t da1[MAX_VOLUME_TABEL_LEVEL_DOT2CH];
}volume_tabel_dot2ch_t;

/*#todo temp define*/
#define MAX_AUDIO_VOL_LEVEL 16
/*********/

typedef struct {
	u16_t pa0;
	u16_t pa1;
	u16_t da0;
	u16_t da1;
}PADA_0_11,PADA_TABLE_0_11[MAX_AUDIO_VOL_LEVEL+1];

typedef struct
{
	u8_t enable;
	u8_t reserved[3];
	PADA_TABLE_0_11 table;
}VOLUME_TABLE_011;

enum AUX_TYPE {
	eUnAux = 0,
	eAux,
};

enum FILE_TYPE
{
	eExf_File = 0,
	eMusic_File = 1,
	eNo_File = 0xff
};

enum MUSIC_FILE_TYPE {
	eMusic_Pa = 0,
	eMusic_Da,
	eMusic_Eda,
	eMusic_1_1
};

typedef struct _ASET_FILES_
{
    enum FILE_TYPE t;
    union {
        u8_t aux;
        enum MUSIC_FILE_TYPE mt;
        u8_t reserved;
    };
    char* name;
}ASET_FILES;




typedef struct
{
	BYTE bEQ_Version;
	BYTE bReverb_Version;
	BYTE bEcho_Version;
	BYTE bNhs_Version;
	BYTE bVolume_Version;
	BYTE bFlow_Version;
	BYTE bDrcVersion;
	BYTE bNoiseGateVersion;
	BYTE bAudioMix;
	BYTE bMicVolume_Version;
	BYTE bVocalRemover_Version;
	BYTE bPitchShifter_Version;
	BYTE bHec_Version;
    BYTE bXov_Version;

	BYTE szRev[42];
	char szVerInfo[8];//方案上传的方案名和版本号，统一大写
}rett_interface_config_t;

typedef struct
{
	BYTE  max_eq_point_num;        //支持的PEQ点数
	BYTE  data_flow_version;
	BYTE  reserved[62];         //保留字节
	rett_interface_config_t stInterface;
}rett_case_info_t;

typedef struct {
	int param_change;		//1:PC parameter changed
}rett_read_status_t;

typedef struct {
	int update;		//1:PC parameter need update
}rett_read_update_t;

void tool_get_dsp_freq_info(system_info_t *system_info);


typedef struct {
	u8_t state;		//0: not start 1:start
	u8_t upload_data;	//0: not upload 1:upload
	u8_t volume_changed;	//0:not changed 1:changed
	u8_t download_data;	//0:not download 1:download

	u8_t upload_case_info;	//0:not upload 1:upload
	u8_t main_switch_changed;	//0:not changed 1:changed
	u8_t update_audiopp;	//0:not update 1:update
	u8_t dae_changed;	//0:not update 1:update

	u8_t upload_file;

	u8_t reserved1[23];
} aadt_status_t;

typedef struct
{
	u8_t module_data_update; //0: no 1:yes
	BYTE karaoke_data_update;//0: no 1:yes
	u8_t gain_data_update; //0: no 1:yes
	u8_t download_staus; //0: no 1:yes
	u8_t reserve[4]; //
		
}aadt_read_status_t;

typedef struct
{
	BYTE  bSolution_Info[8];    //例如288A100字符串
	BYTE  bMaxVol;
	u16_t sMaxAdtSize;			//在线时，工具限制adt文件最大size
	BYTE  bRev[21];               //保留
}solution_info_t;


#endif				/* __TOOL_APP_INNER_H__ */
