#ifndef __BTSRV_BASE_INTERNAL_H__
#define __BTSRV_BASE_INTERNAL_H__

bt_status_t btsrv_base_start(void);
bool btsrv_base_is_init(void);

bt_status_t btsrv_main_task_init(void);
bt_status_t btsrv_main_task_deinit(void);

#endif /*__BTSRV_BASE_INTERNAL_H__*/

