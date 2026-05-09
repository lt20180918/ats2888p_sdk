/**
* @file lib_k1_mp3_p.h  
* @brief Header of MP3 parser
* @author Longfei Shu
* @date 2024-08-30 
* @version 1.0 
* @par Copyright (c): 2014-2024 Actions Technology Co., Ltd.
*/
#ifndef _LIB_K1_MP3_P_H_
#define _LIB_K1_MP3_P_H_

#include "audio_codec.h"

/** 
* Discription of as_parser_ops_mp3
* @param[in]   hnd    parser handle
* @param[in]   cmd    parser command
* @param[in]   args    parser argument
* @return      0:succeeded; !=0:failed;
* @code
* asparse_param_t asparse_param;
* storage_io_t storage_io_global;
* asparse_param.storage_io = &storage_io_global;
* void *mp3par_handle = NULL;
* ret = as_parser_ops_mp3(&mp3par_handle, AP_CMD_OPEN, &asparse_param);
* asparse_info_t asparse_info;
* ret = as_parser_ops_mp3(mp3par_handle, AP_CMD_PARSER_HEADER, &asparse_info);
* asparse_bs_info_t asparse_bs_info;
* ret = as_parser_ops_mp3(mp3par_handle, AP_CMD_GET_CHUNK, &asparse_bs_info);
* @endcode
*/
int as_parser_ops_mp3(void *hnd, asparse_ex_ops_cmd_t cmd, unsigned int args);

#endif//_LIB_K1_MP3_P_H_

