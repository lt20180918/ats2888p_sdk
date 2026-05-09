#ifndef __BTSRV_PTS_H__
#define __BTSRV_PTS_H__

#include <zephyr/shell/shell.h>

#include "btif_base.h"
#include "bt_debug.h"
#include "btif_br_conn.h"
#include <acts_bluetooth/bluetooth.h>

typedef int (*btsrv_pts_subcmd_handler)(size_t argc, char* argv[]);

typedef struct {
	const char* name;
	btsrv_pts_subcmd_handler handler;
} btsrv_pts_subcmd_t;

#endif
