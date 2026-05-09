/*
 * Copyright (c) 2023 Google Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/drivers/flash.h>

enum acts_flash_ex_ops {
	/*
	 * acts nor write protection .
	 * Input can be (uintptr_t )1 is enable  nor write protection, (uintptr_t )0 disable nor write protection .
	 * Output can be NULL if not needed.
	 */
	FLASH_ACTS_EX_OP_WP = FLASH_EX_OP_VENDOR_BASE,
	/*
	 * flush ,
	 *
	 * Input null
	 * Output  null
	 */
	FLASH_ACTS_EX_OP_FLUSH,
	/*os panic, notify flash driver*/
	FLASH_ACTS_EX_OP_OS_PANIC,
};
