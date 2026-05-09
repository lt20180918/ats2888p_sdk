/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "components.h"
#include <zephyr/init.h>
#include <debug/actions_exception.h>

void actlog_enable_flush_panic(void);

void actdbg_crash_dump(unsigned int reason, const void *esf)
{
#ifdef CONFIG_ACTLOG_TEST
	actlog_enable_flush_panic();
#endif

#ifdef CONFIG_ACTLOG2
	actdbg_exception_run();
#endif

#ifdef CONFIG_ACTDUMP_TEST
	printk("----ramdump---\n");
	actdump_sys_dump(0, esf);
#endif
}

CRASH_DUMP_REGISTER(actdbg_dump, 1) =
{
	.dump = actdbg_crash_dump,
};
