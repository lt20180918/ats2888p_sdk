/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <string.h>
#include <zephyr/drivers/uart.h>
#include <drivers/uart_dma.h>
#include "cbuf.h"
#include <debug/actions_exception.h>
#include <linker/section_tags_acts.h>
#include <zephyr/drivers/flash.h>
#include <drivers/flash/acts_flash_api_extensions.h>
#include "brom_interface.h"


#define TRUE    1
#define FALSE   0

#define DT_DRV_COMPAT	actions_acts_uart

#define DTS_CHOSEN zephyr_console



static printk_ctx_t g_pr_ctx;

#if 1
#ifdef CONFIG_SOC_NO_PSRAM
__in_section_unique(trace.printk_buffer.noinit)
#endif
static unsigned char dma_printk_buffer[CONFIG_DMA_PRINTK_BUF_SIZE] __aligned(4);
#endif

static int acts_dma_send_stop(void *dev)
{
	return uart_acts_dma_send_stop((struct device *)dev);
}
static  int acts_dma_send(void *dev, char *s, int len)
{
	return uart_dma_send((struct device *)dev, s, len);
}
static int acts_dma_send_complete(void *dev)
{
	return  uart_acts_dma_send_complete((struct device *)dev);
}

static  int64_t soc_uptime_get(void)
{
	return k_uptime_get();
}


const printk_dma_cb_t rom_dma_cb = {
    .dma_send_stop = acts_dma_send_stop,
	.dma_send = acts_dma_send,
	.dma_send_complete = acts_dma_send_complete,
	.soc_uptime_get_ms = soc_uptime_get,
};


/*brom*/


/*export*/
const lib_misc_api_t *p_fun_misc; 
static void brom_dma_callback(printk_ctx_t *ctx)
{
	p_fun_misc->p_brom_dma_callback(ctx);
}

void brom_dma_send_sync(printk_ctx_t *ctx)
{
	p_fun_misc->p_brom_dma_send_sync(ctx);
}

static void brom_vprintk(printk_ctx_t *pctx, const char *fmt, va_list args)
{
	p_fun_misc->p_brom_vprintk(pctx, fmt, args);
}

static int brom_dma_send_buf(printk_ctx_t *pctx, const uint8_t *buf, int len)
{
	return p_fun_misc->p_brom_dma_send_buf(pctx, buf, len);
}

static int brom_dma_send_buf_ex(printk_ctx_t *pctx, const uint8_t *buf, int len)
{
	return p_fun_misc->p_brom_dma_send_buf_ex(pctx, buf, len);
}

static int brom_dma_std_out(printk_ctx_t *pctx, int c)
{
	return p_fun_misc->p_brom_dma_std_out(pctx, c);
}

/*end brom*/



static void uart_dma_callback(const struct device *dev, void *arg, uint32_t ch,  int error)
{
	printk_ctx_t *ctx = (printk_ctx_t *)arg;
	brom_dma_callback(ctx);	
}

static int uart_dma_switch(printk_ctx_t *ctx, unsigned int use_dma)
{
	if(use_dma) {
		if(uart_dma_send_init(ctx->uart_dev, uart_dma_callback, ctx)) {
			return -1;
		}
		uart_fifo_switch(ctx->uart_dev, 1, UART_FIFO_TYPE_DMA);
	} else {
		uart_dma_send_stop(ctx->uart_dev);
		uart_fifo_switch(ctx->uart_dev, 1, UART_FIFO_TYPE_CPU);
	}
	
	return 0;
}

extern void __vprintk(const char *fmt, va_list ap);

#ifdef CONFIG_PRINTK
void vprintk(const char *fmt, va_list args)
{
	printk_ctx_t *pctx = &g_pr_ctx;	
	if(!pctx->init){
		__vprintk(fmt, args);
		return ;
	}	
	if(pctx->panic){
		brom_dma_send_sync(pctx);
		k_busy_wait(100000); //wait fifo send finshed
		uart_dma_switch(pctx, 0); // CPU
		pctx->init = FALSE;
		__vprintk(fmt, args);
		return;
	}
	brom_vprintk(pctx, fmt, args);
}
#endif

int uart_dma_send_buf(const uint8_t *buf, int len)
{
	printk_ctx_t *pctx = &g_pr_ctx;	
	if(!pctx->init){
		k_str_out((char *)buf, len);
		return len;
	}
	return brom_dma_send_buf(pctx, buf, len);
}

int uart_dma_send_buf_ex(const uint8_t *buf, int len)
{
	printk_ctx_t *pctx = &g_pr_ctx;
	if(!pctx->init){
		k_str_out((char *)buf, len);
		return len;
	}
	return brom_dma_send_buf_ex(pctx, buf, len);
}

int uart_dma_send_buf_prepare(const uint8_t *buf, int len)
{
	printk_ctx_t *pctx = &g_pr_ctx;
	int ret;

	if(!pctx->init){
		k_str_out((char *)buf, len);
		return len;
	}

	ret = brom_dma_send_buf(pctx, buf, len);
	return ret;
}

void uart_dma_send_buf_prepare_over(void)
{
      //brom_dma_send_buf(&g_pr_ctx, NULL, 0);
}


void cpu_trace_enable(int enable);
void trace_set_panic(void)
{
		const struct device *dev;
		printk_ctx_t *pctx = &g_pr_ctx;

#ifdef CONFIG_SPINOR_ACTS
		dev = device_get_binding(DEVICE_DT_NAME(DT_NODELABEL(spinor)));
		if(dev){
			printk("nor set panic flag\n");
			flash_ex_op(dev, FLASH_ACTS_EX_OP_OS_PANIC, (uintptr_t)NULL, NULL);
		}
#endif
#ifdef CONFIG_FLASH_SD_ACTS
		dev = device_get_binding("flash_sd");
		if(dev){
			flash_ex_op(dev, FLASH_ACTS_EX_OP_OS_PANIC, (uintptr_t)NULL, NULL);
		}
#endif

	//printk("$$---trace_set_panic-----##\n");
	pctx->panic = 1;
	//printk("---trace_set_panic end-----\n");
#ifdef CONFIG_SOC_LEOPARD
	cpu_trace_enable(0);
#endif

	exception_init();
}



#if defined(CONFIG_STDOUT_CONSOLE)
extern void __stdout_hook_install(int (*hook)(int));
#else
#define __stdout_hook_install(x) \
	do {    /* nothing */	 \
	} while ((0))
#endif


/* use dma do standard out */
static int dma_std_out(int c)
{
	if(!g_pr_ctx.init) {
		return 0;
	}
	brom_dma_std_out(&g_pr_ctx, c);	
	return c;
}


void printk_dma_switch(int sw_dma)
{
	printk_ctx_t *pctx = &g_pr_ctx;
	
	if(pctx->uart_dev == NULL) {
		return;
	}

	if(sw_dma){
		pctx->std_count = 0;
		printk("printk use dma\n");
		uart_dma_switch(pctx, 1);
		pctx->init = TRUE;
	}else{
		printk("printk use cpu\n");
		brom_dma_send_sync(pctx);
		k_busy_wait(1000); //wait fifo send finshed
		uart_dma_switch(pctx, 0); // CPU
		pctx->init = FALSE;
	}
}


#if defined(CONFIG_PM)
#include <zephyr/pm/pm.h>
/*call before enter sleep*/
static void printk_pm_notifier_entry(enum pm_state state)
{
	printk_dma_switch(0);
}

/*call after exit sleep*/
static void printk_pm_notifier_exit(enum pm_state state)
{
	printk_dma_switch(1);
}

static struct pm_notifier printk_notifier = {
	.state_entry = printk_pm_notifier_entry,
	.state_exit = printk_pm_notifier_exit,
};

#endif


/* printk by dma init */
static int printk_dma_init(void)
{
	printk_ctx_t *pctx = &g_pr_ctx;
	p_fun_misc = p_brom_lib->p_fun_misc;
	printk("brom printk_dma_init!\n");	

	pctx->isprint_time = 0;
	pctx->std_count = 0;
	pctx->cb = &rom_dma_cb;

	if(DT_HAS_CHOSEN(DTS_CHOSEN)) {
		pctx->uart_dev = (struct device *)DEVICE_DT_GET(DT_CHOSEN(DTS_CHOSEN));
	} else {
		pctx->uart_dev = (struct device *)DEVICE_DT_INST_GET(0);//use first instance
	}
	
	if(pctx->uart_dev == NULL){
		printk("No printk dma device!\n");
		return -1;
	}
	pctx->dma_buf_len = CONFIG_DMA_PRINTK_BUF_SIZE;
	cbuf_init(&pctx->cbuf, (void *)dma_printk_buffer, CONFIG_DMA_PRINTK_BUF_SIZE);
	
	if(uart_dma_switch(pctx, 1)) {
		printk("printk_dma_init,uart dma not config\n");
		return -1;
	}
	
	__stdout_hook_install(dma_std_out);
	
    pctx->init = TRUE;
	
#if defined(CONFIG_PRINTK_TIME_FREFIX)
	pctx->isprint_time = 1;	
#endif

#if defined(CONFIG_PM)
	pm_notifier_register(&printk_notifier);
#endif

	printk("printk dma init ok!\n");

	return 0;
}


SYS_INIT(printk_dma_init, APPLICATION, 1);

