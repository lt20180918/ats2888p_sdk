/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Production test main.
 */

#include "soc_atp.h"
#include "att_pattern_test.h"
#include "fcc_test_inner.h"

/******************************************
 * Define
 ******************************************/
#ifndef PASSED
#define PASSED     0
#endif
#ifndef FAILED
#define FAILED     1
#endif

//#define FT_LOG_I				LOG_I
#define FT_LOG_I(...)
//#define FT_LOG_D				LOG_D
#define FT_LOG_D(...)

#define shareram_802_m4f_base 	INTER_RAM_ADDR
#define RESET_BTHUB				RESET_ID_BTHUB

enum {
	EFUSE_OP_TYPE_POWER_VER 	= 0,
	EFUSE_OP_TYPE_RF_PGA 		= 1,
	EFUSE_OP_TYPE_AVDD_IF 		= 2,
	EFUSE_OP_TYPE_PACKAGE_ID 	= 3,
	EFUSE_OP_TYPE_HOSC_CAP 		= 4,
};

/******************************************
 * Extern function
 ******************************************/
extern void reset_assert(int rst_id);
extern void reset_deassert(int rst_id);

/******************************************
 * variable
 ******************************************/
static uint8_t fcc_test_mode;
struct ft_env_var global_ft_env_var  = {0};

static volatile unsigned int *ft_end, *ft_result;

static volatile unsigned int *cmd_reg_write;
static unsigned int *cmd_reg_write_addr, *cmd_reg_write_val;

static volatile unsigned int *cmd_reg_read;
static unsigned int *cmd_reg_read_addr, *cmd_reg_read_val;

static volatile unsigned int *cmd_efuse_write;
static unsigned int *cmd_efuse_write_addr, *cmd_efuse_write_val;

static volatile unsigned int *cmd_efuse_read;
static unsigned int  *cmd_efuse_read_addr, *cmd_efuse_read_val;

static volatile unsigned int *cmd_bt_test_end;

static volatile unsigned int *cmd_uart_write;
static unsigned int *cmd_uart_write_val;

static volatile unsigned int *cmd_uart_read;
static unsigned int *cmd_uart_read_val;

static volatile unsigned int *cmd_uart_read_nowait;
static unsigned int *cmd_uart_read_nowait_val;

static unsigned int *cmd_rf_printf, *cmd_rf_printf_addr;

#define BT_TRX_BUF_LEN		256
static uint8_t rx_bt_len;
static uint8_t rx_bt_head;
static uint8_t rx_bt_tail;
static uint8_t rx_bt_buf[BT_TRX_BUF_LEN];

static uint8_t tx_bt_head;
static uint8_t tx_bt_tail;
static uint8_t tx_bt_buf[BT_TRX_BUF_LEN];

/******************************************
 * Local function
 ******************************************/
/* num: bit0~15 Efuse operate type, bit16~31 Efuse operate index(if need) */
static uint32_t Efuse_Read_Type(uint32_t num, uint32_t *efuse_value)
{
	uint32_t ret = 0;
	uint16_t op_type, index;

	op_type = num & 0xFFFF;
	index = (num >> 16) & 0xFFFF;

	switch (op_type) {
	case EFUSE_OP_TYPE_POWER_VER:
		if (soc_atp_get_rf_calib(0, efuse_value)) {
			*efuse_value = 0;
			ret = 1;
		}
		break;
	case EFUSE_OP_TYPE_RF_PGA:
		if (soc_atp_get_rf_calib(1, efuse_value)) {
			*efuse_value = 0;
			ret = 1;
		}
		break;
	case EFUSE_OP_TYPE_AVDD_IF:
		if (soc_atp_get_rf_calib(2, efuse_value)) {
			*efuse_value = 0;
			ret = 1;
		}
		break;
	case EFUSE_OP_TYPE_PACKAGE_ID:
		if (soc_atp_get_package_info(efuse_value)) {
			*efuse_value = 0;
			ret = 1;
		}
		break;
	case EFUSE_OP_TYPE_HOSC_CAP:
		if (soc_atp_get_hosc_calib(index, efuse_value)) {
			*efuse_value = 0;
			ret = 1;
		}
		break;
	default:
		ret = 1;
		break;
	}

	return ret;
}

/* num: bit0~15 Efuse operate type, bit16~31 Efuse operate index(if need) */
static uint32_t Efuse_Write_Type(uint32_t efuse_value, uint32_t num)
{
	uint32_t ret = 1;


	uint16_t op_type, index;

	op_type = num & 0xFFFF;
	index = (num >> 16) & 0xFFFF;

	if (op_type == EFUSE_OP_TYPE_HOSC_CAP) {
		if (soc_atp_set_hosc_calib(index, (uint8_t)efuse_value)) {
			ret = 0;
		}
	}

	return ret;
}

static void share_cmd_add_init(void)
{
	ft_end = (unsigned int *)(shareram_802_m4f_base + 0*4);
	ft_result = (unsigned int *)(shareram_802_m4f_base + 1*4);
	*ft_end = 0;
	*ft_result =0;

	cmd_reg_write =(unsigned int *)(shareram_802_m4f_base + 2*4);
	cmd_reg_write_addr =(unsigned int *)(shareram_802_m4f_base + 3*4);
	cmd_reg_write_val =(unsigned int *)(shareram_802_m4f_base + 4*4);
	*cmd_reg_write = 0;

	cmd_reg_read =(unsigned int *)(shareram_802_m4f_base + 5*4);
	cmd_reg_read_addr =(unsigned int *)(shareram_802_m4f_base + 6*4);
	cmd_reg_read_val =(unsigned int *)(shareram_802_m4f_base + 7*4);
	*cmd_reg_read = 0;

	cmd_efuse_write =(unsigned int *)(shareram_802_m4f_base + 8*4);
	cmd_efuse_write_addr =(unsigned int *)(shareram_802_m4f_base + 9*4);
	cmd_efuse_write_val =(unsigned int *)(shareram_802_m4f_base + 10*4);
	*cmd_efuse_write = 0;

	cmd_efuse_read =(unsigned int *)(shareram_802_m4f_base + 11*4);
	cmd_efuse_read_addr =(unsigned int *)(shareram_802_m4f_base + 12*4);
	cmd_efuse_read_val =(unsigned int *)(shareram_802_m4f_base + 13*4);
	*cmd_efuse_read = 0;

	cmd_bt_test_end =(unsigned int *)(shareram_802_m4f_base + 14*4);
	*cmd_bt_test_end = 0;

	cmd_uart_write =(unsigned int *)(shareram_802_m4f_base + 15*4);
	cmd_uart_write_val =(unsigned int *)(shareram_802_m4f_base + 16*4);
	*cmd_uart_write = 0;

	cmd_uart_read =(unsigned int *)(shareram_802_m4f_base + 17*4);
	cmd_uart_read_val =(unsigned int *)(shareram_802_m4f_base + 18*4);
	*cmd_uart_read = 0;

	cmd_uart_read_nowait =(unsigned int *)(shareram_802_m4f_base + 19*4);
	cmd_uart_read_nowait_val =(unsigned int *)(shareram_802_m4f_base + 20*4);
	*cmd_uart_read_nowait = 0;

	cmd_rf_printf=(unsigned int *)(shareram_802_m4f_base + 1024*4);
	cmd_rf_printf_addr =(unsigned int *)(shareram_802_m4f_base + 1028*4);
	*cmd_rf_printf = 0;
}

static void fcc_trx_bt_buf_init(void)
{
	rx_bt_len = 0;
	rx_bt_head = 0;
	rx_bt_tail = 0;

	tx_bt_head = 0;
	tx_bt_tail = 0;
}

static void fcc_write_rx_bt_report(uint8_t data)
{
	rx_bt_buf[rx_bt_tail] = data;
	rx_bt_tail++;
	rx_bt_len++;
	if (rx_bt_tail >= BT_TRX_BUF_LEN) {
		rx_bt_tail = 0;
	}
}

static int fcc_read_rx_bt_report(uint8_t *data)
{
	int ret = 1;

	if (rx_bt_head != rx_bt_tail) {
		*data = rx_bt_buf[rx_bt_head];
		ret = 0;
		rx_bt_head++;
		rx_bt_len--;
		if (rx_bt_head >= BT_TRX_BUF_LEN) {
			rx_bt_head = 0;
		}
	}

	return ret;
}

static void fcc_write_tx_bt_cmd(uint8_t *data, uint8_t len)
{
	uint8_t i;

	for (i=0; i<len; i++) {
		tx_bt_buf[tx_bt_tail] = data[i];
		tx_bt_tail++;
		if (tx_bt_tail >= BT_TRX_BUF_LEN) {
			tx_bt_tail = 0;
		}
	}
}

static int fcc_read_tx_bt_cmd(uint8_t *data)
{
	int ret = 1;

	if (tx_bt_head != tx_bt_tail) {
		*data = tx_bt_buf[tx_bt_head];
		ret = 0;
		tx_bt_head++;
		if (tx_bt_head >= BT_TRX_BUF_LEN) {
			tx_bt_head = 0;
		}
	}

	return ret;
}

static int fcc_tx_bt_cmd_empty(void)
{
	if (tx_bt_head == tx_bt_tail) {
		return 1;
	} else {
		return 0;
	}
}

/* return: 0: continue process, 1: test end */
static int fcc_share_cmd_proc(void)
{
	int ret = 0;
	uint8_t data_value, cnt_times;

	if (*cmd_reg_write == 0x88888888) {
		*((REG32)(*cmd_reg_write_addr)) = *cmd_reg_write_val;
		FT_LOG_D("cmd_reg_write: 0x%x\n", *cmd_reg_write_addr );
		*cmd_reg_write = 0;
	}

	if (*cmd_reg_read == 0x88888888) {
		*cmd_reg_read_val = *((REG32)(*cmd_reg_read_addr));
		FT_LOG_D("cmd_reg_read: %x\n", *cmd_reg_read_addr);
		*cmd_reg_read = 0;
	}

	if (*cmd_uart_write == 0x88888888) {
		FT_LOG_D("cmd_uart_write: 0x%02x\n", *cmd_uart_write_val);
		fcc_write_rx_bt_report((uint8_t)(*cmd_uart_write_val));
		*cmd_uart_write = 0;
	}

	if (*cmd_uart_read == 0x88888888) {
		if (fcc_read_tx_bt_cmd(&data_value)) {
			/* Not block */
		} else {
			*cmd_uart_read_val = data_value;
			FT_LOG_D("cmd_uart_read: 0x%02x\n", *cmd_uart_read_val);
			*cmd_uart_read = 0;
		}
	}

	if (*cmd_uart_read_nowait == 0x88888888) {
		if (fcc_read_tx_bt_cmd(&data_value)) {
			data_value = 0x88;
		}

		*cmd_uart_read_nowait_val = data_value;
		*cmd_uart_read_nowait = 0;
		if(*cmd_uart_read_nowait_val != 0x88){
			FT_LOG_D("cmd_uart_read_nowait_val: 0x%02x\n", *cmd_uart_read_nowait_val);
		}
	}

	if (*cmd_efuse_write == 0x88888888) {
		FT_LOG_I("Failed, bt core cmd_efuse_write wait replace by 0x88888880\n");
	} else if (*cmd_efuse_write == 0x88888880) {
		FT_LOG_I("cmd_efuse_write addr 0x%x value 0x%x \n", *cmd_efuse_write_addr, *cmd_efuse_write_val);
		if (Efuse_Write_Type(*cmd_efuse_write_val, *cmd_efuse_write_addr)) {
			FT_LOG_I("cmd_efuse_write failed addr 0x%x value 0x%x \n", *cmd_efuse_write_addr, *cmd_efuse_write_val);
		}
		*cmd_efuse_write = 0;
	}

	if (*cmd_efuse_read == 0x88888888) {
		FT_LOG_I("Failed, bt core cmd_efuse_read wait replace by 0x88888880\n");
	} else if (*cmd_efuse_read == 0x88888880) {
		if (Efuse_Read_Type(*cmd_efuse_read_addr, cmd_efuse_read_val)) {
			FT_LOG_I("cmd_efuse_read failed addr 0x%x value 0x%x\n", *cmd_efuse_read_addr, *cmd_efuse_read_val);
		} else {
			FT_LOG_I("cmd_efuse_read addr 0x%x value 0x%x\n", *cmd_efuse_read_addr, *cmd_efuse_read_val);
		}
		*cmd_efuse_read = 0;
	}

	if (*cmd_rf_printf == 0x88888888) {
		FT_LOG_I("cmd_rf_printf %s\n", (const char *)cmd_rf_printf_addr);
		*cmd_rf_printf = 0;
	}

	if (*cmd_bt_test_end == 0x88888888) {
		FT_LOG_I("cmd_bt_test_end\n");
		*cmd_bt_test_end = 0;

		/* Wait test end rsp */
		cnt_times = 0;
		while (cnt_times < 100) {
			if (*cmd_uart_write == 0x88888888) {
				FT_LOG_D("cmd_uart_write: 0x%02x\n", *cmd_uart_write_val);
				fcc_write_rx_bt_report((uint8_t)(*cmd_uart_write_val));
				*cmd_uart_write = 0;
				break;
			}
			ft_udelay(100);
			cnt_times++;
		}
		ret = 1;
	}

	return ret;
}

//#define FCC_DEBUG_DUMP_REG	1

#ifdef FCC_DEBUG_DUMP_REG
static void fcc_test_dump_reg(void)
{
	uint32 addr, i;

	FT_LOG_I("fcc_debug_dump_reg\n");

	FT_LOG_I("CMU DIGITAL\n");
	for (i=0; i<70; i++) {
		addr = 0x40001000 + 4*i;
		FT_LOG_I("addr 0x%x = 0x%x\n", addr, *((REG32)(addr)));
	}

	FT_LOG_I("CMU ANALOG\n");
	for (i=0; i<30; i++) {
		addr = 0x40000100 + 4*i;
		FT_LOG_I("addr 0x%x = 0x%x\n", addr, *((REG32)(addr)));
	}

	FT_LOG_I("PMUVDD\n");
	for (i=0; i<19; i++) {
		addr = 0x40004000 + 4*i;
		FT_LOG_I("addr 0x%x = 0x%x\n", addr, *((REG32)(addr)));
	}

	FT_LOG_I("PMUSVCC\n");
	for (i=0; i<9; i++) {
		addr = 0x40004100 + 4*i;
		FT_LOG_I("addr 0x%x = 0x%x\n", addr, *((REG32)(addr)));
	}
}
#endif

static int fcc_test_loop(uint8_t *bt_param, uint8_t *rx_report)
{
	uint8_t tx_cmd;

#ifdef FCC_DEBUG_DUMP_REG
	fcc_test_dump_reg();
#endif

	/* Init HOSC first, default value */
	sys_write32(0x5, HOSCLDO_CTL);
	sys_write32((0x0a01717b|(0x5b<<17)), HOSC_CTL);

	*((REG32)(RMU_MRCR0)) &= (~(1<<RESET_ID_BTHUB));
	ft_udelay(10);

	share_cmd_add_init();

	//bt rom/ram clock source cpu
	*((REG32)(CMU_MEMCLKSRC1)) &= ~(0x1<<8);
	ft_udelay(5);

    *((REG32)(CMU_MEMCLKEN0)) = 0xffffffff;
	*((REG32)(CMU_MEMCLKEN1)) = 0xffffffff;
	//*((REG32)(CMU_MEMCLKSRC0)) = 0x0;
	//*((REG32)(CMU_MEMCLKSRC1)) = 0x0;

	*((REG32)(MEMORY_CTL)) |= 0x1<<4;   			// bt cpu boot from btram0


	// disable btcore
	reset_assert(RESET_BTHUB);
	ft_udelay(10);

	ft_load_fcc_bin();

	ft_udelay(5);
	/******************for BT*********************************************/
	//BT clk enable
	*((REG32)(CMU_DEVCLKEN0)) |= (1<<29);
	*((REG32)(CMU_DEVCLKEN0)) |= (1<<28);
	*((REG32)(CMU_DEVCLKEN0)) |= (1<<26);
	*((REG32)(CMU_DEVCLKEN0)) |= (1<<25);
	*((REG32)(CMU_DEVCLKEN0)) |= (1<<24);
	*((REG32)(CMU_S1CLKCTL)) |=(1<<1);
	*((REG32)(CMU_S1CLKCTL)) |=(1<<0);

	*((REG32)(CMU_S1BTCLKCTL)) |=(1<<1);
	*((REG32)(CMU_S1BTCLKCTL)) |=(1<<0);

	//------
	*((REG32)(CMU_MEMCLKSRC0)) |= (2<<9)\
	                           | (2<<11)\
	                           | (2<<13)\
	                           | (2<<15)\
	                           | (2<<17);
	*((REG32)(CMU_MEMCLKSRC1)) |= (1<<8);

#if 0
	/***************************************************************/
	ft_udelay(5);
	*((REG32)(JTAG_CTL)) = 0;	//disable m4f ejtag
	*((REG32)(JTAG_CTL)) |= (0x0<<JTAG_CTL_BTSWMAP_SHIFT);	//gpio14/15
	// *((REG32)(JTAG_CTL)) |= (0x01<<JTAG_CTL_BTSWMAP_SHIFT);	//gpio28/29
	// *((REG32)(JTAG_CTL)) |= (0x02<<JTAG_CTL_BTSWMAP_SHIFT);	//gpio61/62
	// *((REG32)(JTAG_CTL)) |= (0x03<<JTAG_CTL_BTSWMAP_SHIFT);	//gpio75/76
	*((REG32)(JTAG_CTL)) |= (1<<JTAG_CTL_BTSWEN);	//enable JTAG for simulation
	*((REG32)(JTAG_CTL)) |= (0x0<<JTAG_CTL_SWMAP_SHIFT);  //gpio28/29
	*((REG32)(JTAG_CTL)) |= (0x3<<JTAG_CTL_SWMAP_SHIFT);  //gpio75/76
	*((REG32)(JTAG_CTL)) |= (1<<JTAG_CTL_SWEN);
#endif

	ft_udelay(100);

	//re-enable btcore
	reset_deassert(RESET_BTHUB);

	fcc_trx_bt_buf_init();

	/* Make bt core init and notify cpu exit loop */
	tx_cmd = 0xFA;					/* #define K_CMD_EXIT                 0xfa */
	fcc_write_tx_bt_cmd(&tx_cmd, 1);

	while(1) {
		if (fcc_share_cmd_proc()) {
			break;
		}

		*((REG32)(WD_CTL)) |= (1 << 0); //feed
	}

	return PASSED;
}

/*************************************************
* Description:  fcc test function entry
* Input: mode	3--bt att mode, for att test   Only for att
* Return:  0:success; 1:failed
****************************************************/
int fcc_test_main(uint8_t mode, uint8_t *bt_param, uint8_t *rx_report)
{
	int ret;

	if (global_ft_env_var.ft_load_fcc_bin == NULL) {
		return FAILED;
	}

	if ((global_ft_env_var.ft_printf == NULL) ||
		(global_ft_env_var.ft_udelay == NULL) ||
		(global_ft_env_var.ft_mdelay == NULL) ||
		(global_ft_env_var.ft_get_time_ms == NULL)) {
		return FAILED;
	}

	fcc_test_mode = mode;

	FT_LOG_I("\nVer1.0.000-BT FCC (build %s %s)\n", __DATE__, __TIME__);
	FT_LOG_I("FCC Test Mode: %d\n", fcc_test_mode);
	if (fcc_test_mode == FCC_BT_ATT_MODE) {
		FT_LOG_I("FCC prodution test ATT mode\n");
	} else {
		return FAILED;
	}
	//hosc_adjust_cap();		/* sdk or att will set cap */

	ret = fcc_test_loop(bt_param, rx_report);
	return ret ? FAILED : PASSED;
}

/*************************************************
* Description:  fcc test send cmd and parameter, only use in BT_ATT_MODE
* Input: cmd    buffer store command and paremeter;
* Input: len       command and paremeter length;
* Input: wait_finish  1: wait cmd send finish, 0: not wait;
* Return:  0:success; 1:failed
****************************************************/
int fcc_test_send_cmd(uint8_t *cmd, uint8_t len, uint8_t wait_finish)
{
	uint8_t i, value, tx_cmd;
	uint32_t report_timeout_us = 0;
	int ret = PASSED;

	if (fcc_test_mode != FCC_BT_ATT_MODE) {
		return FAILED;
	}

	fcc_trx_bt_buf_init();
	fcc_write_tx_bt_cmd(cmd, len);
	for (i=0; i<len; i++) {
		FT_LOG_I("FCC send cmd 0x%x\n", cmd[i]);
	}

	if (wait_finish) {
		tx_cmd = 0xFA;					/* #define K_CMD_EXIT                 0xfa */
		fcc_write_tx_bt_cmd(&tx_cmd, 1);
	} else {
		ft_udelay(500);
		goto send_eixt;
	}

	while (1) {
		if (fcc_share_cmd_proc()) {
			break;
		}

		ft_udelay(10);
		report_timeout_us += 10;
		if (report_timeout_us > (1000*1000)) {
			ret = FAILED;
			break;
		}
	}

send_eixt:
	while (1) {
		fcc_share_cmd_proc();

		if (fcc_read_rx_bt_report(&value) == 0) {
			FT_LOG_I("BT rsp 0x%x\n", value);
		}

		if (fcc_tx_bt_cmd_empty()) {
			if (fcc_read_rx_bt_report(&value) == 0) {
				FT_LOG_I("BT rsp 0x%x\n", value);
			}
			break;
		}
	}

	FT_LOG_I("FCC send cmd finish\n");
	return ret;
}

/*************************************************
* Description:  fcc test clear rx buffer, only use in BT_ATT_MODE
* Return:  None
****************************************************/
void fcc_test_clear_rx_buf(void)
{
	uint8_t value, tx_cmd;

	if (fcc_test_mode != FCC_BT_ATT_MODE) {
		return;
	}

	fcc_trx_bt_buf_init();
	tx_cmd = 0xFA;					/* #define K_CMD_EXIT                 0xfa */
	fcc_write_tx_bt_cmd(&tx_cmd, 1);

	while (1) {
		fcc_share_cmd_proc();

		if (fcc_read_rx_bt_report(&value)) {
			FT_LOG_I("BT rsp 0x%x\n", value);
		}

		if (fcc_tx_bt_cmd_empty()) {
			if (fcc_read_rx_bt_report(&value)) {
				FT_LOG_I("BT rsp 0x%x\n", value);
			}
			break;
		}
	}
}

/*************************************************
* Description:  fcc test get report, only use in BT_ATT_MODE
* Input: cmd    get report command;
* Output: rx_report   buffer for output report;
* Input: report_len  get report length;
* Return:  0:success; 1:failed
****************************************************/
int fcc_test_get_report(uint8_t cmd, uint8_t *rx_report, uint8_t report_len)
{
	uint8_t report_cnt = 0, value;
	uint32_t report_timeout_us = 0;

	if (fcc_test_mode != FCC_BT_ATT_MODE) {
		return FAILED;
	}

	fcc_trx_bt_buf_init();
	fcc_write_tx_bt_cmd(&cmd, 1);

	while (1) {
		if (fcc_share_cmd_proc()) {
			break;
		}

		while (1) {
			if (fcc_read_rx_bt_report(&value)) {
				ft_udelay(10);
				report_timeout_us += 10;
				break;
			} else {
				FT_LOG_I("BT get reposrt rsp 0x%x\n", value);
				/* 1byte respone for get report, report_len byte report */
				if (report_cnt >= 1) {
					rx_report[report_cnt - 1] = value;
				}
				report_cnt++;
				if (report_cnt == (report_len + 1)) {
					break;
				}
			}
		}

		if ((report_cnt == (report_len + 1)) || (report_timeout_us > (100*1000))) {
			if (report_timeout_us > (100*1000)) {
				FT_LOG_I("BT get report timeout\n");
			}
			break;
		}
	}

	if (report_cnt == (report_len + 1)) {
		FT_LOG_I("BT rx get report %d\n", report_len);
		 uint8_t i;
		for (i=0; i<report_len; i++) {
			FT_LOG_I("Report %d = 0x%x\n", i, rx_report[i]);
		}
		return PASSED;
	} else {
		FT_LOG_I("BT rx get report error %d\n", report_cnt);
		return FAILED;
	}
}

/*************************************************
* Description:  fcc test deinit, only use in BT_ATT_MODE
* Return:  0:success; 1:failed
****************************************************/
int fcc_test_deinit(void)
{
	if (fcc_test_mode != FCC_BT_ATT_MODE) {
		return FAILED;
	}

	fcc_test_mode = FCC_BT_EXIT;
	*((REG32)(RMU_MRCR0)) &= (~(1<<RESET_ID_BTHUB));

	return PASSED;
}
