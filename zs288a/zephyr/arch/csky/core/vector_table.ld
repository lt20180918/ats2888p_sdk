/*
 * Copyright (c) 2019 - 2020 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 */

_vector_start = .;
KEEP(*(.exp_table))
KEEP(*(".exp_table.*"))
_vector_end = .;
