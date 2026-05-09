/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_TRANSFER_H
#define __ACTDBG_TRANSFER_H


#include "actdbg_backend.h"

int actdbg_stored_dump(actdbg_backend_t *handle, size_t argc, char **argv);
int actdbg_stored_erase(actdbg_backend_t *handle, size_t argc, char **argv);
int actdbg_stored_query(actdbg_backend_t *handle, size_t argc, char **argv);
int actdbg_stored_flush_enable(actdbg_backend_t *handle, size_t argc, char **argv);
int actdbg_transfer(actdbg_backend_t *handle, int file_id);

int actlog_set_level(size_t argc, char **argv);
int actlog_set_num(size_t argc, char **argv);
int actlog_get_info(size_t argc, char **argv);
int actlog_selftest(size_t argc, char **argv);

int actdump_selftest(size_t argc, char **argv);

int acttrace_selftest(size_t argc, char **argv);

void actdbg_exception_run(void);
void actdbg_exception_start(void);

#endif