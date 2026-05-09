#ifndef __BTSRV_BR_INQUIRY_H__
#define __BTSRV_BR_INQUIRY_H__
#include "btif_br_conn.h"


int btsrv_br_inquiry_enable(btsrv_br_conn_inquiry_param_t* param);
int btsrv_br_inquiry_disable(void);

#endif