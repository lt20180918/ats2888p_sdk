#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <soc.h>
#include <drivers/ipmsg.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/drivers/uart.h>
#include <drivers/uart_dma.h>
#include <drivers/bluetooth/bt_drv.h>

#include <zephyr/logging/log.h>
#include "../btdrv_ctx.h"
#include "soc_atp.h"

LOG_MODULE_REGISTER(fcc, CONFIG_LOG_DEFAULT_LEVEL);

static uint8_t fcc_in_test = 0;
static uint8_t fcc_Running = 0;
static uint8_t srrc_in_test = 0;
static uint8_t nst_in_test = 0;
static uint8_t factory_in_test = 0;

#ifdef CONFIG_BT_FCC_TEST
#define BTNODE	DT_NODELABEL(bluetooth)
#define PROP(prop)	DT_PROP(BTNODE, prop)

#define UART_ID PROP(bqbuart_id)

#define FCC_UART_SET_BR	115200
#define FCC_UART_STA_RFEM               BIT(5)

#if (UART_ID == 0)
#define FCC_UART_STA	UART0_STA
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart0))
#elif (UART_ID == 1)
#define FCC_UART_STA	UART1_STA
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart1))
#elif (UART_ID == 2)
#define FCC_UART_STA	UART2_STA
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart2))
#elif (UART_ID == 3)
#define FCC_UART_STA	UART3_STA
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart3))
#endif

typedef volatile unsigned int* REG32;
static struct device *uart_dev;
extern int soc_atp_set_hosc_calib(uint16_t index, uint8_t efuse_value);

#if (UART_ID == 0)
#ifdef CONFIG_UART_CONSOLE
extern void __printk_hook_install(int (*fn)(int));
extern void __stdout_hook_install(int (*fn)(int));
extern void *__printk_get_hook(void);

static int (*store_hook)(int);

static int _stdout_hook_null(int c)
{
	(void)(c);

	return EOF;
}
#endif

static uint32_t store_baudrate;
static int fcc_uart_init(void)
{
	struct uart_config cfg;

	printk("fcc_uart:%d %s\n", UART_ID, FCC_UART);
	uart_dev = (struct device *)device_get_binding(FCC_UART);
	if (uart_dev == NULL) {
		printk("cannot get device %s\n", FCC_UART);
		return -ENODEV;
	}

#ifdef CONFIG_UART_CONSOLE
	store_hook = __printk_get_hook();
	__printk_hook_install(_stdout_hook_null);
	__stdout_hook_install(_stdout_hook_null);
#endif

	uart_config_get(uart_dev, &cfg);
	store_baudrate = cfg.baudrate;
	cfg.baudrate = FCC_UART_SET_BR;
	uart_configure(uart_dev, &cfg);

#ifdef CONFIG_ACTIONS_PRINTK_DMA
	printk_dma_switch(0);
#endif

	return 0;
}

static int fcc_exit_retore_uart(void)
{
	struct uart_config cfg;

	if (uart_dev == NULL) {
		return 0;
	}

#ifdef CONFIG_UART_CONSOLE
	__printk_hook_install(store_hook);
	__stdout_hook_install(store_hook);
#endif

	uart_config_get(uart_dev, &cfg);
	cfg.baudrate = store_baudrate;
	uart_configure(uart_dev, &cfg);

#ifdef CONFIG_ACTIONS_PRINTK_DMA
	printk_dma_switch(1);
#endif

	return 0;
}
#else
static int fcc_uart_init(void)
{
	struct uart_config cfg;

	printk("fcc_uart:%d %s\n", UART_ID, FCC_UART);
    uart_dev = (struct device *)device_get_binding(FCC_UART);
    if (uart_dev == NULL) {
        printk("cannot get device %s\n", FCC_UART);
        return -ENODEV;
    }

	uart_config_get(uart_dev, &cfg);
	cfg.baudrate = FCC_UART_SET_BR;
	uart_configure(uart_dev, &cfg);

	uart_irq_rx_disable(uart_dev);
	uart_irq_tx_disable(uart_dev);
    return 0;
}
#endif

static void fcc_uart_write(uint8_t data)
{
	uart_poll_out(uart_dev, data);
}

static int fcc_uart_read_no_wait(uint8_t *value)
{
    if ((*((REG32)(FCC_UART_STA)) & FCC_UART_STA_RFEM) != 0) {
        return -1;
    } else {
        uart_poll_in(uart_dev, value);
		return 0;
    }
}

#define shareram_802_m4f_base INTER_RAM_ADDR   //share ram 0//CK802:0x01068000

enum {
	EFUSE_OP_TYPE_POWER_VER 	= 0,
	EFUSE_OP_TYPE_RF_PGA 		= 1,
	EFUSE_OP_TYPE_AVDD_IF 		= 2,
	EFUSE_OP_TYPE_PACKAGE_ID 	= 3,
	EFUSE_OP_TYPE_HOSC_CAP 		= 4,
};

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
	if(factory_in_test){
		uint32_t ret = 1;

		uint16_t op_type, index;

		op_type = num & 0xFFFF;
		index = (num >> 16) & 0xFFFF;

		if (op_type == EFUSE_OP_TYPE_HOSC_CAP) {
			//id is 1 means id 0 has already been written
			if(index == 1){
				uint32_t pre_efuse_value = 0;
				uint16_t pre_index = index - 1;
				if (soc_atp_get_hosc_calib(pre_index, &pre_efuse_value)) {
					goto start_to_write;
				}

				pre_efuse_value &= 0xff;
				//if the same no need to write again
				if(pre_efuse_value == efuse_value){
					ret = 0;
					goto exit;
				}
			}
start_to_write:
			if (soc_atp_set_hosc_calib(index, (uint8_t)efuse_value)) {
				ret = 1;
			}else{
				// write successfully
				ret = 0;
			}
		}

exit:
		return ret;
	}else{
		return 1;
	}
}

void btdrv_run_fcc(void * p1, void * p2, void * p3)
{
	volatile unsigned int *ft_end, *ft_result;

	volatile unsigned int *cmd_reg_write;
	unsigned int *cmd_reg_write_addr, *cmd_reg_write_val;

	volatile unsigned int *cmd_reg_read;
	unsigned int *cmd_reg_read_addr, *cmd_reg_read_val;

	volatile unsigned int *cmd_efuse_write;
	unsigned int *cmd_efuse_write_addr, *cmd_efuse_write_val;

	volatile unsigned int *cmd_efuse_read;
	unsigned int  *cmd_efuse_read_addr, *cmd_efuse_read_val;

	volatile unsigned int *cmd_bt_test_end;

	volatile unsigned int *cmd_uart_write;
	unsigned int *cmd_uart_write_val;

	volatile unsigned int *cmd_uart_read;
	unsigned int *cmd_uart_read_val;

	volatile unsigned int *cmd_uart_read_nowait;
	unsigned int *cmd_uart_read_nowait_val;

	unsigned int *cmd_rf_printf, *cmd_rf_printf_addr;

	uint32_t flags;
	uint8_t data_value;

	memset((char*)shareram_802_m4f_base,0, 5*1024);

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

	if (fcc_in_test){
		LOG_INF("Enter FCC test\n");
	}else if(srrc_in_test){
		LOG_INF("Enter SRRC test\n");
	}else if(nst_in_test){
		LOG_INF("Enter Non-signaling test\n");
	}else if(factory_in_test){
		LOG_INF("Enter Facotry_test\n");
	}else{
		LOG_INF("Enter undefine test\n");
	}

	if (fcc_uart_init()) {
		return;
	}
	k_sleep(K_MSEC(10));

	flags = irq_lock();
	k_sched_lock();

	k_busy_wait(1000);
	sys_write32(sys_read32(WD_CTL) & ~(1 << 4), WD_CTL);

#if 0
	*((REG32)(JTAG_CTL)) &= (~(0x13130000));   //disable BT jtag
	//	 *((REG32)(JTAG_CTL)) |= (3<<JTAG_CTL_BTSWMAP_SHIFT);	  //gpio 41/42
	//	 *((REG32)(JTAG_CTL)) |= (2<<JTAG_CTL_BTSWMAP_SHIFT);	  //gpio 77/78
	//	 *((REG32)(JTAG_CTL)) |= (1<<JTAG_CTL_BTSWMAP_SHIFT);	  //gpio 38/39
	*((REG32)(JTAG_CTL)) |= (0<<16);	  //gpio 17/18
	*((REG32)(JTAG_CTL)) |= (1<<20);			// enable BT ck802 jtag
#endif

	fcc_Running = 1;

	while (fcc_Running) {
		if (*cmd_reg_write == 0x88888888) {
	        *((REG32)(*cmd_reg_write_addr)) = *cmd_reg_write_val;
			LOG_INF("cmd_reg_write: 0x%x\n", *cmd_reg_write_addr );
			*cmd_reg_write = 0;
		}

		if (*cmd_reg_read == 0x88888888) {
	        *cmd_reg_read_val = *((REG32)(*cmd_reg_read_addr));
			LOG_INF("cmd_reg_read: %x\n", *cmd_reg_read_addr );
			*cmd_reg_read = 0;
		}

		if (*cmd_uart_write == 0x88888888) {
			LOG_INF("cmd_uart_write: 0x%02x\n", *cmd_uart_write_val);
			fcc_uart_write((uint8_t)(*cmd_uart_write_val));
			*cmd_uart_write = 0;
		}

	    if (*cmd_uart_read == 0x88888888) {
			if (fcc_uart_read_no_wait(&data_value)) {
				/* Not block */
			} else {
				*cmd_uart_read_val = data_value;
				LOG_INF("cmd_uart_read: 0x%02x\n", *cmd_uart_read_val);
				*cmd_uart_read = 0;
			}
	    }

		if (*cmd_uart_read_nowait == 0x88888888) {
			if (fcc_uart_read_no_wait(&data_value)) {
				data_value = 0x88;
			}

			*cmd_uart_read_nowait_val = data_value;
			*cmd_uart_read_nowait = 0;
			if(*cmd_uart_read_nowait_val != 0x88){
				LOG_INF("cmd_uart_read_nowait_val: 0x%02x\n", *cmd_uart_read_nowait_val);
			}
		}

		if (*cmd_efuse_write == 0x88888888) {
			LOG_INF("Failed, bt core cmd_efuse_write wait replace by 0x88888880\n");
		} else if (*cmd_efuse_write == 0x88888880) {
			LOG_INF("cmd_efuse_write addr 0x%x value 0x%x \n", *cmd_efuse_write_addr, *cmd_efuse_write_val);
			if (Efuse_Write_Type(*cmd_efuse_write_val, *cmd_efuse_write_addr)) {
				LOG_INF("cmd_efuse_write failed addr 0x%x value 0x%x \n", *cmd_efuse_write_addr, *cmd_efuse_write_val);
			}
			*cmd_efuse_write = 0;
		}

		if (*cmd_efuse_read == 0x88888888) {
			LOG_INF("Failed, bt core cmd_efuse_read wait replace by 0x88888880\n");
		} else if (*cmd_efuse_read == 0x88888880) {
			if (Efuse_Read_Type(*cmd_efuse_read_addr, cmd_efuse_read_val)) {
				LOG_INF("cmd_efuse_read failed addr 0x%x value 0x%x\n", *cmd_efuse_read_addr, *cmd_efuse_read_val);
			} else {
				LOG_INF("cmd_efuse_read addr 0x%x value 0x%x\n", *cmd_efuse_read_addr, *cmd_efuse_read_val);
			}
			*cmd_efuse_read = 0;
		}

		if (*cmd_rf_printf == 0x88888888) {
			LOG_INF("cmd_rf_printf %s\n", (const char *)cmd_rf_printf_addr);
			*cmd_rf_printf = 0;
		}

		if (*cmd_bt_test_end == 0x88888888) {
			LOG_INF("cmd_bt_test_end\n");
			*cmd_bt_test_end = 0;
			break;
		}
	}

#if (UART_ID == 0)
	fcc_exit_retore_uart();
#endif

	k_sched_unlock();
	irq_unlock(flags);
}
#endif

int fcc_init(int core)
{
	int err;

#ifdef CONFIG_BT_FCC_TEST
	printk("enter FCC TEST\n");
#else
	printk("please define CONFIG_BT_FCC_TEST\n");
#endif

    sys_write32(sys_read32(CMU_MEMCLKSRC1) & (~(BIT(14))), CMU_MEMCLKSRC1);

	fcc_in_test = 1;
	err = btdrv_fcc_init();
	if (err) {
		return -EINVAL;
	}

	printk("FCC TEST Core(%d) \n", core);
	return 0;
}

int fcc_deinit(void)
{
	printk("exit FCC TEST\n");

	fcc_Running = 0;
	k_sleep(K_MSEC(10));
	btdrv_fcc_exit();

	fcc_in_test = 0;
	return 0;
}

bool bt_fcc_is_in_test(void)
{
	return fcc_in_test ? true : false;
}

int srrc_init(int core)
{
	int err;

#ifdef CONFIG_BT_FCC_TEST
	printk("enter SRRC TEST\n");
#else
	printk("please define CONFIG_BT_FCC_TEST\n");
#endif
    sys_write32(sys_read32(CMU_MEMCLKSRC1) & (~(BIT(14))), CMU_MEMCLKSRC1);

	srrc_in_test = 1;
	err = btdrv_fcc_init();
	if (err) {
		return -EINVAL;
	}

	printk("SRRC TEST Core(%d) \n", core);
	return 0;
}

int srrc_deinit(void)
{
	printk("exit SRRC TEST\n");

	fcc_Running = 0;
	k_sleep(K_MSEC(10));
	btdrv_fcc_exit();

	srrc_in_test = 0;
	return 0;
}

bool bt_srrc_is_in_test(void)
{
	return srrc_in_test ? true : false;
}

int factory_test_init(int core)
{
	int err;

#ifdef CONFIG_BT_FCC_TEST
	printk("enter FATORY_TEST\n");
#else
	printk("please define CONFIG_BT_FCC_TEST\n");
#endif
	sys_write32(sys_read32(CMU_MEMCLKSRC1) & (~(BIT(14))), CMU_MEMCLKSRC1);

	factory_in_test = 1;
	err = btdrv_fcc_init();
	if (err) {
		return -EINVAL;
	}

	printk("FACTORY_TEST Core(%d) \n", core);
	return 0;
}

int factory_test_deinit(void)
{
	printk("exit FACTORY_TEST\n");

	k_sleep(K_MSEC(10));
	btdrv_fcc_exit();

	factory_in_test = 0;
	return 0;
}

int nst_init(int core)
{
	int err;

#ifdef CONFIG_BT_FCC_TEST
	printk("enter NS TEST\n");
#else
	printk("please define CONFIG_BT_FCC_TEST\n");
#endif
    sys_write32(sys_read32(CMU_MEMCLKSRC1) & (~(BIT(14))), CMU_MEMCLKSRC1);

	nst_in_test = 1;
	err = btdrv_fcc_init();
	if (err) {
		return -EINVAL;
	}

	printk("NS TEST Core(%d) \n", core);
	return 0;
}

int nst_deinit(void)
{
	printk("exit NS TEST\n");

	fcc_Running = 0;
	k_sleep(K_MSEC(10));
	btdrv_fcc_exit();

	nst_in_test = 0;
	return 0;
}

bool bt_nst_is_in_test(void)
{
	return (nst_in_test || factory_in_test) ? true : false;
}
