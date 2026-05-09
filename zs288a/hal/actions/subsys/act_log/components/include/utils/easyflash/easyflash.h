/*
 * This file is part of the EasyFlash Library.
 *
 * Copyright (c) 2014-2019, Armink, <armink.ztl@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * 'Software'), to deal in the Software without restriction, including
 * without limitation the rights to use, copy, modify, merge, publish,
 * distribute, sublicense, and/or sell copies of the Software, and to
 * permit persons to whom the Software is furnished to do so, subject to
 * the following conditions:
 *
 * The above copyright notice and this permission notice shall be
 * included in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED 'AS IS', WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
 * IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY
 * CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
 * TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
 * SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Function: It is an head file for this library. You can see all be called functions.
 * Created on: 2014-09-10
 */


#ifndef EASYFLASH_H_
#define EASYFLASH_H_

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include "ef_cfg.h"
#include "ef_def.h"
#include "actdbg_storage_port.h"

#ifdef __cplusplus
extern "C" {
#endif

#ifdef EF_USING_LOG

/* ef_log.c */
EfErrCode ef_log_init(actdbg_stg_t *ctx);
EfErrCode ef_log_read(actdbg_stg_t *ctx, size_t index, uint32_t *log, size_t *read_size);
EfErrCode ef_log_write(actdbg_stg_t *ctx, const uint32_t *log, size_t size);
EfErrCode ef_log_clean(actdbg_stg_t *ctx);
size_t ef_log_get_used_size(actdbg_stg_t *ctx);
#endif

/* ef_port.c */
EfErrCode ef_port_read(const struct actdbg_stgdev_reg *stgdev_reg, uint32_t addr, uint32_t *buf, size_t size);
EfErrCode ef_port_erase(const struct actdbg_stgdev_reg *stgdev_reg, uint32_t addr, size_t size);
EfErrCode ef_port_write(const struct actdbg_stgdev_reg *stgdev_reg, uint32_t addr, const uint32_t *buf, size_t size);
void ef_port_env_lock(void);
void ef_port_env_unlock(void);
void ef_log_debug(const char *file, const long line, const char *format, ...);
void ef_log_info(const char *format, ...);
void ef_print(const char *format, ...);

#ifdef __cplusplus
}
#endif

#endif /* EASYFLASH_H_ */
