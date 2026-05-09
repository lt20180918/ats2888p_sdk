#ifndef _STUB_COMMAND_H
#define _STUB_COMMAND_H


typedef enum{
	STUB_CMD_OPEN								= 0xff00,
	STUB_CMD_BURN_SUPPORT						= 0x0091,
	STUB_CMD_READ_BURN_DATA						= 0x0092,
	STUB_CMD_READ_BURN_STATE					= 0x0093,

}COMMON_COMMAND_E;

#define STUB_CMD_BTT_POLL               (0x0100)

#define STUB_CMD_BTT_ACK                (0x1ffe)

#define STUB_CMD_BTT_HCI_WRITE          (0x1f01)

#define STUB_CMD_BTT_HCI_READ       	(0x1f02)

#define STUB_CMD_BTT_RESET_CONTROLLER	(0x1f03)

#define STUB_CMD_BTT_CLOSE              (0x0f00)

#define STUB_CMD_BTT_CLOSE_ACK          (0x8f00)

#define STUB_CMD_BTT_DOWNLOAD_PATCH     (0x1f04)

#define STUB_CMD_RESET_HOST             (0x1f05)

#define STUB_CMD_BTT_READ_TRIM_CAP      (0x1f86)

#define STUB_CMD_BTT_WRITE_TRIM_CAP     (0x1f06)

//old version aset tool command
#define STUB_CMD_ASET_POLL              (0x3100)

#define STUB_CMD_ASET_DOWNLOAD_DATA     (0x3200)

#define STUB_CMD_ASET_UPLOAD_DATA       (0x3400)

#define STUB_CMD_ASET_READ_VOL          (0x3500)

//new version aset tool command

//Read Staus
#define STUB_CMD_ASET_READ_STATUS                       (0x03a0)

#define STUB_CMD_ASET_READ_DAE_PARAM                    (0x03aa)

#define STUB_CMD_ASET_READ_DAE_PARAM_OTHERCASE          (0x03ab)

#define STUB_CMD_ASET_WRITE_STATUS                      (0x0380)

#define STUB_CMD_ASET_WRITE_APPLICATION_PROPERTIES      (0x0390)

#define STUB_CMD_ASET_WRITE_DAE_PARAM                   (0x03a1)

#define STUB_CMD_ASET_WRITE_MUSIC_DATA                  (0x03a2)

#define STUB_CMD_ASET_READ_VOLUME_TABLE_STATUS          (0x03a3)

#define STUB_CMD_ASET_READ_VOLUME_TABLE_DATA            (0x03ac)

#define STUB_CMD_ASET_READ_VOLUME_TABLE_DATA_V2         (0x03a5)

#define STUB_CMD_ASET_READ_VOLUME_TABLE_DATA_DOT2CH         (0x03a7)

//#define STUB_CMD_ASET_READ_VOLUME_TABLE_0_11             (0x03a8)
#define STUB_CMD_ASET_READ_VOLUME_TABLE_0_11             (0x03ad)

#define STUB_CMD_ASET_UPLOAD_FILES                      (0x03ba)

#define STUB_CMD_ASET_WRITE_SYSTEM_INFO					(0x03cb)

#define STUB_CMD_ASET_READ_TOOL_STATUS					(0x03ee)

//Read Volume
#define STUB_CMD_ASET_READ_VOLUME           (0x0301)

#define STUB_CMD_ASET_WRITE_VOLUME          (0x0381)

#define STUB_CMD_ASET_READ_EQ_DATA          (0x0302)

#define STUB_CMD_ASET_WRITE_EQ_DATA         (0x0382)

#define STUB_CMD_ASET_READ_VBASS_DATA       (0x0303)

#define STUB_CMD_ASET_WRITE_VBASS_DATA      (0x0383)

#define STUB_CMD_ASET_READ_TE_DATA          (0x0304)

#define STUB_CMD_ASET_WRITE_TE_DATA         (0x0384)

#define STUB_CMD_ASET_READ_SURR_DATA        (0x0305)

#define STUB_CMD_ASET_WRITE_SURR_DATA       (0x0385)

#define STUB_CMD_ASET_READ_LIMITER_DATA     (0x0306)

#define STUB_CMD_ASET_WRITE_LIMITER_DATA    (0x0386)

#define STUB_CMD_ASET_READ_SPKCMP_DATA      (0x0307)

#define STUB_CMD_ASET_WRITE_SPKCMP_DATA     (0x0387)

#define STUB_CMD_ASET_READ_MDRC_DATA        (0x0308)

#define STUB_CMD_ASET_WRITE_MDRC_DATA       (0x0388)

#define STUB_CMD_ASET_READ_MDRC2_DATA       (0x0309)

#define STUB_CMD_ASET_WRITE_MDRC2_DATA      (0x0389)




#define STUB_CMD_ASET_READ_SEE_DATA    (0x030C)

#define STUB_CMD_ASET_WRITE_SEE_DATA   (0x038C)

#define STUB_CMD_ASET_READ_SEW_DATA    (0x030D)

#define STUB_CMD_ASET_WRITE_SEW_DATA   (0x038D)

#define STUB_CMD_ASET_READ_SD_DATA     (0x030E)

#define STUB_CMD_ASET_WRITE_SD_DATA    (0x038E)



#define STUB_CMD_ASET_READ_LFRC_DATA_BASE    (0x0311)

#define STUB_CMD_ASET_WRITE_LFRC_DATA_BASE   (0x0391)

#define STUB_CMD_ASET_READ_LFRC1_DATA       (STUB_CMD_ASET_READ_LFRC_DATA_BASE)

#define STUB_CMD_ASET_WRITE_LFRC1_DATA      (STUB_CMD_ASET_WRITE_LFRC_DATA_BASE)

#define STUB_CMD_ASET_READ_LFRC2_DATA       (STUB_CMD_ASET_READ_LFRC_DATA_BASE+1)

#define STUB_CMD_ASET_WRITE_LFRC2_DATA      (STUB_CMD_ASET_WRITE_LFRC_DATA_BASE+1)

#define STUB_CMD_ASET_READ_LFRC3_DATA       (STUB_CMD_ASET_READ_LFRC_DATA_BASE+2)

#define STUB_CMD_ASET_WRITE_LFRC3_DATA      (STUB_CMD_ASET_WRITE_LFRC_DATA_BASE+2)

#define STUB_CMD_ASET_READ_LFRC4_DATA       (STUB_CMD_ASET_READ_LFRC_DATA_BASE+3)

#define STUB_CMD_ASET_WRITE_LFRC4_DATA      (STUB_CMD_ASET_WRITE_LFRC_DATA_BASE+3)



#define STUB_CMD_ASET_READ_RFRC_DATA_BASE    (0x0315)

#define STUB_CMD_ASET_WRITE_RFRC_DATA_BASE   (0x0395)


#define STUB_CMD_ASET_READ_RFRC1_DATA    (STUB_CMD_ASET_READ_RFRC_DATA_BASE)

#define STUB_CMD_ASET_WRITE_RFRC1_DATA   (STUB_CMD_ASET_WRITE_RFRC_DATA_BASE)

#define STUB_CMD_ASET_READ_RFRC2_DATA    (STUB_CMD_ASET_READ_RFRC_DATA_BASE+1)

#define STUB_CMD_ASET_WRITE_RFRC2_DATA   (STUB_CMD_ASET_WRITE_RFRC_DATA_BASE+1)

#define STUB_CMD_ASET_READ_RFRC3_DATA    (STUB_CMD_ASET_READ_RFRC_DATA_BASE+2)

#define STUB_CMD_ASET_WRITE_RFRC3_DATA   (STUB_CMD_ASET_WRITE_RFRC_DATA_BASE+2)

#define STUB_CMD_ASET_READ_RFRC4_DATA    (STUB_CMD_ASET_READ_RFRC_DATA_BASE+3)

#define STUB_CMD_ASET_WRITE_RFRC4_DATA   (STUB_CMD_ASET_WRITE_RFRC_DATA_BASE+3)


#define STUB_CMD_ASET_READ_MAIN_SWITCH   (0x0319)

#define STUB_CMD_ASET_READ_EQ2_DATA      (0x0321)
#define STUB_CMD_ASET_READ_EQ3_DATA      (0x0322)


#define STUB_CMD_ASET_ACK                (0x03fe)


//Compatible with macro definition added by standard sound effect process
#define STUB_CMD_AUDIOPP_SELECT  	                    (0x030f)

#define STUB_CMD_ASET_READ_MDRC_DATA_STANDARD_MODE          (0x032a)

#define STUB_CMD_ASET_READ_MDRC2_DATA_STANDARD_MODE         (0x0329)

#define STUB_CMD_ASET_READ_COMPRESSOR_DATA_STANDARD_MODE    (0x032b)

#define STUB_CMD_ASET_WRITE_SUPPORT_RETT					(0x03dd)

//Att tool command word
typedef enum
{
	STUB_CMD_COMMON_ACK 									= 0x80fe,
	STUB_CMD_COMMON_READ_STATUS                          	= 0x80b0,
	STUB_CMD_COMMON_READ_DAE_PARAM 		                    = 0x80b1,
	STUB_CMD_ATT_START              						= 0x0400,
	STUB_CMD_ATT_STOP               						= 0x0401,
	STUB_CMD_ATT_PAUSE              						= 0x0402,
	STUB_CMD_ATT_RESUME             						= 0x0403,
	STUB_CMD_ATT_GET_TEST_ID        						= 0x0404,
	STUB_CMD_ATT_GET_TEST_ARG       						= 0x0405,
	STUB_CMD_ATT_REPORT_TRESULT     						= 0x0406,
	STUB_CMD_ATT_PRINT_LOG          						= 0x0407,
	STUB_CMD_ATT_FOPEN              						= 0x0408,
	STUB_CMD_ATT_FREAD      								= 0x0409,
	
	STUB_CMD_ATT_WRITE_TESTINFO     						= 0x040a,
	STUB_CMD_ATT_REBOOT_TIMEOUT 							= 0x040b,
	STUB_CMD_ATT_REPORT_PARA               					= 0x040c,
	STUB_CMD_ATT_GET_TEST_RESULT            				= 0x040d,
	STUB_CMD_ATT_INFORM_STATE               				= 0x040e,
	STUB_CMD_ATT_CFO_TX_BEGIN      							= 0x0456,
	STUB_CMD_ATT_CFO_TX_STOP        						= 0x0457,
	STUB_CMD_ATT_FILE_OPEN          						= 0x0480,
	STUB_CMD_ATT_FILE_READ          						= 0x0481,
	STUB_CMD_ATT_FILE_WRITE         						= 0x0482,
	STUB_CMD_ATT_FILE_CLOSE         						= 0x0483,
	STUB_CMD_ATT_NAK                						= 0x04fd,
	STUB_CMD_ATT_ACK                						= 0x04fe,
	STUB_CMD_ATT_POLL               						= 0x04ff,
	STUB_CMD_ATT_HCI_WRITE_CMD      						= 0x0450,
	STUB_CMD_ATT_HCI_EVENT_READ     						= 0x0451,
	STUB_CMD_ATT_RESET_CONTROLLER   						= 0x0452,
	STUB_CMD_ATT_DOWNLOAD_PATCH     						= 0x0453,
	STUB_CMD_ATT_WRITE_TRIM_CAP     						= 0x0454,
	STUB_CMD_ATT_READ_TRIM_CAP      						= 0x0455,
	STUB_CMD_ATT_RETRUN_CFO_VAL     						= 0x0456,

}ATT_COMMAND_E;

//Waves tool command word
typedef enum
{
	STUB_CMD_WAVES_ASET_ACK                         		= 0x07fe,
	STUB_CMD_WAVES_ASET_READ_COEFF_PROPERTY         		= 0x0740,
	STUB_CMD_WAVES_ASET_WRITE_COEFF_CONTENT         		= 0x0741,

}WAVES_COMMAND_E;


//Asqt tool command word
typedef enum
{
	STUB_CMD_ASQT_READ_PC_TOOL_STATUS                       = (0x0100),
	STUB_CMD_ASQT_READ_PARAMETERS                           = (0x0200),
	STUB_CMD_ASQT_DOWN_REMOTE_PHONE_DATA                    = (0x0300),
	STUB_CMD_ASQT_UPLOAD_DATA_OVER                          = (0x0500),
	STUB_CMD_ASQT_SAVE_PARAMETERS                           = (0x0900),
	STUB_CMD_ASQT_READ_VOLUME                               = (0x0d00),
	STUB_CMD_ASQT_WRITE_CONFIG_INFO      					= (0x1000),
	STUB_CMD_ASQT_READ_PEQ_STATUS                           = (0x1100),
	STUB_CMD_ASQT_READ_EQ1_DATAS      	                	= (0x1200),
	STUB_CMD_ASQT_READ_EQ2_DATAS      	                	= (0x1300),
	STUB_CMD_ASQT_UPLOAD_PCM_DATA      	               	 	= (0x2100),
	STUB_CMD_ASQT_UPLOAD_AEC_INFO							= (0x2200),
	STUB_CMD_ASQT_UPLOAD_CALL_REMOTE_DATA                   = (0x2f00),
#if (1 == CONFIG_DSP_HFP_VERSION)
	STUB_CMD_ASQT_GET_PC_DSP_PARAM_STATUS                   = (0xa500),
	STUB_CMD_ASQT_GET_DSP_PARAM                             = (0xa600),
	STUB_CMD_ASQT_GET_PC_CASE_PARAM_STATUS                  = (0xa700),
	STUB_CMD_ASQT_GET_CASE_PARAM                            = (0xa800),
#else
	STUB_CMD_ASQT_GET_DSP_PARAM                             = (0xa000),
	STUB_CMD_ASQT_GET_PC_DSP_PARAM_STATUS                   = (0xa100),
	STUB_CMD_ASQT_GET_CASE_PARAM                            = (0xa200),
	STUB_CMD_ASQT_GET_PC_CASE_PARAM_STATUS                  = (0xa300),
	STUB_CMD_ASQT_GET_DSP_RESET_FLAG                        = (0xa400),
#endif

	/* Other case new commands */
	STUB_CMD_ASQT_GET_EFFECT_PARAM                          = (0x5a00),
	STUB_CMD_ASQT_GET_EFFECT_PARAM_STATUS                   = (0x5b00),
	STUB_CMD_ASQT_GET_MODESEL                               = (0x5c00),
	STUB_CMD_ASQT_UPLOAD_DATA_NEW                           = (0x5d00),
	STUB_CMD_ASQT_GET_HFP_FREQ                              = (0x5e00),
	STUB_CMD_ASQT_GET_CASE_PARAM_OTHERCASE                  = (0x5f00),
	STUB_CMD_ASQT_GET_ANALYSIS_MODE                         = (0xbd00),

}ASQT_COMMAND_E;

//bqb
#ifdef CONFIG_ACTIONS_HOST_BQB
typedef enum
{
	STUB_CMD_BQB_LINK_DATA                                  = (0x0100),
	STUB_CMD_BQB_LINK_DATA_LEN                              = (12),
	STUB_CMD_BQB_READ_DATA                                  = (0x0200),
	STUB_CMD_BQB_WRITE_READY                                = (0x0300),
}
#endif


/* ECTT tool commands */
typedef enum
{
	 STUB_CMD_ECTT_GET_STATUS               				= (0x00b0),
	 STUB_CMD_ECTT_GET_MODSEL_FLAG	       					= (0x00b1),
	 STUB_CMD_ECTT_GET_MODSEL_VALUE	        				= (0x00b2),
	 STUB_CMD_ECTT_UPLOAD_SAMPLERATE	        			= (0x00a1),
	 STUB_CMD_ECTT_UPLOAD_DATA               				= (0x00b3),
	 STUB_CMD_ECTT_STOP_UPLOAD               				= (0x00b4),
	 STUB_CMD_ECTT_ACK                       				= (0x06fe),
}ECTT_COMMAND_E;


/* RETT tool commands */
typedef enum
{
	 STUB_CMD_RETT_GET_STATUS								= (0x0801),
	 STUB_CMD_RETT_GET_AL_PARAM								= (0x0802),
	 STUB_CMD_RETT_GET_CPU_PARAM							= (0x0803),
	 STUB_CMD_RETT_GET_GSE_PARAM								= (0x0805),
	 STUB_CMD_RETT_GET_GSE_FREQ_CUT								= (0x0806),
	 STUB_CMD_RETT_GET_GSE_STATUS								= (0x0807),
	 STUB_CMD_RETT_WRITE_STATUS								= (0x0880),
	 STUB_CMD_RETT_EXIT										= (0x08ee),
	 STUB_CMD_RETT_ACK										= (0x08fe),
	 STUB_CMD_RETT_WRITE_SYSTEM_INFO						= (0x08cc),
	 STUB_CMD_RETT_WRITE_LIB_VERSION						= (0x08cd),
	 STUB_CMD_RETT_GET_NEED_UPLOAD_PEQ_INFO					= (0x08ce),
	 STUB_CMD_RETT_UPLOAD_INNER_PEQ_INFO					= (0x08cf),
	 STUB_CMD_RETT_GET_DIFF_VERSION_PARAM					= (0x08dd),
}RETT_COMMAND_E;


/* AADT tool commands */
typedef enum
{
	 STUB_CMD_AADT_GET_STATUS								= (0x0aaa),
	 STUB_CMD_AADT_GET_SYSTEM_INFO							= (0x0aa3),
	 STUB_CMD_AADT_GET_MODULE_INFO						    = (0x0aab),
	 STUB_CMD_AADT_GET_KARAOK_INFO							= (0x0aac),
	 STUB_CMD_AADT_GET_SYSTEM_INFO_EXT						= (0x0aad),
	 STUB_CMD_AADT_GET_VOLUME_TABLE_STATUS					= (0x0ab3),
	 STUB_CMD_AADT_GET_VOLUME_TABLE_DATA					= (0x0abc),
	 STUB_CMD_AADT_GET_VOLUME_TABLE_DATA_0_11				= (0x0abd),
	 STUB_CMD_AADT_GET_VOLUME_TABLE_DATA_DOT2CH				= (0x0ab7),
	 STUB_CMD_AADT_GET_VOLUME_STATUS						= (0x0aa0),
	 STUB_CMD_AADT_GET_VOLUME								= (0x0aa1),
	 STUB_CMD_AADT_GET_AADT_FULL_FLOW_INFO					= (0x0a83),
	 STUB_CMD_AADT_GET_MULTI_CHANNEL						= (0x0aa4),
	 STUB_CMD_AADT_WRITE_SOLUTION_INFO						= (0x0a80),
	 STUB_CMD_AADT_WRITE_DAE_MODULE_INFO					= (0x0a81),
	 STUB_CMD_AADT_WRITE_MIC_MODULE_INFO					= (0x0a82),
	 STUB_CMD_AADT_WRITE_ERROR_CODE						    = (0x0a84),
	 STUB_CMD_AADT_WRITE_ADT_ERROR_CODE						= (0x0aca),
	 STUB_CMD_AADT_WRITE_DSP_INFO						    = (0x0acb),
	 STUB_CMD_AADT_ACK										= (0x0afe),
}AADT_COMMAND_E;

#endif
