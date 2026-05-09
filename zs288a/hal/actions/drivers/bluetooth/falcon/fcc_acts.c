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

LOG_MODULE_REGISTER(fcc, CONFIG_LOG_DEFAULT_LEVEL);

static int fcc_in_test = 0;
static int fcc_Running = 0;
static int srrc_in_test = 0;


#ifdef CONFIG_BT_FCC_TEST
#define BTNODE	DT_NODELABEL(bluetooth)
#define PROP(prop)	DT_PROP(BTNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(BTNODE, prop)

#define UART_ID PROP(bqbuart_id)

#if UART_ID == 0
	#define FCC_NS_USE_UART_0		   1
#else
	#define FCC_NS_USE_UART_0		   0
#endif


#define FCC_UART_SET_BR	115200
#define FCC_UART_STA_RFEM               BIT(5)

#if (UART_ID == 0)
#define FCC_UART_STA	UART0_STA
#define FCC_UART_RXDAT	UART0_RXDAT
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart0))
#elif (UART_ID == 1)
#define FCC_UART_STA	UART1_STA
#define FCC_UART_RXDAT	UART1_RXDAT
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart1))
#elif (UART_ID == 2)
#define FCC_UART_STA	UART2_STA
#define FCC_UART_RXDAT	UART2_RXDAT
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart2))
#elif (UART_ID == 3)
#define FCC_UART_STA	UART3_STA
#define FCC_UART_RXDAT	UART3_RXDAT
#define FCC_UART	DEVICE_DT_NAME(DT_NODELABEL(uart3))
#endif

typedef volatile unsigned int* REG32;

static struct device *uart_dev;


#if FCC_NS_USE_UART_0
#ifdef CONFIG_UART_CONSOLE
static int _stdout_hook_null(int c)
{
	(void)(c);

	return EOF;
}
#endif

static int fcc_uart_init(void)
{

	struct uart_config cfg;

	uart_dev = (struct device *)device_get_binding(FCC_UART);
	if (uart_dev == NULL) {
		printk("cannot get device %s\n", FCC_UART);
		return -ENODEV;
	}
#ifdef CONFIG_UART_CONSOLE
	extern void __printk_hook_install(int (*fn)(int));
	extern void __stdout_hook_install(int (*fn)(int));
	__printk_hook_install(_stdout_hook_null);
	__stdout_hook_install(_stdout_hook_null);
#endif

	uart_config_get(uart_dev, &cfg);
	cfg.baudrate = FCC_UART_SET_BR;
	uart_configure(uart_dev, &cfg);
#ifdef CONFIG_ACTIONS_PRINTK_DMA
	uart_dma_send_stop(uart_dev);
	uart_fifo_switch(uart_dev, 1, UART_FIFO_TYPE_CPU);
	uart_dma_receive_stop(uart_dev);
	uart_fifo_switch(uart_dev, 0, UART_FIFO_TYPE_CPU);
#endif
	uart_irq_rx_disable(uart_dev);
	uart_irq_tx_disable(uart_dev);;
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

static uint8_t fcc_uart_read_no_wait(void)
{
    uint8_t nRetVal;
    if ((*((REG32)(FCC_UART_STA)) & FCC_UART_STA_RFEM) != 0) {
        nRetVal = 0x88;
    } else {
        nRetVal = *((REG32)(FCC_UART_RXDAT));
    }
    return nRetVal;
}



#define shareram_802_m4f_base INTER_RAM_ADDR   //share ram 0//CK802:0x01068000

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

	k_sched_lock();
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

	LOG_INF("Enter FCC or Non-Signaling test mode!!\n");

	fcc_uart_init();
	k_sleep(K_MSEC(10));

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

		if(*cmd_uart_write == 0x88888888)
	    {
			LOG_INF("cmd_uart_write: 0x%02x\n", *cmd_uart_write_val);	    
	        uart_poll_out(uart_dev, *cmd_uart_write_val);
	        *cmd_uart_write = 0;
	    }
	    
	    if(*cmd_uart_read == 0x88888888)
	    {
			//LOG_INF("cmd_uart_read\n"); 
			while ((*((REG32)(FCC_UART_STA)) & FCC_UART_STA_RFEM) != 0) {	
				if (!fcc_Running){
					return;
				}
				k_usleep(1);
			}
	        uart_poll_in(uart_dev, (char*)cmd_uart_read_val);  
			LOG_INF("cmd_uart_read: 0x%02x\n", *cmd_uart_read_val);	
	        *cmd_uart_read = 0;
	    }

		if(*cmd_uart_read_nowait == 0x88888888)
	    {
	        *cmd_uart_read_nowait_val = fcc_uart_read_no_wait();  
	        *cmd_uart_read_nowait = 0;
			if(*cmd_uart_read_nowait_val != 0x88){
				LOG_INF("cmd_uart_read_nowait_val: 0x%02x\n", *cmd_uart_read_nowait_val);
			}
			else{
				//k_usleep(1);
			}
	    }

		if (*cmd_efuse_write == 0x88888888) {
			LOG_INF("cmd_efuse_write\n");
			*cmd_efuse_write = 0;
		}

		if (*cmd_efuse_read == 0x88888888) {
#if 0			
			if ((*cmd_efuse_read_addr) == 6) {
				if (soc_atp_get_fcc_param(0, cmd_efuse_read_val)) {
					*cmd_efuse_read_val = 0;
					LOG_INF("invoked efuse\n");
				}
			} else if ((*cmd_efuse_read_addr) == 7) {
				if (soc_atp_get_fcc_param(1, cmd_efuse_read_val)) {
					*cmd_efuse_read_val = 0;
					LOG_INF("invoked efuse\n");
				}
			} else {
				*cmd_efuse_read_val = 0;
			}
#endif
			//LOG_INF("cmd_efuse_read addr 0x%x value 0x%x\n", *cmd_efuse_read_addr, *cmd_efuse_read_val);
			*cmd_efuse_read = 0;
		}

		if (*cmd_rf_printf == 0x88888888) {
			LOG_INF("cmd_rf_printf %s\n", (const char *)cmd_rf_printf_addr);
			*cmd_rf_printf = 0;
		}

		if (*cmd_bt_test_end == 0x88888888) {
			LOG_INF("cmd_bt_test_end\n");
			*cmd_bt_test_end = 0;
			k_sched_unlock();
			break;
		}
	}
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



int nst_init(int core)
{
	int err;

#ifdef CONFIG_BT_FCC_TEST
	printk("enter NS TEST\n");
#else
	printk("please define CONFIG_BT_FCC_TEST\n");
#endif
	fcc_in_test = 1;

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

	fcc_in_test = 0;
	return 0;
}



bool bt_nst_is_in_test(void)
{
	return fcc_in_test ? true : false;
}




