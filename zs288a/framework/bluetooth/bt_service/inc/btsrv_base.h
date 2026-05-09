#ifndef __BTSRV_BASE_H__
#define __BTSRV_BASE_H__

#include "bt_status.h"

bt_status_t btsrv_base_set_system_performance(bool high);
bt_status_t btsrv_base_notify_flush_property(const char *key);

#endif