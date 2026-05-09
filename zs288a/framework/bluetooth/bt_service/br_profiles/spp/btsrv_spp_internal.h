#ifndef __BTSRV_SPP_INTERNAL_H__
#define __BTSRV_SPP_INTERNAL_H__

#include "btif_spp.h"

int btsrv_spp_init(btsrv_spp_evt_callback cb);
bt_status_t btsrv_spp_send_data(uint8_t app_id, uint8_t *data, uint32_t len);

#endif /*__BTSRV_SPP_INTERNAL_H__*/
