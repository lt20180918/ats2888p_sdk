/**
 *  ***************************************************************************
 *  Copyright (c) 2014-2020 Actions (Zhuhai) Technology. All rights reserved.
 *
 *  \file       soc_clock.c
 *  \brief      clock operations
 *  \author     songzhining
 *  \version    1.00
 *  \date       2020/5/9
 *  ***************************************************************************
 *
 *  \History:
 *  Version 1.00
 *       Initial release
 */

#include "sys_io.h"
#include "types.h"
#include "att_pattern_test.h"


static void eagle_clk_set(int clk_id, int enable)
{
	unsigned long reg;
	unsigned int bit;

	reg = CMU_DEVCLKEN0 + (clk_id / 32) * 4;
	bit = clk_id % 32;

	if (enable) {
		sys_clrsetbits(reg, 1 << bit, 1 << bit);
	} else {
		sys_clrsetbits(reg, 1 << bit, 0);
	}
}

void clk_enable(int clk_id)
{
	eagle_clk_set(clk_id, 1);
}

void clk_disable(int clk_id)
{
	eagle_clk_set(clk_id, 0);
}

