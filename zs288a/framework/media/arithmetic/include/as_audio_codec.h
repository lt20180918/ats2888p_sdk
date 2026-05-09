/**
* @file audio_codec.h  
* @brief codec related header files. 
* @author sunchengzhi
* @date 2024-8-29 
* @version 1.0 
* @par Copyright (c): 2014-2024 Actions Technology Co., Ltd.
*/

#ifndef __AS_AUDIO_CODEC_H__
#define __AS_AUDIO_CODEC_H__

#include <stdint.h>
#include "al_storage_io.h"
#include "lib_a1_ape_p.h"
#include "lib_a1_fla_p.h"
#include "lib_a1_wav_p.h"
#include "lib_k1_wav_e.h"
#include "lib_k1_w13_p.h"

/**  decoder return value enum */
typedef enum
{
    AD_RET_MEM_ALIGNED_ERROR = -11,///<  memory aligned error
    AD_RET_INPUTDATA_FRAME_LEN_ERROR = -10,///< Input data frame length error
    AD_RET_INPUTDATA_CRC_ERROR = -9,///< Input data crc check error
    AD_RET_INPUTDATA_NOT_ENOUGH_FOR_A_FRAME = -8,///< Input data is not enough for one frame
    AD_RET_INPUTDATA_FRAME_HDR_ERROR = -7,///< Input data frame header error
    AD_RET_INPUTDATA_NO_SYN_FLAG = -6,///< Input data does not have a synchronization header
    AD_RET_INPUTDATA_NOT_ENOUGH = -5,///< Input data is not enough
    AD_RET_OUTBUF_TOO_SMALL = -4,///< output buffer is too small
    AD_RET_UNEXPECTED = -3,///< unexpected error
    AD_RET_OUTOFMEMORY = -2,///< Insufficient memory space
    AD_RET_UNSUPPORTED = -1,///< unsupported
    AD_RET_OK = 0,///< normal
    AD_RET_DATAUNDERFLOW = 1///< Input data is not enough
}asdec_ret_t;


/**  decoder cmd enum */ 
typedef enum
{
    AD_CMD_OPEN = 0,
    AD_CMD_CLOSE,
    AD_CMD_FRAME_PARSE,
    AD_CMD_FRAME_PROCESS,
    AD_CMD_CHANNEL_SET,
    AD_CMD_GET_SAMPLERATE,
    AD_CMD_CHUNK_RESET,
    AD_CMD_MEM_REQUIRE,///< not used,reserved cmd
    AD_CMD_UPDATE_BITRATE
} asdec_ex_ops_cmd_t;



/**  input pcm data structure */ 
typedef struct
{
    void *pcm[2];///< input pcm data pointer array, containing the starting address of input pcm data for each channel
    short channels;///< channels of input pcm data
    short samples;///< samples for one channel
    short sample_bits;///< bitspersample of input pcm data, value:[8,16 ,24 or 32]
    short frac_bits; ///< frac bits of input sample,value:[0,8 or 16]
    short layout; ///<  input pcm data storage mode,value:[0 or 1], 0:planar,1:packed,pcm[1] is useless when pcm data is packed   
    short consumed;///< samples consumed for one channel
} asin_pcm_t;

/**  output pcm data structure */
typedef struct
{
    void *pcm[2];///< output pcm data pointer array, containing the starting address of output pcm data for each channel
    short channels;///< channels of output pcm data
    short samples;///< samples for one channel
    short sample_bits;///< bitspersample of output pcm data, value:[8,16,24 or 32]
    short frac_bits;///< frac bits of output sample,value:[0,8 or 16]
    short layout; ///<  output pcm data storage mode,value:[0 or 1], 0:planar,1:packed,pcm[1] is useless when pcm data is packed
    short consumed;///< not used
} asout_pcm_t;


/**  decoder input bitstream structure */
typedef struct
{
    unsigned char *bs;///< input bitstream pointer
    short len;///< input bitstream length
    short bps;///< bitspersample of decoder output pcm ,value:[8,16,24 or 32]
    short consumed;///< bitstream length consumed by decoder
    short reserve0;///< reserved
} asin_bs_t;


/**  encoder output bitstream structure */
typedef struct
{
    unsigned char *bs;///< output bitstream pointer
    short len;///< output bitstream length
    short bps;///< not used
    short consumed;///< not used
    short reserve0;///< reserved
} asout_bs_t;


/*******************************************************************************
 * actions decoder
 ******************************************************************************/

/*!
 * \brief
 *      music information by audio decoder
 */
typedef struct
{
	/*! [OUTPUT]: music format, see enum as_type_t */
	int as_type;
	/*! [OUTPUT]: total time in ms */
	int total_time;
	/*! [OUTPUT]: average bitrate in kbps */
	int avg_bitrate;
	/*! [OUTPUT]: sample rate in kHz */
	int sample_rate;
	/*! [OUTPUT]: sample rate in Hz */
	int sample_rate_hz;
	/*! [OUTPUT]: number of channels */
	int channels;
	/*! [OUTPUT]: sample bits */
	int bps;
	/*! [OUTPUT]: number of samples per block */
	int block_size;
	/*! [OUTPUT]: number of samples per frame, mp3 frame/wma packet/ogg page */
	int frame_size;
	/*! [OUTPUT]: sub format */
	int sub_format;

	/*! [OUTPUT]: file length in bytes */
	unsigned int file_len;
	/*! [OUTPUT]: file header lenght inbytes */
	unsigned int file_hdr_len;

	/*! address of data buffer used internally in library */
	void *data_buf_addr;
	/*! length of data buffer used internally in library */
	int data_buf_len;

	/*! [INPUT]: drm flag, indicate file is encrypted or not. 1-encrypted, 0-not encrypted,
	 * may used in AA, AAX format.
	 */
	int drm_flag;
	/*! [INPUT]: address of drm secret key buffer, required when drm_flag=1 */
	void *key_buf;

	/*! [INPUT]: storage io handle, see struct storage_io_s */
	void *storage_io;

	/*! [INPUT]: decoder specific buffer */
	void *buf;

	/*! [INPUT]: decode mode
	 * 1) if used as tts, set to 0x0abcd, no matter what format
	 * 2) for aac format, 0 stands for locall file decoding, while 1 is BT stream decoding.
	 */
	int decode_mode;

	/*! [INPUT] global memory block address array */
	void *global_buf_addr[3];
	/*! [INPUT] global memory block length array */
	int global_buf_len[3];

	/*! [INPUT] share memory block address array */
	void *share_buf_addr[3];
	/*! [INPUT] share memory block length array */
	int  share_buf_len[3];

	/*! [INPUT]: expected pcm sample bits of decode output (16/24/32). 16 by default */
	int set_pcm_out_bits;

	/*[INPUT]: 0: accurate seek, but slower; 1: quick seek, but bigger deviation */
	int seek_mode;

	/*! [INPUT]: extended parameter, whichi is decoder specific */
	void *param;
} as_dec_t;

/*!
 * \brief
 *      music break point information by audio decoder
 *      For WAV/MP3/WMA, bp_time_offset and bp_file_offset should be consistent.
 */
typedef struct
{
	/*! break point time in ms. when used in seeking, it stands for the target time */
	int bp_time_offset;
	/*! break point file positon in bytes */
	unsigned int bp_file_offset;
	/*! auxiliary information for resuming break point */
	int bp_info_ext;
} as_bp_info_t;

/*!
 * \brief
 *      decoding frame information by audio decoder
 */
typedef struct
{
	/* start address of current frame data */
	void *addr;
	/* length of current frame data */
	int len;
	/* bit width of data unit */
	int sample_size;
	/* status of current frame, like data lost status when decoding BT stream */
	int status;
} as_dec_frame_info_t;

/*!
 * \brief
 *      decoding information by audio decoder
 */
typedef struct
{
	/*! [OUTPUT]: decoder status. 0: normal, otherwise error */
	int status;
	/*! [OUTPUT]: current decoding time in ms */
	int cur_time;
	/*! [OUTPUT]: current decoding bitrate in kbps */
	int cur_bitrate;
	/*! [OUTPUT]: current energy */
	int cur_energy;
	/*! [OUTPUT]: address of decoding output pcm structure. set by caller, filled by decoder */
	asout_pcm_t *aout;
	/*! [OUTPUT]: current decoding file positon in bytes */
	unsigned int cur_file_offset;
	/*! [OUTPUT]: length of decoding consumed data in bytes */
	int bytes_used;
	/*! [OUTPUT]: break point infomation corresponding to current decoding time */
	as_bp_info_t as_bp_info;

	/*! [OUTPUT]: reserved */
	void *param;
} as_decode_info_t;


/** audio decoder ops prototype */
typedef int (*as_decoder_ops_t)(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);


/**
 * @brief check real audio format
 *
 * This routine provides checking audio format
 *
 * @param storage_io pointer of storage io
 * @extension buffer (require 8 bytes) to store format extension, all lower case, like mp3, wav, flac, etc.
 *
 * @return 0 if succeed, others failed
 */
int as_decoder_format_check(void *storage_io, char *extension, char *share_buf_1k);
int as_decoder_ops_aac(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_act(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_ape(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_cvsd(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_flac(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_mp3(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_pcm(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_sbc(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_wav(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);
int as_decoder_ops_wma(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);


/*******************************************************************************
 * actions encoder
 ******************************************************************************/

/**  encoder return value enum */ 
typedef enum
{
    AE_RET_UNEXPECTED = -7,///< unkown expected
    AE_RET_LIBLOAD_ERROR,///< load library failed
    AE_RET_LACK_OF_PCM_DATA,///< lack of pcm data
    AE_RET_ENCODER_ERROR,///< encoder error
    AE_RET_PARAMETER_ERROR,///< parameter error
    AE_RET_OUTOFMEMORY,///< out of memory
    AE_RET_UNSUPPORTED,///< format not support
    AE_RET_OK,///< success
    AE_RET_DATAOVERFLOW,///< data over flow
    AE_RET_OUTOFDATA///< out of data
} asenc_ret_t;


/**  encoder cmd enum */ 
typedef enum
{
    AE_CMD_OPEN = 0,
    AE_CMD_CLOSE,
    AE_CMD_SET_PARA,
    AE_CMD_FRAME_ENCODE,
    AE_CMD_GET_FHDR,
    AE_CMD_MEM_REQUIRE,
    AE_CMD_UPDATE_BITRATE
} asenc_ops_cmd_t;

/**  codec mem info */ 
typedef struct
{    
    int global_buf_len[3]; ///< codec global buf len array ,up to three memory buf
    int share_buf_len[3]; ///< codec share buf len array,up to three memory buf
    void* param; ///< reserved
}as_mem_info_t;

/** audio encoder ops prototype */
typedef int (*as_encoder_ops_t)(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);


/**
 * @brief cvsd encoder operation
 *
 * This routine provides cvsd encoder operation
 *
 * @param hnd  handle of cvsd encoder
 * @param cmd  operation cmd, type of asenc_ops_cmd_t
 * @param args args of encoder parama addr
 *
 * @return type of asenc_ret_t
 */
int as_encoder_ops_cvsd(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);
int as_encoder_ops_mp2(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);
int as_encoder_ops_opus(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);
int as_encoder_ops_pcm(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);
int as_encoder_ops_sbc(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);
int as_encoder_ops_wav(void *hnd, asenc_ops_cmd_t cmd, unsigned int args);


/*******************************************************************************
 * actions parser
 ******************************************************************************/

/**  parser return value enum */
typedef enum
{
    AP_RET_UNEXPECTED = -3,///< unexpected error
    AP_RET_OUTOFMEMORY,///< not enough memory
    AP_RET_UNSUPPORTED,///< unsupported format
    AP_RET_OK = 0,///< ok
    AP_RET_ENDFILE///< end of file
} asparse_ret_t;

/** audio parser cmd */
typedef enum
{
    AP_CMD_OPEN = 0,
    AP_CMD_CLOSE,
    AP_CMD_PARSER_HEADER,
    AP_CMD_GET_CHUNK,
    AP_CMD_SEEK,
    AP_CMD_EX_OPS,
    AP_CMD_FORCE_ENDFILE,
} asparse_ex_ops_cmd_t;

/**  argument for AP_CMD_OPEN */ 
typedef struct
{
    void *storage_io;///< provided to access the raw stream,pointer to storage_io_t
    void *evtbuf;///< struct acts_ringbuf, which store request/feedback from codec
} asparse_param_t;

/**  music information by audio parser, and argument of cmd AP_CMD_PARSER_HEADER */
typedef struct
{
    char extension[8];///< format extension, upper case, like "COOK"
    int max_chunksize;///< maximum chunk size in bytes
    int total_time;///< total time in milliseconds
    int avg_bitrate;///< average bitrate in kbps
    int sample_rate;///< sample rate in Hz
    int channels;///< channels
    void *buf;///<  parser specific information
    int buf_len; ///<  length of parser specific information 
    int hdr_len;///< file head length
    int sample_bits;///< bitspersample
} asparse_info_t;

/**   parser cmd AP_CMD_GET_CHUNK argument */
typedef struct
{
    unsigned char *outbuf;///< chunk buffer
    unsigned short chunk_bytes;
    short  chunk_rest;
    int chunk_start_time;///< chunk seek information
    int chunk_start_offset;
} asparse_bs_info_t;

/**   parser cmd AP_CMD_SEEK argument */
typedef struct
{
    int time_offset;///< decide the seek possiton
    int origin;
    int chunk_start_time;//< store the feedback of parser lib according to the seek position
    int file_offset_for_time_offset; ///< used to accelerate the seeking;speed >= 0, valid file offset, can be used to speed up seeking; speed <0, invalid file offset; measured in bytes
} asparse_seek_info_t;

#define AP_SEEK_SET    0
#define AP_SEEK_CUR    1
#define AP_SEEK_END    2

#define AP_TELL_CUR    0
#define AP_TELL_END    1

/** audio parser ops prototype */
typedef int (*as_parser_ops_t)(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);
/** 
* parser interface for ape/flac/mp3/wav/wma/a13
* @param[in]   hnd     handle of parser
* @param[in]   cmd     parser command
* @param[in]   args    argument for cmd
* @return      AP_RET_OK,succeeded,others,failed
*/
int as_parser_ops_ape(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);
int as_parser_ops_flac(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);
int as_parser_ops_mp3(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);
int as_parser_ops_wav(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);
int as_parser_ops_w13(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);
int as_parser_ops_a13(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);



/**  argument for mcu codec init AD_CMD_OPEN and AE_CMD_OPEN */
typedef struct
{
    int  global_buf_len[3]; ///< codec global buf len array corresponding to global_buf_addr[3],up to three memory buf
    char* global_buf_addr[3]; ///< codec global buf addr array allocated by app,need 4 bytes align
    int share_buf_len[3]; ///< codec share buf len array corresponding to share_buf_addr[3],up to three memory buf
    char* share_buf_addr[3]; ///< codec share buf addr array allocated by app,need 4 bytes align
    void* hnd; ///< codec handle returned by codec
    void* param; ///< codec special param pointer
    int output_bps; ///< Decoder output bits,value[16,24 or 32]

    /*parameters for encoder only*/
    int sub_format; ///<  audio coded sub format
    int samplerate;
    int bitrate;
    short samples; ///< samples for one channel
    short channels; ///< channels of input pcm data
    short channels_out; ///< channels of encoded output
    short sample_bits; ///< bitspersample of input pcm data, value:[8,16 ,24 or 32]
    short frac_bits; ///< frac bits of input sample,value:[0,8 or 16]
}ascodec_param_t;

/**  argument for mcu encoder frame process */
typedef struct
{
    asin_pcm_t asin_pcm; ///< input pcm data type
    asout_bs_t asout_bs; ///< output bitstream data type
    void* param; ///< encoder frame process special param pointer
}asenc_frame_info_t;

/**  argument for mcu decoder frame process */
typedef struct
{
    asin_bs_t asin_bs; ///< input bitstream data type
    asout_pcm_t asout_pcm; ///< output pcm data type
    void* param; ///< decoder frame process special param pointer
}asdec_frame_info_t;

#include "lib_k1_act4_d.h"

#endif /* __AS_AUDIO_CODEC_H__ */
