#ifndef __BTSRV_PTS_BAP_H__
#define __BTSRV_PTS_BAP_H__

#include "btsrv_pts_common.h"

struct pts_bap_context_t {
	uint8_t bis_num;
	uint32_t broadcast_id;
	uint32_t bis_indexes;
};

int btsrv_pts_bap_command_handler(const struct shell *shell, size_t argc, char *argv[]);

#endif /*__BTSRV_PTS_BAP_H__*/


