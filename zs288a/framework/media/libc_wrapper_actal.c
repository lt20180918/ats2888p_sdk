/*
 * Copyright (c) 2023 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/* libc wrapper for actal libs */

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <limits.h>
#include <errno.h>
#include <ctype.h>
#include <sys/types.h>

void* actal_memcpy(void *dest, const void *src, unsigned int count)
{
	return memcpy(dest, src, count);
}

void* actal_memset(void * s, int c, unsigned int count)
{
	return memset(s, c, count);
}

int actal_memcmp(const void *str1, const void *str2, int n)
{
	return memcmp(str1, str2, n);
}

static char actal_log_cache[128];

int actal_printf(const char *fmt, ...)
{
	va_list ap;
	int out_len;

	va_start(ap, fmt);
	out_len = vsnprintf(actal_log_cache, sizeof(actal_log_cache) - 1, fmt, ap);
	va_end(ap);

	if (out_len > 0) {
		actal_log_cache[sizeof(actal_log_cache) - 1] = 0;
		fputs(actal_log_cache, stdout);
	}

	return out_len;
}
