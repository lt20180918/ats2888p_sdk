/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <string.h>
#include <zephyr/drivers/uart.h>
#include <drivers/uart_dma.h>
#include "cbuf.h"
#include <debug/actions_exception.h>
#include <linker/section_tags_acts.h>

const char* const __log_level_str[] = {
    "<?> ", "<E> ", "<W> ", "<I> ", "<D> "
};

void printk_acts(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);

	vprintk(fmt, ap);

	va_end(ap);
}

void log_acts_with_call_addr(int level, const char* fmt, ...)
{
    va_list ap;
    const char* t = fmt;

    printk_acts("%s[&%08x] ", __log_level_str[level], 
        (unsigned int)__builtin_return_address(0));

    va_start(ap, fmt);
    vprintk(fmt, ap);
    va_end(ap);

    while (*t != '\0') {
        t += 1;
    }
    
    if (t == fmt || t[-1] != '\n') {
        printk_acts("\n");
    }
}

void log_acts_with_func_name(int level, const char* func_name, const char* fmt, ...)
{
    va_list ap;
    const char* t = fmt;

    printk_acts("%s[%s] ", __log_level_str[level], func_name);

    va_start(ap, fmt);
    vprintk(fmt, ap);
    va_end(ap);

    while (*t != '\0') {
        t += 1;
    }
    
    if (t == fmt || t[-1] != '\n') {
        printk_acts("\n");
    }
}



