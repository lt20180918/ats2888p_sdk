/*
 * Copyright (c) 2020, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __TOOL_APP_H__
#define __TOOL_APP_H__

/**
 * @brief initialize pc tool
 *
 * This routine provides initialize pc tool. After that, pc tools become usable.
 *
 * @return 0 if succeed, otherwise failed.
 */
int tool_init(void);


/**
 * @brief deinitialize pc tool
 *
 * This routine provides deinitialize pc tool. After that, pc tools become unusable.
 */
int tool_deinit(void);


#endif /* __TOOL_APP_H__ */
