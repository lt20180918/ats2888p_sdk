#include "btsrv_timer.h"
#include "bt_status.h"
extern bt_status_t btsrv_main_send_message_by_timer(void* param);

void  btsrv_srv_timer_handler(bt_timer_handle_t handle, void* user_data)
{
	btsrv_main_send_message_by_timer(user_data);
}

bt_status_t btsrv_timer_message_receive_dispatch(void *ptr)
{
	btsrv_timer_param_t* param = (btsrv_timer_param_t*)ptr;
	if (param && param->handler) {
		param->handler(param->user_data);
	}
	return BT_STATUS_SUCCESS;
}

bt_timer_handle_t  btsrv_timer_create(btsrv_timer_param_t* param)
{
	return bt_timer_create(btsrv_srv_timer_handler, param);
}
