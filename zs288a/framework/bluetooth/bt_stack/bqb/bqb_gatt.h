/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief gatt bqb test
 */
#ifndef __BQB_GATT_H__
#define __BQB_GATT_H__
#include <bt_osal/shell.h>

int bqb_gatt_test_command_handler(const struct shell *shell, size_t argc, char *argv[]);
#endif
