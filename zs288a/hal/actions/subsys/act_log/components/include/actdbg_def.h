/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_DEF_H
#define __ACTDBG_DEF_H

#define ACTDBG_ERR_NOMEM    1
#define ACTDBG_ERR_INVAL    2
#define ACTDBG_ERR_READY    3
#define ACTDBG_ERR_BUSY     4
#define ACTDBG_ERR_IO       5
#define ACTDBG_ERR_NOSYS    6
#define ACTDBG_ERR_EXIST    7
#define ACTDBG_ERR_EMPTY    8

#define ACTDBG_ROUND_UP(x, align)                                   \
	(((unsigned long)(x) + ((unsigned long)(align) - 1)) & \
	 ~((unsigned long)(align) - 1))

#define ACTDBG_MIN(a, b) (((a) < (b)) ? (a) : (b))
#define ACTDBG_MAX(a, b) (((a) > (b)) ? (a) : (b))



#endif /* __ACTDBG_DEF_H */
