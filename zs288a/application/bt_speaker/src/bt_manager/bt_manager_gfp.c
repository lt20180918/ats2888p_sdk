#define SYS_LOG_NO_NEWLINE
#define SYS_LOG_DOMAIN "bt manager"

#include "bt_manager_internal.h"

extern int gfp_ble_stream_init(void);
extern void account_key_clear(void);
extern uint8_t gfp_service_data_get(uint8_t *data);

int bt_manager_gfp_init(void)
{
	gfp_ble_stream_init();
	return 0;
}

int bt_manager_gfp_deinit(void)
{
	//TODO

	return 0;
}

int bt_manager_gfp_account_key_clear(void)
{
	account_key_clear();
	return 0;
}

int bt_manager_gfp_account_data_get(unsigned char* data)
{
	return gfp_service_data_get(data);
}
