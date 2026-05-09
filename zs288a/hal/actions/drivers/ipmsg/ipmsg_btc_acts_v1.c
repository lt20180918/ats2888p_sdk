/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#include <errno.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <soc.h>
#include "soc_memctrl.h"
#include <drivers/ipmsg.h>
#include <sdfs.h>
#include <soc_atp.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/nvram_config.h>


#define CONFIG_BTC_IRQ_PRI                		0
#define CONFIG_TWS_IRQ_PRI                		0
#define CONFIG_BTC_NAME                  "BTC"


/********************************************************/

#define DEBUGSEL (0xc0068410)
#define DEBUGOE0 (0xc0068430)
#define DEBUGOE1 (0xc0068434)

#define HOSC_CTL_HOSC_CAP(x)	 ((x) << HOSC_CTL_HOSC_CAP_SHIFT)


/* LOSC_CTL */
#define LOSC_CTL_LOSC_RDY	BIT(15)



/* CMU_MEMCLKEN1 */
#define BT_ROM_RAM_CLK_EN	BIT(8)

/* CMU_MEMCLKSRC1 */
#define BT_RAM_CLK_SRC		BIT(8)

/* CMU_S1CLKCTL */
#define HOSC_S1EN			BIT(1)
#define RC4M_S1EN			BIT(0)

/* CMU_S1BTCLKCTL */
#define HOSC_S1BTEN			BIT(1)
#define RC4M_S1BTEN			BIT(0)

/* CMU_DEVCLKEN0 */
#define BTHUB_RC32KEN		BIT(28)
#define BTHUB_HOSCEN  		BIT(26)
#define BTHUB_RC4MEN  		BIT(25)
#define BTHUB_LOSCEN  		BIT(24)
#define BTHUB_SPLLMEN  		BIT(29)


#define JTAG_CTL_BTSWEN		BIT(20)

/* DEBUGSEL */
#define DBGSE_SHIFT			0
#define DBGSE(x)			((x) << DBGSE_SHIFT)
#define DBGSE_BT_CONTROLLER DBGSE(0x29)

#define BT_RF_FILE         "/NOR:K/bt_rf.bin"
#define BT_SRRC_FILE       "/NOR:K/srrc.bin"
#define BT_TABLE_FILE      "/NOR:K/bttblA.bin"
#define BT_PATCH_FILE      "/NOR:K/bt_pthA.bin"
#define BT_TABLE_FILE_B    "/NOR:K/bttbl.bin"
#define BT_PATCH_FILE_B    "/NOR:K/bt_pth.bin"
#define BT_TABLE_FILE_C    "/NOR:K/bttblC.bin"
#define BT_PATCH_FILE_C    "/NOR:K/bt_pthC.bin"
#define BT_FCC_FILE        "/NOR:K/fcc.bin"
#define BT_NST_FILE        "/NOR:K/nst.bin" /*NoSignaling Test*/
#define BT_ROM_FILE        "/NOR:K/bt_rom.bin"

#define BT_ROM_ADDR         (0x2FE80000)
#define BT_RAM_TABLE_ADDR   (0x2FF20000)

#ifdef CONFIG_SOC_TESTCHIP //fpga
#define BT_RAM_PATCH_ADDR   (0x2FF21B00)
#define BT_RAM_RF_ADDR      (0x2FF26000)
#else
#define BT_RAM_PATCH_ADDR   (0x2FF21800)
#define BT_RAM_RF_ADDR      (0x2FF2A000)
#endif


/* Config pos from bt_table_config.txt */
#define BT_RF_FUNC_ADDR_POS					0x1c
#define BT_MAX_RF_POWER_POS_1 				0x22		/* tx_max_pwr_lvl */
#define BT_DEFAULT_TX_POWER					0x23
#define BT_MAX_RF_POWER_POS_2 				0x25		/* tws_max_pwr_lvl */
#define BT_CFG_WAKEUP_ADVANCE_POS			0x26
#define BT_BLE_RF_POWER_POS   				0x29		/* le_tx_pwr_lvl */
#define BT_DUT_MODE							0x2b
#define BT_CFG_FIX_MAX_PWR_POS				0x40
#define BT_CFG_FIX_MAX_PWR_BIT				0x3
#define BT_CFG_DISABLE_3M_POS               0x41
#define BT_CFG_DISABLE_3M_BIT               0x1
#define BT_CFG_SEL_32768_POS				0x42
#define BT_CFG_SEL_32768_BIT				0x0			/* Set to 1 */
#define BT_CFG_INIT_K192_BY_HOST_POS		0x42
#define BT_CFG_INIT_K192_BY_HOST_BIT		0x1
#define BT_CFG_FORCE_LIGHT_SLEEP_POS		0x42
#define BT_CFG_FORCE_LIGHT_SLEEP_BIT		0x5			/* Set to 0 */
#define BT_CFG_FORCE_UART_PRINT_POS			0x42
#define BT_CFG_FORCE_UART_PRINT_BIT			0x7			/* Set to 0 */
#define BT_CFG_BR_SC_ENABLE_POS				0x43
#define BT_CFG_BR_SC_ENABLE_BIT		        0x0			/* Set to 1 */
#define BT_CFG_LE_USING_US_TIMER_POS		0x43
#define BT_CFG_LE_USING_US_TIMER_BIT		0x1			/* Power test set to 0, normal run set to 1, default value 1 */
#define BT_CFG_BT_FAST_BOOT_POS				0x43
#define BT_CFG_BT_FAST_BOOT_BIT				0x2
#define BT_CFG_EFUSE_SET_POS				0x43
#define BT_CFG_EFUSE_SET_BIT				0x4
#define BT_CFG_TRANS_EN_POS					0x43
#define BT_CFG_TRANS_EN_BIT					0x5			/* Set to 1 */
#define BT_CFG_SEL_RC32K_POS				0x44
#define BT_CFG_SEL_RC32K_BIT				0x2			/* Set to 0 */
#define BT_CFG_BQB_DEFAULT_MODE_POS			0x44
#define BT_CFG_BQB_DEFAULT_MODE_BIT			0x4
#define BT_CFG_UART_BAUD_RATE_POS			0x4C		/* 0x4c, 0x4d,0x4e,0x4f Little-endian */
#define BT_CFG_EFUSE_AVDD_IF_POS			0x50
#define BT_CFG_EFUSE_POWER_VER_POS			0x54
#define BT_CFG_EFUSE_RF_POS					0x58
#define BT_CFG_IC_PKG_POS					0xB6
#define BT_CFG_UART_BAUD_RATE				3000000		/* 3M */
#define BT_CFG_VD12_SET_S1BT				0xb5



#define EFUSE_POWER_VER 0
#define EFUSE_RF		1
#define EFUSE_AVDD_IF	2

struct ipmsg_btc_config {
	void *mem_base;
	uint32_t mem_size;
};

struct ipmsg_btc_data {
	ipmsg_callback_t btc_cb;
	ipmsg_callback_t tws0_cb;
	ipmsg_callback_t tws1_cb;
	ipmsg_pm_ctrl_callback_t pm_ctrl_cb;
};

static ipmsg_btc_init_param_t btc_set_param;

DEVICE_DECLARE(btc);

#define BT_UART_MFP_SEL 0x19
#define GPIO_CTL_PULLUP					(0x1 << 11)
static const struct acts_pin_config btc_pin_cfg_uart[] = {
	{14, BT_UART_MFP_SEL | GPIO_CTL_PADDRV_LEVEL(1) | GPIO_CTL_PULLUP},
	//{51, BT_UART_MFP_SEL | GPIO_CTL_PADDRV_LEVEL(1) | GPIO_CTL_PULLUP},
};


ipmsg_btc_init_param_t*  ipmsg_get_btc_init_param(void)
{
	return &btc_set_param;
}

#ifdef CONFIG_BT_CTRL_BQB
extern bool bt_bqb_is_in_test(void);
#endif

#if defined(CONFIG_BT_FCC_TEST)
extern bool bt_fcc_is_in_test(void);
extern bool bt_srrc_is_in_test(void);
extern bool bt_nst_is_in_test(void);
#endif


static void ipmsg_btc_isr(void *arg)
{
	struct device *dev = (struct device *)arg;
	struct ipmsg_btc_data *data = dev->data;
	
	//clear irq pending
	sys_write32(1, PENDING_FROM_BT_CPU);

	if (data->btc_cb) {
		data->btc_cb(NULL, NULL);
	}
}

static void ipmsg_tws0_isr(void *arg)
{
	struct device *dev = (struct device *)arg;
	struct ipmsg_btc_data *data = dev->data;

	if (data->tws0_cb) {
		data->tws0_cb(NULL, NULL);
	}
}

static void ipmsg_btc_init_param(struct device *dev, void *param)
{
	memcpy(&btc_set_param, param, sizeof(btc_set_param));

#ifdef CONFIG_BT_CTRL_LOG
	if (btc_set_param.btc_debug_log == 0){
	//	btc_set_param.btc_debug_log = 2;
	}
#endif /*CONFIG_BT_CTRL_LOG*/

	printk("BTC Log(%d) dbg Signal(%d)\n",btc_set_param.btc_debug_log, btc_set_param.btc_debug_signal);
}

static int sd_load(const char *filename, void *dst)
{
	struct sd_file *sdf;
	int ret;

	sdf = sd_fopen(filename);
    if (!sdf) {
        return -EINVAL;
    }

    ret = sd_fread(sdf, dst, sdf->size);
	printk("%s size: %d, load: %d\n", filename, sdf->size, ret);

	if (ret == sdf->size) {
		ret = 0;
	} else {
		printk("load %s failed!\n", filename);
		ret = -EINVAL;
	}
	
	sd_fclose(sdf);
	return ret;
}

#ifdef CONFIG_SD_FS
static inline void bttbl_set_bit(uint8_t *start, uint16_t pos, uint8_t bit)
{
	start[pos] |= (0x1 << bit);
}

static inline void bttbl_clear_bit(uint8_t *start, uint16_t pos, uint8_t bit)
{
	start[pos] &= (~(0x1 << bit));
}

static inline void bttbl_set_value_u8t(uint8_t *start, uint16_t pos, uint8_t value)
{
	start[pos] = value;
}

static inline void bttbl_set_value_u32t(uint8_t *start, uint16_t pos, uint32_t value)
{
	sys_put_le32(value ,&start[pos]);
}

static void ipmsg_btc_update_bt_table(int btc_sel, void *table_addr)
{
	uint8_t *start = table_addr;
	uint8_t tx_power = 0;
	int opt = soc_dvfs_opt();
	uint32_t calib_val = 0;
	int err;
	int valid_number = 0;
	uint32_t pkg_id = 0;

	printk("opt:%d Befor set 0x42 = 0x%x 0x43 = 0x%x 0x44 = 0x%x\n", opt,start[0x42], start[0x43], start[0x44]);

	err = soc_atp_get_rf_calib(EFUSE_AVDD_IF, &calib_val);
	printk("get efuse avdd ret:%d value:%x default %x\n", err,calib_val,start[BT_CFG_EFUSE_AVDD_IF_POS]);
	if (err == 0) {
		bttbl_set_value_u32t(start, BT_CFG_EFUSE_AVDD_IF_POS, calib_val);
		valid_number ++;
	}

	err = soc_atp_get_rf_calib(EFUSE_POWER_VER, &calib_val);
	printk("get efuse power version ret:%d value:%x default %x\n", err,calib_val,start[BT_CFG_EFUSE_POWER_VER_POS]);
	if (err == 0) {
		bttbl_set_value_u32t(start, BT_CFG_EFUSE_POWER_VER_POS, calib_val);
		valid_number ++;
	}

	err = soc_atp_get_rf_calib(EFUSE_RF, &calib_val);
	printk("get efuse rf ret:%d value:%x default %x\n", err,calib_val,start[BT_CFG_EFUSE_RF_POS]);
	if (err == 0) {
		bttbl_set_value_u32t(start, BT_CFG_EFUSE_RF_POS, calib_val);
		valid_number ++;
	}

	if (valid_number) {
		bttbl_set_bit(start, BT_CFG_EFUSE_SET_POS, BT_CFG_EFUSE_SET_BIT);
	}

	if (soc_atp_get_package_info(&pkg_id) == 0){
		pkg_id = pkg_id & 0xff;
	}
	bttbl_set_value_u8t(start, BT_CFG_IC_PKG_POS, pkg_id);


#ifdef CONFIG_BT_CTRL_RF_DEBUG
	struct sd_file *sdf;
	sdf = sd_fopen(BT_RF_FILE);
	if (!sdf) {
		printk("bt_rf.bin not exist\n");
	} else {
		/* 0x106000, bt_rf start address */
		bttbl_set_value_u32t(start, BT_RF_FUNC_ADDR_POS, 0x10a000);
	}
#endif


#ifdef CONFIG_IPMSG_BTC_SEL_32K
	bttbl_set_bit(start, BT_CFG_SEL_32768_POS, BT_CFG_SEL_32768_BIT);
	//bttbl_set_bit(start, BT_CFG_SEL_RC32K_POS, BT_CFG_SEL_RC32K_BIT);		/* Use RC32K */
#else
	bttbl_clear_bit(start, BT_CFG_SEL_32768_POS, BT_CFG_SEL_32768_BIT);
	bttbl_clear_bit(start, BT_CFG_SEL_RC32K_POS, BT_CFG_SEL_RC32K_BIT);
#endif

#ifdef CONFIG_BT_ECC_ACTS
	bttbl_set_bit(start, BT_CFG_INIT_K192_BY_HOST_POS, BT_CFG_INIT_K192_BY_HOST_BIT);
#else
	bttbl_clear_bit(start, BT_CFG_INIT_K192_BY_HOST_POS, BT_CFG_INIT_K192_BY_HOST_BIT);
#endif


	if (btc_set_param.btc_debug_log != 1){
		bttbl_clear_bit(start, BT_CFG_FORCE_UART_PRINT_POS, BT_CFG_FORCE_UART_PRINT_BIT);
	}else{
		bttbl_set_bit(start, BT_CFG_FORCE_UART_PRINT_POS, BT_CFG_FORCE_UART_PRINT_BIT);
	}
	
	if (btc_set_param.btc_debug_log == 2){
		bttbl_set_value_u32t(start, BT_CFG_UART_BAUD_RATE_POS, BT_CFG_UART_BAUD_RATE);
		printk("Bt uart rate %d\n", BT_CFG_UART_BAUD_RATE);
	}

	if (btc_set_param.set_max_rf_power) {
		tx_power = btc_set_param.bt_max_rf_tx_power + 30;
		bttbl_set_value_u8t(start, BT_MAX_RF_POWER_POS_1, tx_power);
		bttbl_set_value_u8t(start, BT_MAX_RF_POWER_POS_2, tx_power);
		printk("max rf power (%d,%d)\n", btc_set_param.bt_max_rf_tx_power, tx_power);

#ifdef CONFIG_BT_FIXED_TX_POWER_EN
		/* Fixed tx power */
		#define BT_FIX_POWER_LEVEL	(CONFIG_BT_SET_TX_POWER+30)		/* Ndb */
		bttbl_set_value_u8t(start, BT_MAX_RF_POWER_POS_1, BT_FIX_POWER_LEVEL);
		bttbl_set_value_u8t(start, BT_MAX_RF_POWER_POS_2, BT_FIX_POWER_LEVEL);
		bttbl_set_value_u8t(start, BT_DEFAULT_TX_POWER, BT_FIX_POWER_LEVEL);
		bttbl_set_bit(start, BT_CFG_FIX_MAX_PWR_POS, BT_CFG_FIX_MAX_PWR_BIT);
		printk("After set 0x22 = %d 0x23 = %d 0x25 = %d\n", start[0x22], start[0x23], start[0x25]);
		printk("After set 0x40 = 0x%x\n", start[BT_CFG_FIX_MAX_PWR_POS]);
#endif
	}

	if (btc_set_param.set_ble_rf_power) {
		tx_power = btc_set_param.ble_rf_tx_power + 30;	
		bttbl_set_value_u8t(start, BT_BLE_RF_POWER_POS, tx_power);
		printk("ble rf tx power (%d,%d)\n", btc_set_param.ble_rf_tx_power, tx_power);
	}

#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test()) {
		bttbl_clear_bit(start, BT_CFG_DISABLE_3M_POS, BT_CFG_DISABLE_3M_BIT);
		bttbl_set_bit(start, BT_CFG_BQB_DEFAULT_MODE_POS, BT_CFG_BQB_DEFAULT_MODE_BIT);
		bttbl_set_value_u8t(start, BT_DUT_MODE, 0x01);
	}
#endif

#ifdef CONFIG_BT_FAST_BOOT
	bttbl_set_bit(start, BT_CFG_BT_FAST_BOOT_POS, BT_CFG_BT_FAST_BOOT_BIT);
#endif

	printk("After set 0x42 = 0x%x 0x43 = 0x%x 0x44 = 0x%x\n", start[0x42], start[0x43], start[0x44]);
}
#endif

static int ipmsg_btc_load(struct device *dev, void *data, uint32_t size)
{
	uint32_t val;
	int err = 0;
	const struct ipmsg_btc_config *config = dev->config;
	int opt = soc_dvfs_opt();
	char *p_table_file, *p_patch_file;

	if (size > config->mem_size) {
		return -EINVAL;
	}

	acts_reset_peripheral_assert(RESET_ID_BTHUB);
	k_busy_wait(10000);

	val = sys_read32(CMU_MEMCLKSRC1) & ~BT_RAM_CLK_SRC;
	sys_write32(val, CMU_MEMCLKSRC1);

#ifdef CONFIG_SD_FS

#if defined(CONFIG_BT_FCC_TEST)
	if (bt_fcc_is_in_test())
	{
		k_busy_wait(10000);
		sys_write32((sys_read32(MEMORYCTL) | (0x1<<4)), MEMORYCTL); // bt cpu boot from btram0
		sd_load(BT_FCC_FILE, (void *)BT_RAM_TABLE_ADDR);  /* load bt config table */
		return err;
	}

	if (bt_srrc_is_in_test())
	{
		k_busy_wait(1000);
		sys_write32((sys_read32(MEMORYCTL) | (0x1<<4)), MEMORYCTL); // bt cpu boot from btram0
		sd_load(BT_SRRC_FILE, (void *)BT_RAM_TABLE_ADDR);  /* load bt config table */
		k_busy_wait(1000);
		return err;
	}

	if (bt_nst_is_in_test())
	{
		k_busy_wait(1000);
		sys_write32((sys_read32(MEMORYCTL) | (0x1<<4)), MEMORYCTL); // bt cpu boot from btram0
		sd_load(BT_NST_FILE, (void *)BT_RAM_TABLE_ADDR);  /* load bt config table */
		k_busy_wait(1000);
		return err;
	}
#endif

#ifdef CONFIG_BT_CTRL_RF_DEBUG
	struct sd_file *sdf;
	sdf = sd_fopen(BT_RF_FILE);
	if (!sdf) {
		printk("bt_rf.bin not exist\n");
	} else {
		err = sd_load(BT_RF_FILE, (void *)BT_RAM_RF_ADDR);
		if (err) {
			return -EINVAL;
		}
	}
#endif

	if (opt == 0) {
		p_table_file = BT_TABLE_FILE;
		p_patch_file = BT_PATCH_FILE;
	} else if (opt == 1) {
		p_table_file = BT_TABLE_FILE_B;
		p_patch_file = BT_PATCH_FILE_B;
	} else {
		p_table_file = BT_TABLE_FILE_C;
		p_patch_file = BT_PATCH_FILE_C;
	}

	err = sd_load(p_table_file, (void *)BT_RAM_TABLE_ADDR);  /* load bt config table */
	ipmsg_btc_update_bt_table(0, (void *)BT_RAM_TABLE_ADDR);
	err |= sd_load(p_patch_file, (void *)BT_RAM_PATCH_ADDR);  /* load bt patch */

#ifdef CONFIG_SOC_TESTCHIP
	err |= sd_load(BT_ROM_FILE, (void *)BT_ROM_ADDR);  /* load bt rom */
#endif
#else
	memcpy(config->mem_base, data, size);
#endif

	return err;
}

static void ipmsg_btc_soc_set_hoscldo_ctl(void)
{
	sys_write32(0x5, HOSCLDO_CTL);
}

void ipmsg_btc_soc_set_hosc_cap(int cap)
{
	int val;

	printk("Set hosc cap %d.%d pf\n", cap / 10, cap % 10);

	val = sys_read32(HOSC_CTL);
	val &= (~HOSC_CTL_HOSC_CAP_MASK);
	val |= HOSC_CTL_HOSC_CAP(cap);
	sys_write32(val, HOSC_CTL);

	ipmsg_btc_soc_set_hoscldo_ctl();
	printk("HOSC_CTL = 0x%x HOSCLDO_CTL = 0x%x\n", sys_read32(HOSC_CTL), sys_read32(HOSCLDO_CTL));
}

#ifdef CONFIG_BT_CTRL_BQB
struct soc_reg{
    char *name;
    uint32_t addr;
};

static struct soc_reg regs[] = {
	{"VOUT_CTL0", VOUT_CTL0},
	{"VOUT_CTL1_S1", VOUT_CTL1_S1},
	{"VOUT_CTL1_S1M", VOUT_CTL1_S1M},
	{"VOUT_CTL1_S3", VOUT_CTL1_S3},
	{"DCDC_VC18_CTL", DCDC_VC18_CTL},
	{"DCDC_VD12_CTL", DCDC_VD12_CTL},

	{"BDG_CTL_SVCC", 0xC0004104},
	{"SYSTEM_SET_SVCC", 0xC0004108},
	{"PMUADC2_CTL",  0xC0004208},
	{"GPIO26_CTL",   0xC0068068},

	{"CMU_SYSCLK", CMU_SYSCLK},
	{"CMU_DEVCLKEN0", CMU_DEVCLKEN0},
	{"CMU_DEVCLKEN1", CMU_DEVCLKEN1},
	{"CMU_DEVCLKEN2", CMU_DEVCLKEN2},
	{"CMU_MEMCLKEN0", CMU_MEMCLKEN0},
	{"CMU_MEMCLKEN1", CMU_MEMCLKEN1},
	{"CMU_MEMCLKSRC0", CMU_MEMCLKSRC0},
	{"CMU_MEMCLKSRC1", CMU_MEMCLKSRC1},
	{"CMU_S1CLKCTL", CMU_S1CLKCTL},
	{"CMU_S1BTCLKCTL", CMU_S1BTCLKCTL},

	{"HOSC_CTL", HOSC_CTL},
	{"HOSCLDO_CTL", HOSCLDO_CTL},
	{"RC4M_CTL", RC4M_CTL},
	{"AVDDLDO_CTL", AVDDLDO_CTL},
	{"COREPLL_CTL", COREPLL_CTL},
	{"COREPLL_DEBUG", COREPLL_DEBUG},
	{"RC32K_CTL", RC32K_CTL},
};

static int hex2int(char *hex_str, uint32_t *dst)
{
    int err;
    uint8_t tmp, i;
    uint32_t val = 0;
    
    for (i = 0; i < 8; i++) {
        err = char2hex(hex_str[i], &tmp);
        if (err) {
            return -EINVAL;
        }

        val = (val << 4) + (tmp & 0xf);
    }

    *dst = val;
    return 0;
}

static void soc_init(void)
{
    int ret;
    uint32_t val;
    char data[16];
    uint8_t i;

    printk("bqb reg init\n");

    for (i = 0; i < ARRAY_SIZE(regs); i++) {
        ret = nvram_config_get_factory(regs[i].name, (void *)data, 16);
        if ((ret == 9) && (hex2int(data, &val) == 0)) {
            printk("write %s: 0x%08x=0x%08x\n", regs[i].name, regs[i].addr, val);
            sys_write32(val, regs[i].addr);
        }
    }
}
#endif


/* Start BT CPU */
static inline int ipmsg_btc_start(struct device *dev, uint32_t *send_id, uint32_t *recv_id)
{
	uint32_t val;

	ARG_UNUSED(dev);

	if (btc_set_param.set_hosc_cap) {
		ipmsg_btc_soc_set_hosc_cap((int)btc_set_param.hosc_capacity);
	} else {
		ipmsg_btc_soc_set_hosc_cap(100);
	}	

	sys_write32(0x952, HOSCOK_CTL);

	val = sys_read32(CMU_MEMCLKSRC1) | BT_RAM_CLK_SRC;
	sys_write32(val, CMU_MEMCLKSRC1);
	

	//val = sys_read32(CMU_MEMCLKEN1) | BT_ROM_RAM_CLK_EN;
	//sys_write32(val, CMU_MEMCLKEN1);
	acts_clock_peripheral_enable(MEMORY_ID_BT0ROMRAM);


	//val = sys_read32(CMU_DEVCLKEN0) | BTHUB_RC32KEN | BTHUB_HOSCEN | BTHUB_RC4MEN | BTHUB_LOSCEN | BTHUB_SPLLMEN;
	//sys_write32(val, CMU_DEVCLKEN0);
	acts_clock_peripheral_enable(CLOCK_ID_BTHUB_RC32K);
	acts_clock_peripheral_enable(CLOCK_ID_BTHUB_HOSC);
	acts_clock_peripheral_enable(CLOCK_ID_BTHUB_RC4M);
	acts_clock_peripheral_enable(CLOCK_ID_BTHUB_CK32K768);
	acts_clock_peripheral_enable(CLOCK_ID_BTHUB_SPLLM);


	//val = sys_read32(CMU_S1CLKCTL) | HOSC_S1EN | RC4M_S1EN;
	//sys_write32(val, CMU_S1CLKCTL);
	//val = sys_read32(CMU_S1BTCLKCTL) | HOSC_S1BTEN | RC4M_S1BTEN;
	//sys_write32(val, CMU_S1BTCLKCTL);
	acts_clock_peripheral_enable(CLOCKSRC_ID_HOSC);
	acts_clock_peripheral_enable(CLOCKSRC_ID_RC4M);

	//sys_write32(0x05, 0xc0000120);

	if (btc_set_param.btc_debug_signal == 1) {
#ifdef CONFIG_BT_CTRL_BQB
		if (!bt_bqb_is_in_test())
#endif
		{
			/* Always open BT debug */
			//sys_write32(0x100000, JTAG_CTL);       /* BT JTAG, gpio14/15 */		
			sys_write32(0, JTAG_CTL);
			sys_write32(DBGSE_BT_CONTROLLER, DEBUGSEL);
			//sys_write32(0x3f0000, DEBUGOE0);        /* GPIO16/17/18/19/20/21 */
			sys_write32(0xfc00, DEBUGOE0);        /* GPIO10/11/12/13/14/15 */
		}
	}
	
	if (btc_set_param.btc_debug_log == 1)
	{
		sys_write32(0, JTAG_CTL);
		acts_pinmux_setup_pins(btc_pin_cfg_uart, ARRAY_SIZE(btc_pin_cfg_uart));			
	}

#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test()) {
		soc_init();
	}
#endif

	printk("CMU_MEMCLKSRC0 = 0x%x \n", sys_read32(CMU_MEMCLKSRC0));	
	printk("CMU_MEMCLKSRC1 = 0x%x \n", sys_read32(CMU_MEMCLKSRC1));

	printk("CMU_MEMCLKEN0 = 0x%x \n", sys_read32(CMU_MEMCLKEN0));
	printk("CMU_MEMCLKEN1 = 0x%x \n", sys_read32(CMU_MEMCLKEN1));
	printk("CMU_DEVCLKEN0 = 0x%x \n", sys_read32(CMU_DEVCLKEN0));
	printk("CMU_S1CLKCTL = 0x%x \n", sys_read32(CMU_S1CLKCTL));
	printk("CMU_S1BTCLKCTL = 0x%x \n", sys_read32(CMU_S1BTCLKCTL));
	
	printk("0xC00680c8 = 0x%x \n", sys_read32(0xC00680c8));	
	
	//acts_reset_peripheral(RESET_ID_BTHUB);
	acts_reset_peripheral_deassert(RESET_ID_BTHUB);

	irq_enable(IRQ_ID_BT);

	return 0;
}

static int ipmsg_btc_stop(struct device *dev)
{
	uint32_t val;

	ARG_UNUSED(dev);

	// disable irq
	irq_disable(IRQ_ID_BT);
	// reset btc
	acts_reset_peripheral_assert(RESET_ID_BTHUB);

	// reset BTRAM clock src
	val = sys_read32(CMU_MEMCLKSRC1) & ~BT_RAM_CLK_SRC;
	sys_write32(val, CMU_MEMCLKSRC1);

	return 0;
}

static int ipmsg_btc_notify(struct device *dev, int bt_cpu)
{
	ARG_UNUSED(dev);
	volatile uint8_t i = 5;

	// send interrupt to btc
	sys_write32(0, INT_TO_BT_CPU);
	while(i--);
	sys_write32(1, INT_TO_BT_CPU);

	return 0;
}

static void ipmsg_btc_register_callback(struct device *dev,
					 ipmsg_callback_t cb, void *context)
{
	struct ipmsg_btc_data *data = dev->data;
	uint8_t irq = *((uint8_t *)context);

	switch (irq) {
	case IPMSG_BTC_IRQ:
		data->btc_cb = cb;
		break;
	case IPMSG_TWS0_IRQ:
		data->tws0_cb = cb;
		break;
	case IPMSG_TWS1_IRQ:
		data->tws1_cb = cb;
		break;
	case IPMSG_REG_PW_CTRL:
		data->pm_ctrl_cb = (ipmsg_pm_ctrl_callback_t)cb;
		break;
	default:
		printk("Unknown irq %d\n", irq);
		break;
	}
}


static void ipmsg_btc_irq_enable(struct device *dev, uint8_t irq)
{
	switch (irq) {
	case IPMSG_BTC_IRQ:
		irq_enable(IRQ_ID_BT);
		break;
	case IPMSG_TWS0_IRQ:
		irq_enable(IRQ_ID_TWS);
		break;
	}
}

static void ipmsg_btc_irq_disable(struct device *dev, uint8_t irq)
{
	switch (irq) {
	case IPMSG_BTC_IRQ:
		irq_disable(IRQ_ID_BT);
		break;
	case IPMSG_TWS0_IRQ:
		irq_disable(IRQ_ID_TWS);
		break;
	}
}

static int ipmsg_btc_init(const struct device *dev)
{
	ARG_UNUSED(dev);

	/* btc irq init */
	IRQ_CONNECT(IRQ_ID_BT, CONFIG_BTC_IRQ_PRI,
			ipmsg_btc_isr, DEVICE_GET(btc), 0);

	/* tws irq init */
	IRQ_CONNECT(IRQ_ID_TWS, CONFIG_TWS_IRQ_PRI,
			ipmsg_tws0_isr, DEVICE_GET(btc), 0);

	return 0;
}


#ifdef CONFIG_PM_DEVICE
int ipmsg_btc_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;
	struct ipmsg_btc_data *data = device->data;

	if (data && data->pm_ctrl_cb) {
		data->pm_ctrl_cb(0, action);
	}

	switch (action) {
    case PM_DEVICE_ACTION_RESUME:
        printk("ACTIVE_STATE HOSC_CTL = 0x%x\n", sys_read32(HOSC_CTL));
        break;
    case PM_DEVICE_ACTION_SUSPEND:
        printk("SUSPEND_STATE HOSC_CTL = 0x%x\n", sys_read32(HOSC_CTL));
        break;
	default:
		ret = -EINVAL;
	}
	return 0;
}
#else
#define ipmsg_btc_pm_control 	NULL
#endif

static const struct ipmsg_driver_api ipmsg_btc_driver_api = {
	.init_param = ipmsg_btc_init_param,
	.load = ipmsg_btc_load,
	.start = ipmsg_btc_start,
	.stop = ipmsg_btc_stop,
	.notify = ipmsg_btc_notify,
	.register_callback = ipmsg_btc_register_callback,
	.enable = ipmsg_btc_irq_enable,
	.disable = ipmsg_btc_irq_disable,
};

static const struct ipmsg_btc_config ipmsg_btc_cfg = {
	.mem_base = (void *)BTC_REG_BASE,
	.mem_size = 0x40000,
};

static struct ipmsg_btc_data ipmsg_btc_dat;

PM_DEVICE_DEFINE(btc, ipmsg_btc_pm_control);
DEVICE_DEFINE(btc, CONFIG_BTC_NAME,
			&ipmsg_btc_init, PM_DEVICE_GET(btc),
			&ipmsg_btc_dat, &ipmsg_btc_cfg,
			POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT,
			&ipmsg_btc_driver_api);

