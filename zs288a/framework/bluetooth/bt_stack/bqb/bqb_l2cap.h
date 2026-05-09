/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief l2cap bqb test
 */
#ifndef __BQB_L2CAP_H__
#define __BQB_L2CAP_H__

#include <bt_osal/shell.h>

/*L2CAP Cases*/
int bqb_l2cap_test_command_handler(const struct shell *shell, size_t argc, char *argv[]);

#endif
