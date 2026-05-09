#include "ap_autotest_rf_rx.h"
#include "mp_btc.h"
#include "fcc_test_inner.h"

#define MP_BTC_NAME "mp_btc.bin"

static const char *mp_bt_get_bt_bin_name(void)
{
	return "mp_btc.bin";
}

void mp_bt_load_bt_bin(void)
{
	atf_dir_t dir;
	int ret_val;
	const char *mp_bt_name = mp_bt_get_bt_bin_name();
	
	att_printf("mp_bt_load_bt_bin:%s\n", mp_bt_name);
	ret_val = read_atf_sub_file(NULL, 0x10000, (const u8_t *)mp_bt_name, 0, -1, &dir);
	if (ret_val <= 0) {
		LOG_I("read_file %s fail(%d), quit!\n", mp_bt_name, ret_val);
	}
	LOG_I("Load BTC code finish!\n");
}

void mp_btc_init(void)
{
	int ret;

	memset(&global_ft_env_var, 0, sizeof(global_ft_env_var));
	global_ft_env_var.ft_udelay = self->api->udelay;
	global_ft_env_var.ft_mdelay = self->api->k_sleep;
	global_ft_env_var.ft_printf = att_printf;
	global_ft_env_var.ft_get_time_ms = self->api->k_uptime_get;
	global_ft_env_var.ft_load_fcc_bin = mp_bt_load_bt_bin;
	ret = fcc_test_main(FCC_BT_ATT_MODE, NULL, NULL);
	if (ret) {
		LOG_E("mp_btc_init failed\n");
	}	
}

void mp_btc_deinit(void)
{
	int ret;

	ret = fcc_test_deinit();
	if (ret) {
		LOG_E("mp_btc_deinit failed\n");
	}
}
