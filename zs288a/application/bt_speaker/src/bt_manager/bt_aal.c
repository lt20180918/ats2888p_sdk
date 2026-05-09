#define SYS_LOG_DOMAIN "bt aal"

#include <os_common_api.h>
//#include <bt_osal/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define PRINT_WEAK_FUNC() do{ SYS_LOG_WRN("Weak function");}while(0);

int __weak bt_manager_aal_tws_prepare_sel_channel
(
    int tws_pair_search, 
    int* local_ch, int* remote_ch)
{
    PRINT_WEAK_FUNC();
    return 0;
}

int __weak bt_manager_aal_tws_confirm_sel_channel
(
    int local_acl_requested,
    int remote_sw_sel_dev_channel, int tws_sel_channel)
{
    PRINT_WEAK_FUNC();
    return 0;
}

int __weak bt_manager_aal_tws_sync_app_status_info(void* param)
{  
	PRINT_WEAK_FUNC();
	return 0;
}

