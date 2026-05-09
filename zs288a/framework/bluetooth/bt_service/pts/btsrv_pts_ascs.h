#ifndef __BTSRV_PTS_ASCS_H__
#define __BTSRV_PTS_ASCS_H__

#include "btsrv_pts_common.h"
#include "btif_le_audio.h"
void btsrv_pts_ascs_callback(btsrv_audio_event_e event, void *data, int size);

int btsrv_pts_ascs_command_handler(const struct shell *shell, size_t argc, char *argv[]);

#endif /*__BTSRV_PTS_ASCS_H__*/



