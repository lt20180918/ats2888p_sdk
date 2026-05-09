#include "bt_manager_internal.h"
#include "pawr/btmgr_tws_pawr.h"

void bt_manager_tws_init(void)
{
#ifdef CONFIG_BT_PAWR
	tws_pawr_init();
#endif
}

void bt_manager_tws_deinit(void)
{
#ifdef CONFIG_BT_PAWR
	tws_pawr_deinit();
#endif
}


