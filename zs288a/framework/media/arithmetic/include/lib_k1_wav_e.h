/**
* @file lib_k1_wav_e.h  
* @brief Header of WAV encoder
* @author Longfei Shu
* @date 2024-08-23 
* @version 1.0 
* @par Copyright (c): 2014-2024 Actions Technology Co., Ltd.
*/
#ifndef _LIB_K1_WAV_E_H_
#define _LIB_K1_WAV_E_H_

typedef enum
{
	WAVENC_LINEPCM_FORMAT = 0x1,
	WAVENC_AULAW_FORAMT   = 0x6,
	WAVENC_IMAADPCM_FORMAT = 0x11,
} wavenc_audio_format_t;

#endif//_LIB_K1_WAV_E_H_

