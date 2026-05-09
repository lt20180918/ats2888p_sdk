/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt service tws
 */

#if CONFIG_SNOOP_LINK_TWS
#include "btsrv_tws_snoop.h"
#else
#include "btsrv_tws_null.h"
#endif

#define CFG_BT_SHARE_TWS_MAC		"BT_SHARE_MAC"		/* Snoop tws  slave, simulate master mac address */
#define CFG_BT_AUTOCONN_TWS         "BT_AUTOCONN_TWS"

