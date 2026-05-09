#ifndef DIPSW_PROCESS_H
#define DIPSW_PROCESS_H

#include <input_dipsw.h>

typedef enum
{
	DIPSW_FUNC_ERROR = 0,
	DIPSW_FUNC_SYSTEM_VOL,
	DIPSW_FUNC_MIC_VOL,
	DIPSW_FUNC_GUITAR_VOL,
	DIPSW_FUNC_MIC_RVB,
	DIPSW_FUNC_MIC_BL,
	DIPSW_FUNC_MIC_HL,
	DIPSW_FUNC_FINAL,
}dipsw_func_e;

int dipsw_value_map(u16_t dipsw_code, u32_t dipsw_type);

void dipsw_init(void);

#endif