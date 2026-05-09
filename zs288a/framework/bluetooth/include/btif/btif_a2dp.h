#ifndef __BTIF_A2DP_H__
#define __BTIF_A2DP_H__

#include <stdbool.h>
#include "bt_status.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief define the media type @ref btsrv_a2dp_codec_header_t.
 */
typedef enum {
	BTSRV_A2DP_MEDIA_TYPE_AUDIO = 0,   /**< Define the media type audio.*/
	BTSRV_A2DP_MEDIA_TYPE_VIDEO,       /**< Define the media type video.*/
	BTSRV_A2DP_MEDIA_TYPE_MULTIMEDIA,  /**< Define the media type multimedia.*/
} btsrv_a2dp_media_t;

/**
 * @brief define the a2dp codec.
 */
typedef enum {
	BTSRV_A2DP_CODEC_TYPE_SBC = 0,            /**< define the a2dp codec sbc.*/
	BTSRV_A2DP_CODEC_TYPE_MPEG_24_AAC = 2,    /**< define the a2dp codec AAC.*/
	BTSRV_A2DP_CODEC_TYPE_LDAC = 0xAA,        /**< define the a2dp codec LDAC.*/
	BTSRV_A2DP_CODEC_TYPE_VENDOR = 0xFF,      /**< define the a2dp codec vendor.*/
} btsrv_a2dp_codec_t;

/**
 * @brief define the Channel Mode field for SBC by mask.
 */
typedef enum {
	BTSRV_A2DP_SBC_CHANNEL_MODE_MONO = 0x08,            /**< define the mode mono bit3.*/
	BTSRV_A2DP_SBC_CHANNEL_MODE_DUAL_CHANNEL = 0x04,    /**< define the mode dual channel bit2.*/
	BTSRV_A2DP_SBC_CHANNEL_MODE_STEREO = 0x02,          /**< define the mode dual stereo bit1.*/
	BTSRV_A2DP_SBC_CHANNEL_MODE_JOINT_STEREO = 0x01,    /**< define the mode dual joint stereo bit0.*/
} btsrv_a2dp_sbc_channel_mode_t;

/**
 * @brief define the Sampling Frequency field for SBC
 */
typedef enum {
	BTSRV_A2DP_SBC_FREQ_16000 = 0x8,    /**< define the sbc sample rate 16000 bit3.*/
	BTSRV_A2DP_SBC_FREQ_32000 = 0x4,    /**< define the sbc sample rate 32000 bit2.*/
	BTSRV_A2DP_SBC_FREQ_44100 = 0x2,    /**< define the sbc sample rate 44100 bit1.*/
	BTSRV_A2DP_SBC_FREQ_48000 = 0x1,    /**< define the sbc sample rate 48000 bit0.*/
} btsrv_a2dp_sbc_sampling_freq_t;

/**
 * @brief define the Number of Subbands field for SBC
 */
typedef enum {
	BTSRV_A2DP_SBC_SUBBANDS_4 = 0x2,  /**< define the sbc subband 4 bit1.*/
	BTSRV_A2DP_SBC_SUBBANDS_8 = 0x1,  /**< define the sbc subband 8 bit0.*/
} btsrv_a2dp_sbc_subband_t;

/**
 * @brief define the Allocation Method field for SBC
 */
typedef enum {
	BTSRV_A2DP_SBC_ALLOC_METHOD_SNR = 0x2,       /**< define the sbc alloc snr bit1.*/
	BTSRV_A2DP_SBC_ALLOC_METHOD_LOUDNESS = 0x1,  /**< define the sbc alloc loudness bit0.*/
} btsrv_a2dp_sbc_alloc_method_t;

/**
 * @brief define the Block Length field for SBC
 */
typedef enum {
	BTSRV_A2DP_SBC_BLOCK_LEN_4 = 0x8,     /**< define the sbc block len 4 bit3.*/
	BTSRV_A2DP_SBC_BLOCK_LEN_8 = 0x4,     /**< define the sbc block len 8 bit2.*/
	BTSRV_A2DP_SBC_BLOCK_LEN_12 = 0x2,    /**< define the sbc block len 12 bit1.*/
	BTSRV_A2DP_SBC_BLOCK_LEN_16 = 0x1,    /**< define the sbc block len 16 bit0.*/
} btsrv_a2dp_sbc_block_len_t;

/**
 * @brief This struct define the codec header
 */
typedef struct {
	btsrv_a2dp_media_t media_type;     /**< The media type @ref btsrv_a2dp_media_t.*/
	btsrv_a2dp_codec_t codec_type;     /**< The codec type @ref btsrv_a2dp_codec_t.*/
} btsrv_a2dp_codec_header_t;

/**
 * @brief This struct define the sbc codec paramter
 */
typedef struct {
	btsrv_a2dp_codec_header_t header;    /**< The sbc codec header information @ref btsrv_a2dp_codec_header_t.*/ 
	uint8_t chl_mode_mask;               /**< The sbc channel mode mask @ref btsrv_a2dp_sbc_channel_mode_t.*/
	uint8_t freq_mask;                   /**< The sbc sample rate mask @ref btsrv_a2dp_sbc_sampling_freq_t.*/
	uint8_t alloc_method_mask;           /**< The sbc alloc method mask @ref btsrv_a2dp_sbc_alloc_method_t.*/
	uint8_t subbands_mask;               /**< The sbc subband mask @ref btsrv_a2dp_sbc_subband_t.*/
	uint8_t block_len_mask;              /**< The sbc block len @ref btsrv_a2dp_sbc_block_len_t.*/
	uint8_t min_bitpool;                 /**< The sbc min bitpool range 2 to 250.*/
	uint8_t max_bitpool;                 /**< The sbc max bitpool range 2 to 250.*/
} btsrv_a2dp_codec_sbc_t;

/**
 * @brief This define the aac codec object
 */
typedef enum {
	BTSRV_A2DP_AAC_OBJECT_MPEG2_AAC_LC = 0x80,       /**< define the aac object type MEPG2 AAC LC bit7.*/
	BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_LC = 0x40,       /**< define the aac object type MEPG4 AAC LC bit6.*/
	BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_LTP = 0x20,      /**< define the aac object type MEPG4 AAC LTP bit5.*/
	BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_SCALABLE = 0x10, /**< define the aac object type MEPG4 AAC scalable bit5.*/
	BTSRV_A2DP_AAC_OBJECT_MPEG4_HE_AAC = 0x8,        /**< define the aac object type MEPG4 HE AAC bit4.*/
	BTSRV_A2DP_AAC_OBJECT_MPEG4_HE_AAC_V2 = 0x4,     /**< define the aac object type MEPG4 HE AAC V2 bit3.*/
	BTSRV_A2DP_AAC_OBJECT_MPEG4_AAC_ELDV2 = 0x2,     /**< define the aac object type MEPG4 AAC ELDV2 bit2.*/
} btsrv_a2dp_aac_object_t;

/**
 * @brief This define the Sampling Frequency field for MPEG-2,4 AAC
 */
typedef enum {
	BTSRV_A2DP_AAC_FREQ_8000 = 0x80,       /**< define the aac frequency 8000 bit7.*/
	BTSRV_A2DP_AAC_FREQ_11025 = 0x40,      /**< define the aac frequency 11025 bit6.*/
	BTSRV_A2DP_AAC_FREQ_12000 = 0x20,      /**< define the aac frequency 12000 bit5.*/
	BTSRV_A2DP_AAC_FREQ_16000 = 0x10,      /**< define the aac frequency 16000 bit4.*/
	BTSRV_A2DP_AAC_FREQ_22050 = 0x08,      /**< define the aac frequency 22050 bit3.*/
	BTSRV_A2DP_AAC_FREQ_24000 = 0x04,      /**< define the aac frequency 24000 bit2.*/
	BTSRV_A2DP_AAC_FREQ_32000 = 0x02,      /**< define the aac frequency 32000 bit1.*/
	BTSRV_A2DP_AAC_FREQ_44100 = 0x01,      /**< define the aac frequency 44100 bit0.*/
	BTSRV_A2DP_AAC_FREQ_48000 = 0x800,     /**< define the aac frequency 48000 bit11.*/
	BTSRV_A2DP_AAC_FREQ_64000 = 0x400,     /**< define the aac frequency 64000 bit10.*/
	BTSRV_A2DP_AAC_FREQ_88200 = 0x200,     /**< define the aac frequency 88200 bit9.*/
	BTSRV_A2DP_AAC_FREQ_96000 = 0x100,     /**< define the aac frequency 96000 bit8.*/
} btsrv_a2dp_aac_sampling_freq_t;

/**
 * @brief This define the Channels field for MPEG-2,4 AAC
 */
typedef enum {
	BTSRV_A2DP_ACC_CHANNELS_1 = 0x08,    /**< define the aac channel 1 bit3.*/
	BTSRV_A2DP_ACC_CHANNELS_2 = 0x04,    /**< define the aac channel 2 bit2.*/
	BTSRV_A2DP_ACC_CHANNELS_6 = 0x02,    /**< define the aac channel 6 bit1.*/
	BTSRV_A2DP_ACC_CHANNELS_8 = 0x01,    /**< define the aac channel 8 bit0.*/
} btsrv_a2dp_aac_channels_t;

/**
 * @brief This struct define the aac codec paramter
 */
typedef struct {
	btsrv_a2dp_codec_header_t header;   /**< The aac codec header information @ref btsrv_a2dp_codec_header_t.*/ 
	uint8_t object_type_mask;           /**< The aac codec object type @ref btsrv_a2dp_aac_object_t.*/ 
	uint8_t channels_mask;              /**< The aac codec channel mask @ref btsrv_a2dp_aac_channels_t.*/ 
	uint16_t freq_mask;                 /**< The aac codec sample rate @ref btsrv_a2dp_aac_sampling_freq_t.*/ 
	uint32_t bit_rate;                  /**< The aac codec bit rate range bit0 to bit22. other bit Reserved*/ 
} btsrv_a2dp_codec_aac_t;

/**
 * @brief This struct define the vendor codec paramter
 */
typedef struct {
	btsrv_a2dp_codec_header_t header;  /**< The vendor codec header information @ref btsrv_a2dp_codec_header_t.*/ 
	uint32_t verdor_id;                /**< The vendor id for vendor codec .*/ 
	uint16_t vendor_codec_id;          /**< The vendor codec id for vendor codec .*/ 
	uint8_t spec_data[2];              /**< The vendor special data for vendor codec .*/ 
} btsrv_a2dp_codec_vendor_t;

/**
 * @brief This struct define the a2dp SBC stream end point.
 */
typedef struct {
	btsrv_a2dp_codec_sbc_t* sbc;    /**<SBC codec list Pointer @ref btsrv_a2dp_codec_sbc_t.*/ 
	uint8_t count;                  /**<SBC codec list size for @ref btsrv_a2dp_codec_sbc_t.*/ 
} btsrv_a2dp_sbc_info_t;

/**
 * @brief This struct define the a2dp AAC stream end point.
 */
typedef struct {
	btsrv_a2dp_codec_aac_t* aac;   /**<AAC codec list Pointer @ref btsrv_a2dp_codec_aac_t.*/ 
	uint8_t count;                 /**<AAC codec list size for @ref btsrv_a2dp_codec_aac_t.*/ 
} btsrv_a2dp_aac_info_t;

/**
 * @brief This struct define the a2dp vendor stream end point.
 */
typedef struct {
	btsrv_a2dp_codec_vendor_t* vendor;  /**<Vendor codec list Pointer @ref btsrv_a2dp_codec_vendor_t.*/ 
	uint8_t count;                      /**<Vendor codec list size for @ref btsrv_a2dp_codec_vendor_t.*/ 
} btsrv_a2dp_vendor_info_t;

/**
 * @brief Define the event it will be sent to application.
 */
typedef enum {
	BTSRV_A2DP_EVT_CONNECT_IND,               /**< Connect A2DP connection success or fail as accept, the struct is @ref btsrv_a2dp_evt_connect_cfm_t.*/ 
	BTSRV_A2DP_EVT_CONNECT_CFM,               /**< Connect A2DP connection success or fail as init, the struct is @ref btsrv_a2dp_evt_connect_ind_t.*/ 
	BTSRV_A2DP_EVT_DISCONNECT_IND,            /**< Disconnect A2DP connection success or fail, the struct is @ref btsrv_a2dp_evt_disconnect_ind_t.*/ 
	BTSRV_A2DP_EVT_SEND_DELAY_REPORT_CFM,     /**< Send delay report success or fail, the struct is @ref btsrv_a2dp_evt_delayreport_cfm_t.*/
	BTSRV_A2DP_EVT_RECONFIGED_CODEC_IND,      /**< The Source reconfig the codec, the struct is @ref btsrv_a2dp_config_codec_t.*/
	BTSRV_A2DP_EVT_STREAM_START_IND,          /**< The Source/Sink start the audio, the struct is @ref btsrv_a2dp_evt_stream_start_ind_t.*/
	BTSRV_A2DP_EVT_STREAM_SUSPEND_IND,        /**< The Source/Sink suspend the audio, the struct is @ref btsrv_a2dp_evt_stream_suspend_ind_t.*/
	BTSRV_A2DP_EVT_MEDIA_DATA_IND,            /**< The stream data received, the struct is @ref btsrv_a2dp_evt_media_data_ind_t.*/
	BTSRV_A2DP_EVT_SET_CODEC_AVAILABLE_CFM,   /**< The set the codec available success or fail, the struct is @ref btif_a2dp_set_codec_avaialbe.*/
} btsrv_a2dp_evt_t;

/**
 * @brief This struct is the event paramter.
 */
typedef struct {
	bt_status_t  status;            /**<The status for current event, the value is @ref bt_status_t.*/ 
} btsrv_a2dp_evt_cfm_t;

/**
 * @brief This struct is the event paramter.
 */
typedef struct {
	bt_status_t  status;      /**<The status for current event, the value is @ref bt_status_t.*/ 
} btsrv_a2dp_evt_ind_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_DISCONNECT_IND.
 */
typedef btsrv_a2dp_evt_ind_t btsrv_a2dp_evt_disconnect_ind_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_STREAM_START_IND.
 */
typedef btsrv_a2dp_evt_ind_t btsrv_a2dp_evt_stream_start_ind_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_STREAM_SUSPEND_IND.
 */
typedef btsrv_a2dp_evt_ind_t btsrv_a2dp_evt_stream_suspend_ind_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_SEND_DELAY_REPORT_CFM.
 */
typedef btsrv_a2dp_evt_ind_t btsrv_a2dp_evt_delayreport_cfm_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_SET_CODEC_AVAILABLE_CFM.
 */
typedef btsrv_a2dp_evt_ind_t btsrv_a2dp_evt_set_codec_available_cfm_t; 

/**
 * @brief This struct sbc codec paramter after peer init config procedure.
 */
typedef struct {
	uint8_t chl_mode;         /**< The configured sbc channel mode.*/
	uint8_t alloc_method;     /**< The configured sbc alloc method.*/
	uint8_t subbands;         /**< The configured sbc subband.*/
	uint8_t block_len;        /**< The configured sbc block len.*/
	uint8_t min_bitpool;      /**< The configured sbc min bitpool.*/
	uint8_t max_bitpool;      /**< The configured sbc max bitpool.*/
} btsrv_a2dp_config_codec_sbc_t;

/**
 * @brief This struct aac codec paramter after peer init config procedure.
 */
typedef struct {
	uint8_t object_type;   /**< The configured aac object type.*/
	uint8_t channels;      /**< The configured aac channel.*/
	uint32_t bit_rate;     /**< The configured aac bit rate.*/
} btsrv_a2dp_config_codec_aac_t;

/**
 * @brief This struct vendor codec paramter after peer init config procedure.
 */
typedef struct {
	uint32_t vendor_id;        /**< The configured vendor id.*/
	uint16_t vendor_codec_id;  /**< The configured vendor codec id.*/
	uint8_t spec_data[2];      /**< The configured vendor special data.*/
} btsrv_a2dp_config_codec_vendor_t;

/**
 * @brief This struct configured codec information.
 */
typedef struct {
	btsrv_a2dp_codec_t type;    /**< The configured codec type @ref btsrv_a2dp_codec_t.*/
	uint16_t sample_rate;       /**< The configured codec sample rate 16 is 16000Hz, 32 is 32000Hz, 48 is 48000Hz.*/
	union {
		btsrv_a2dp_config_codec_sbc_t sbc;        /**< The configured codec sbc.*/
		btsrv_a2dp_config_codec_aac_t aac;        /**< The configured codec aac.*/
		btsrv_a2dp_config_codec_vendor_t vendor;  /**< The configured codec vendor.*/
	};
} btsrv_a2dp_config_codec_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_CONNECT_CFM.
 */
typedef struct {
	bt_status_t status;               /**< The status for current event. only success the other paramter is vailable.*/  
	btsrv_a2dp_config_codec_t codec;  /**< The codec information. only success this paramter is vailable.*/ 
} btsrv_a2dp_evt_connect_cfm_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_CONNECT_IND.
 */
typedef btsrv_a2dp_evt_connect_cfm_t btsrv_a2dp_evt_connect_ind_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_RECONFIGED_CODEC_IND.
 */
typedef struct{
	bt_status_t status;                 /**< The status for current event. only success the other paramter is vailable.*/  
	btsrv_a2dp_config_codec_t codec;    /**< The codec information. only success this paramter is vailable.*/ 
} btsrv_a2dp_evt_reconfig_codec_ind_t;

/**
 * @brief This struct for event @ref BTSRV_A2DP_EVT_MEDIA_DATA_IND.
 */
typedef struct {
	uint16_t len;      /**< The length of the media data.*/  
	uint8_t* data;     /**< The point to the media data buffer, read only.*/
} btsrv_a2dp_evt_media_data_ind_t;

/**
 * @brief Define the callback type to handle the event @ref btsrv_a2dp_evt_t.
 * @param[in] acl_handle the acl link handle.
 * @param[in] evt the A2DP event @ref btsrv_a2dp_evt_t.
 * @param[in] params param of the A2DP event.
 * @return the result of callback @ref bt_status_t
 */
typedef int (*btsrv_a2dp_evt_callback)(uint16_t acl_handle, btsrv_a2dp_evt_t evt, void* param);

/**
 * @brief This struct for a2dp init paramter @ref btif_a2dp_start.
 */
typedef struct {
	btsrv_a2dp_sbc_info_t* sbc;          /**< The SBC codec information. This is manatory.*/
	btsrv_a2dp_aac_info_t* aac;          /**< The AAC codec information. NULL is not support AAC.*/
	btsrv_a2dp_vendor_info_t* vendor;    /**< The Vendor codec information. NULL is not support Vendor.*/
	bool delayreport_support;            /**< The delay report  feature support.*/
	bool content_protect_support;        /**< The content protect feature support.*/
	uint16_t default_delay;              /**< The delay report default value, only @ref delayreport_support is true, it is valiable.*/
} btsrv_a2dp_init_t;

/**
 * @brief Enable the BT service A2DP funtion.
 * @param[in] param The paramter to config the bt service and bt stack
 * @param[in] cb The callback of the uplayer to receive all the a2dp events @ref btsrv_a2dp_evt_t.
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_a2dp_start(btsrv_a2dp_init_t* param, btsrv_a2dp_evt_callback cb);

/**
 * @brief Disable the BT service A2DP funtion.
 * @param[none] No Param
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_a2dp_stop();

/**
 * @brief connect the a2dp connection.
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_a2dp_connect(uint16_t acl_handle);

/**
 * @brief disconnect the a2dp connection.
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_a2dp_disconnect(uint16_t acl_handle);

/**
 * @brief Set the codec invaliable and avaliable by codec type.
 * @param[in] codec The Codec type @ref btsrv_a2dp_codec_t.
 * @param[in] avaliable set the codec avaliable or not
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_a2dp_set_codec_avaialbe(btsrv_a2dp_codec_t codec, bool avaliable);

/**
 * @brief send the delay report value to source.
 * @param[in] acl_handle The device acl link handle
 * @param[in] delay the delay timeout by ms
 * @return the result of the function @ref bt_status_t
 */
bt_status_t btif_a2dp_send_delayreport(uint16_t acl_handle, uint16_t delay);

/**
 * @brief get the a2dp's l2cap stream channel id.
 * @param[in] acl_handle The device acl link handle
 * @return the result of the function @ref bt_status_t
 */
uint16_t btif_a2dp_get_stream_channel_id(uint16_t acl_handle);

//temporary add
bt_status_t btif_a2dp_user_stream_start(uint16_t acl_handle);
bt_status_t btif_a2dp_user_stream_suspend(uint16_t acl_handle);


#ifdef __cplusplus
}
#endif


#endif
