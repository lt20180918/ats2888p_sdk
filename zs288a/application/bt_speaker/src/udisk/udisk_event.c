#include"udisk.h"

void udisk_input_event_msg_proc(struct app_msg *msg)
{
    switch (msg->cmd){


        default:
        break;
    }
}

/*
 bool udisk_key_event_handle(int key_event, int event_stage)
{
    struct app_msg new_msg = {0};

    if (event_stage == KEY_EVENT_PRE_DONE) { //【local_key_lock】
        return false;
    }

    if(udisk_get_status() == UDISK_STATUS_RUNNING){
		//ACT_LOG_ID_INF(ALF_STR_udisk_key_event_handle__UDISK_BUSY, 0);
		SYS_LOG_INF("UDISK busy.\n");		//USB正忙，无法处理按键
        return true;
    }

	if(key_event != (KEY_MENU | KEY_TYPE_SHORT_UP)){
	    return true;
	}
    else{
        new_msg.reserve= 0;
        new_msg.type = MSG_INPUT_EVENT;
        new_msg.cmd = MSG_SWITCH_APP;
        new_msg.ptr= NULL;
        send_async_msg(APP_ID_MAIN, &new_msg);//change to next app
        return true;
    }
}
*/

void udisk_bt_event_proc(struct app_msg *msg)
{


}

