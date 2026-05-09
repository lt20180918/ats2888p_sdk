#ifndef __BTSRV_AVRCP_INTERNAL_H__
#define __BTSRV_AVRCP_INTERNAL_H__

#include "btsrv_inner.h"

#include "btif_avrcp.h"
#include "btsrv_avrcp.h"
#include <acts_bluetooth/host_interface.h>
#include <btif_base.h>


/** avrcp device state */
typedef enum {
	BTSRV_AVRCP_PLAYSTATUS_STOPPED,
	BTSRV_AVRCP_PLAYSTATUS_PAUSEED,
	BTSRV_AVRCP_PLAYSTATUS_PLAYING,
} btsrv_avrcp_state_e;


typedef struct {
	uint16_t acl_handle;
	uint32_t media_attr_id_mask;
} btsrv_avrcp_get_element_attr_param_t;

bt_status_t btsrv_avrcp_init(btsrv_avrcp_init_t* param, btsrv_avrcp_evt_callback cb);
int btsrv_avrcp_deinit(void);
btsrv_avrcp_play_status_t btsrv_avrcp_get_current_play_status(uint16_t acl_handle);

#endif
