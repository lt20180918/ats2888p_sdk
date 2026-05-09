/**
* @file lib_k1_act4_d.h  
* @brief Header of ACT4 decoder
* @author Longfei Shu
* @date 2024-11-11 
* @version 1.0 
* @par Copyright (c): 2014-2024 Actions Technology Co., Ltd.
*/
#ifndef _LIB_K1_ACT4_D_H_
#define _LIB_K1_ACT4_D_H_

//#include "audio_codec.h"

/**  parser_act4_t */
typedef struct
{
    int samplerate;///<  pcm samplerate
    int bitrate;///<  bitrate
    short channels;///<  pcm channels
} parser_act4_t;

/** 
* Discription of as_decoder_ops_wav
* @param[in]   hnd    decoder handle
* @param[in]   cmd    decoder command
* @param[in]   args    decoder argument
* @return      0:succeeded; !=0:failed;
* @code
* ascodec_param_t act4dec_init_info;
* void *act4dec_handle = NULL;
* in 16kHz16bit1ch -> out 48kHz16bit1ch 帧长120sample globalbuf0大小36char globalbuf1大小115int inputbuf大小10short outbuf/sharebuf大小120short
* in 24kHz16bit1ch -> out 48kHz16bit1ch 帧长80sample  globalbuf0大小36char globalbuf1大小114int inputbuf大小10short outbuf/sharebuf大小80short
* in 48kHz16bit1ch -> out 48kHz16bit1ch 帧长40sample  globalbuf0大小36char globalbuf1大小40int  inputbuf大小10short outbuf/sharebuf大小40short
* ret = as_decoder_ops_act4(0, AD_CMD_OPEN, &act4dec_init_info);
* act4dec_handle = act4dec_init_info.handel;
* act4dec_frame_info_t act4dec_frame_info;
* ret = as_decoder_ops_act4(act4dec_handle, AD_CMD_FRAME_PROCESS, &act4dec_frame_info);
* @endcode
*/
asdec_ret_t as_decoder_ops_act4(void *hnd, asdec_ex_ops_cmd_t cmd, unsigned int args);

#endif//_LIB_K1_ACT4_D_H_

