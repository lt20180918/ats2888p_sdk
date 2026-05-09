/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief fcc test headfile.
 */

enum {
	FCC_UART_MODE = 0,
	FCC_BT_TX_MODE = 1,
	FCC_BT_RX_MODE = 2,
	FCC_BT_ATT_MODE = 3,
	FCC_BT_EXIT = 4,
};

struct ft_env_var {
	int (*ft_printf)(const char *fmt, ...);
	void (*ft_udelay)(unsigned int us);
	void (*ft_mdelay)(unsigned int ms);
	uint32 (*ft_get_time_ms)(void);
	void (*ft_load_fcc_bin)(void);
};

extern struct ft_env_var global_ft_env_var;

#define ft_udelay(us)   global_ft_env_var.ft_udelay(us)
#define ft_mdelay(ms)   global_ft_env_var.ft_mdelay(ms)
#define ft_get_time_ms()   global_ft_env_var.ft_get_time_ms()
#define ft_load_fcc_bin()   global_ft_env_var.ft_load_fcc_bin()

int fcc_test_main(uint8_t mode, uint8_t *bt_param, uint8_t *rx_report);
int fcc_test_send_cmd(uint8_t *cmd, uint8_t len, uint8_t wait_finish);
int fcc_test_get_report(uint8_t cmd, uint8_t *rx_report, uint8_t report_len);
void fcc_test_clear_rx_buf(void);
int fcc_test_deinit(void);
