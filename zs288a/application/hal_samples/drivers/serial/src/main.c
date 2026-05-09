/*
 * Copyright (c) 2015 Intel Corporation
 * Copyright (c) 2018 Nordic Semiconductor
 * Copyright (c) 2019 Centaur Analytics, Inc
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/reset.h>
#include <zephyr/sys/printk.h>
#include <stdbool.h>
#include <string.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/dma.h>
#include <zephyr/drivers/watchdog.h>
#include <zephyr/sys/ring_buffer.h>
#include <drivers/uart_dma.h>
#include <drivers/hrtimer.h>
#include <soc_regs.h>
#include <soc_gpio.h>
#include <mem_manager.h>

typedef struct {
	struct device *uart_dev;
	struct uart_config uart_cfg;

	struct ring_buf rx_ringbuf;
	uint8_t *rx_fbuf;
	uint8_t *temp_buff;
	struct hrtimer timer;

	uint32_t moved_bytes;
	uint32_t rx_no_data_counter;
	struct k_sem rx_sem;

	uint32_t display_data_len;
	uint8_t *display_buff;

	volatile bool need_stop_rx;
} uart_sample_ctx_t;


uart_sample_ctx_t g_uart_sample_ctx;

#define UARTNODE(idx)	DT_NODELABEL(uart##idx)

#define PROP(idx, prop)	DT_PROP(UARTNODE(idx), prop)
#define HAS_PROP(idx, prop)	DT_NODE_HAS_PROP(UARTNODE(idx), prop)

#define REG_BASE(idx) DT_REG_ADDR(UARTNODE(idx))
#define BAUDRATE(idx)	PROP(idx, current_speed)

#define DATA_SIZE (100)
#define UART_DMA_RX_TEMP_BUF_SIZE (64)
#define UART_DMA_RX_DISP_BUF_SIZE (128)
#define UART_DMA_RX_RING_BUF_SIZE (128)
#define UART_RX_DMA_TIMEOUT_US   (2000)

/* UART1 use gpio46/47 
	 UART2 use gpio8/9 
	 UART3 use gpio12/13 */
#define TEST_USE_UART_IDX (1)

#ifndef WDT_MAX_WINDOW
#define WDT_MAX_WINDOW 5000U
#endif

static volatile bool data_transmitted;
static volatile bool data_received;
static int char_sent;
static const char fifo_data[] = "This is a FIFO test.\n";

#ifdef CONFIG_UART_INTERRUPT_DRIVEN

static void uart_fifo_callback(const struct device *dev, void *user_data)
{
	uint8_t recvData;
	static int tx_data_idx=0;
	int ret;

	ARG_UNUSED(user_data);

	/* Verify uart_irq_update() */
	if (!uart_irq_update(dev)) {
		return;
	}

	/* Verify uart_irq_tx_ready() */
	/* Note that TX IRQ may be disabled, but uart_irq_tx_ready() may
	 * still return true when ISR is called for another UART interrupt,
	 * hence additional check for i < DATA_SIZE.
	 */
	if (uart_irq_tx_ready(dev) && char_sent < DATA_SIZE) {
		/* We arrive here by "tx ready" interrupt, so should always
		 * be able to put at least one byte into a FIFO. If not,
		 * well, we'll fail test.
		 */
		ret = uart_fifo_fill(dev, (uint8_t *)&fifo_data[tx_data_idx],
				     sizeof(fifo_data)-tx_data_idx);
		if (ret > 0) {
			data_transmitted = true;
			char_sent += ret;
			tx_data_idx += ret;
			if(tx_data_idx >= sizeof(fifo_data)) {
				tx_data_idx = 0;
			}
		} else {
			uart_irq_tx_disable(dev);
			return;
		}

		if (char_sent >= DATA_SIZE) {
			/* If we transmitted everything, stop IRQ stream,
			 * otherwise main app might never run.
			 */
			uart_irq_tx_disable(dev);
		}
	}

	/* Verify uart_irq_rx_ready() */
	if (uart_irq_rx_ready(dev)) {
		/* Verify uart_fifo_read() */
		uart_fifo_read(dev, &recvData, 1);
		printk("recvData: %c\n", recvData);

		if ((recvData == '\n') || (recvData == '\r')) {
			data_received = true;
		}
	}
}

static int test_fifo_read(void)
{
	/* Verify uart_irq_callback_set() */
	uart_irq_callback_set(g_uart_sample_ctx.uart_dev, uart_fifo_callback);

	/* Enable Tx/Rx interrupt before using fifo */
	/* Verify uart_irq_rx_enable() */
	uart_irq_rx_enable(g_uart_sample_ctx.uart_dev);

	printk("Please send characters to serial console\n");

	data_received = false;
	while (data_received == false) {
		/* Allow other thread/workqueue to work. */
		//k_yield();
		k_sleep(K_MSEC(500));
	}

	if(uart_err_check(g_uart_sample_ctx.uart_dev) != 0) {
		printk("uart error!\n");
	} else {
		//printk("no uart error!\n");
	}

	/* Verify uart_irq_rx_disable() */
	uart_irq_rx_disable(g_uart_sample_ctx.uart_dev);

	return 0;
}

static int test_fifo_fill(void)
{
	char_sent = 0;

	/* Verify uart_irq_callback_set() */
	uart_irq_callback_set(g_uart_sample_ctx.uart_dev, uart_fifo_callback);

	/* Enable Tx/Rx interrupt before using fifo */
	/* Verify uart_irq_tx_enable() */
	uart_irq_tx_enable(g_uart_sample_ctx.uart_dev);

    printk("fifo fill!\n");
	k_sleep(K_MSEC(500));

	/* Verify uart_irq_tx_disable() */
	uart_irq_tx_disable(g_uart_sample_ctx.uart_dev);

	if (!data_transmitted) {
		return -1;
	}

	if(uart_err_check(g_uart_sample_ctx.uart_dev) != 0) {
		printk("uart error!\n");
	} else {
		//printk("no uart error!\n");
	}

	if (char_sent >= DATA_SIZE) {
		return 0;
	} else {
		return -1;
	}
}


/* @test uart irq api */
int uart_irq_api_test(void)
{
	int result;

	result = test_fifo_fill();
	if(result == 0) {
		printk("fifo fill test pass!\n");
	} else {
		printk("fifo fill test fail!\n");
	}

	test_fifo_read();

	printk("fifo read test pass!\n");

	return 0;
}

#endif


#ifdef CONFIG_UART_DMA_DRIVEN

static __aligned(4) const char uart_dma_send_string[] = {"This is a uart dma send string!\n"};
static uint32_t dma_send_length;
static char uart_dma_send_string_ram[64];


static void dma_stop_tx(void)
{
	unsigned int lock;
	
	lock = irq_lock();

	uart_acts_dma_send_stop(g_uart_sample_ctx.uart_dev);
	
	irq_unlock(lock);
}

static int dma_start_tx(void)
{
	unsigned int lock;
	
	lock = irq_lock();
	uart_dma_send(g_uart_sample_ctx.uart_dev, (char *)uart_dma_send_string_ram, sizeof(uart_dma_send_string));
	irq_unlock(lock);

	return 0;
}

static void uart_dma_callback(const struct device *dev, void *arg, uint32_t ch,  int error)
{
	dma_send_length += sizeof(uart_dma_send_string);

	dma_stop_tx();
	if(dma_send_length < DATA_SIZE) {
		printk("dma send length: %d, continue\n", dma_send_length);
		dma_start_tx();
	} else {
		printk("dma send length: %d, finish\n", dma_send_length);
	}
}


int test_uart_dma_send(void)
{
	dma_send_length = 0;
	memset(uart_dma_send_string_ram, 0, 64);
	memcpy(uart_dma_send_string_ram, uart_dma_send_string, sizeof(uart_dma_send_string));
	
	if(uart_dma_send_init(g_uart_sample_ctx.uart_dev, uart_dma_callback, NULL)) {
		printk("uart dma send init fail!\n");
		return -1;
	}
	uart_fifo_switch(g_uart_sample_ctx.uart_dev, 1, UART_FIFO_TYPE_DMA);
	
	uart_dma_send(g_uart_sample_ctx.uart_dev, (char *)uart_dma_send_string_ram, sizeof(uart_dma_send_string));

	while(1) {
		if(dma_send_length >= DATA_SIZE) {
			break;
		}

		sys_write32(sys_read32(WD_CTL) | (1<<0), WD_CTL);
		k_sleep(K_MSEC(500));
	}

	uart_dma_send_exit(g_uart_sample_ctx.uart_dev);
	uart_fifo_switch(g_uart_sample_ctx.uart_dev, 1, UART_FIFO_TYPE_CPU);
	return 0;
}


void uart_ctrl_rx_dma_start(struct device *dev)
{
    uart_dma_receive(dev, g_uart_sample_ctx.temp_buff, UART_DMA_RX_TEMP_BUF_SIZE);

    /* timeout后检查数据是否收完
     */
    hrtimer_start(&g_uart_sample_ctx.timer, UART_RX_DMA_TIMEOUT_US, 0);
}

static void uart_ctrl_rx_dma_handler(const struct device *dma_dev, void *user_data,
			       uint32_t channel, int status)
{
	uint8_t *p_temp_buff;
	int num;

	//printk("dma handle: %d\n", status);
	
    hrtimer_stop(&g_uart_sample_ctx.timer);

	p_temp_buff = g_uart_sample_ctx.temp_buff + g_uart_sample_ctx.moved_bytes;
	if (status) {
		if (g_uart_sample_ctx.moved_bytes >= UART_DMA_RX_TEMP_BUF_SIZE/2) {
			//already read by timer
			num = 0;
			printk("already read by timer, %d\n", g_uart_sample_ctx.moved_bytes);
		} else {
			num = UART_DMA_RX_TEMP_BUF_SIZE/2 - g_uart_sample_ctx.moved_bytes;
			g_uart_sample_ctx.moved_bytes = UART_DMA_RX_TEMP_BUF_SIZE/2;
		}
	} else {
		if (g_uart_sample_ctx.moved_bytes < UART_DMA_RX_TEMP_BUF_SIZE/2) {
			//already read by timer
			num = 0;
			printk("already read by timer, %d\n", g_uart_sample_ctx.moved_bytes);
		} else {
			num = UART_DMA_RX_TEMP_BUF_SIZE - g_uart_sample_ctx.moved_bytes;
			g_uart_sample_ctx.moved_bytes = 0;
		}
	}

	if (num > 0) {
		printk("dma read %d,%d @ %d\n", num, g_uart_sample_ctx.moved_bytes, k_cycle_get_32());
		ring_buf_put(&g_uart_sample_ctx.rx_ringbuf, p_temp_buff, num);
	}

	g_uart_sample_ctx.rx_no_data_counter = 0;

	k_sem_give(&g_uart_sample_ctx.rx_sem);

    hrtimer_start(&g_uart_sample_ctx.timer, UART_RX_DMA_TIMEOUT_US, 0);
}

static void timer_handler(struct hrtimer *timer, void *expiry_fn_arg)
{
    int count, len, newdata_len;

	//printk("timer handle\n");

    hrtimer_stop(timer);

	count = uart_dma_receive_status(g_uart_sample_ctx.uart_dev);
	
    /* DMA 当前已接收到的数据?
     */
    len = UART_DMA_RX_TEMP_BUF_SIZE - count;
	newdata_len = 0;

	//printk("len: %d\n", len);

    if (len > UART_DMA_RX_TEMP_BUF_SIZE/2) {
		if (len > g_uart_sample_ctx.moved_bytes) {
			if (g_uart_sample_ctx.moved_bytes < UART_DMA_RX_TEMP_BUF_SIZE/2) {
				printk("timer_handler read over 1half %d,%d\n", g_uart_sample_ctx.moved_bytes, len);
			}
			//tail half
			ring_buf_put(&g_uart_sample_ctx.rx_ringbuf, g_uart_sample_ctx.temp_buff + g_uart_sample_ctx.moved_bytes, \
					len - g_uart_sample_ctx.moved_bytes);
			
			newdata_len = len - g_uart_sample_ctx.moved_bytes;
			g_uart_sample_ctx.moved_bytes = len;
			//printk("tail: %d @ %d\n", g_uart_sample_ctx.moved_bytes, k_cycle_get_32());
		}
    } else {
		//head half
		if (len > g_uart_sample_ctx.moved_bytes) {
			if (g_uart_sample_ctx.moved_bytes >= UART_DMA_RX_TEMP_BUF_SIZE/2) {
				printk("timer_handler read over 2half %d,%d\n", g_uart_sample_ctx.moved_bytes, len);
				printk("just read part of tail this time\n");
				len = UART_DMA_RX_TEMP_BUF_SIZE;
			}
        	ring_buf_put(&g_uart_sample_ctx.rx_ringbuf, g_uart_sample_ctx.temp_buff + g_uart_sample_ctx.moved_bytes, \
				len - g_uart_sample_ctx.moved_bytes);
				
			newdata_len = len - g_uart_sample_ctx.moved_bytes;
			g_uart_sample_ctx.moved_bytes = len;
			//printk("head: %d @%d\n", g_uart_sample_ctx.moved_bytes, k_cycle_get_32());
		}
    }

	if (g_uart_sample_ctx.moved_bytes == UART_DMA_RX_TEMP_BUF_SIZE) {
		g_uart_sample_ctx.moved_bytes = 0;
	}

	if (newdata_len > 0) {
		g_uart_sample_ctx.rx_no_data_counter = 0;
	} else {
		g_uart_sample_ctx.rx_no_data_counter++;
	}
	
	k_sem_give(&g_uart_sample_ctx.rx_sem);

	hrtimer_start(&g_uart_sample_ctx.timer, UART_RX_DMA_TIMEOUT_US, 0);
}


int uart_read_to_display(uint8_t *data, uint32_t size, uint32_t timeout_ms)
{
    int count, rx_size;
    uint32_t prev_uptime, cur_uptime;
    uint32_t size_ori = size;

    prev_uptime = k_uptime_get_32();

    rx_size = 0;
    while (0 != size) {
        count = ring_buf_get(&g_uart_sample_ctx.rx_ringbuf, data, size);

        rx_size += count;

        if(data){
            data += count;
        }

        size -= count;

        if (0 == size)
            break;

        cur_uptime = k_uptime_get_32();
        if (cur_uptime - prev_uptime >= timeout_ms)
            break;

        k_sem_take(&g_uart_sample_ctx.rx_sem, K_MSEC(1));
    }

    if(rx_size < size_ori) {
       printk("read: %d, %d \n", size_ori, rx_size);
    }

    return rx_size;
}


int test_uart_dma_receive(void)
{
	int read_size;
	
    g_uart_sample_ctx.temp_buff = mem_malloc(UART_DMA_RX_TEMP_BUF_SIZE);
	if (!g_uart_sample_ctx.temp_buff) {
		printk("rx tempbuff malloc fail!\n");
		return -1;
	}

	g_uart_sample_ctx.display_buff = mem_malloc(UART_DMA_RX_DISP_BUF_SIZE);
	if (!g_uart_sample_ctx.display_buff) {
		printk("rx displaybuff malloc fail!\n");
		return -1;
	}

    g_uart_sample_ctx.rx_fbuf = mem_malloc(UART_DMA_RX_RING_BUF_SIZE);
	if (!g_uart_sample_ctx.rx_fbuf) {
		printk("rx ringbuff malloc fail!\n");
		return -1;
	}
	
	ring_buf_init(&g_uart_sample_ctx.rx_ringbuf, UART_DMA_RX_RING_BUF_SIZE, g_uart_sample_ctx.rx_fbuf);

	hrtimer_init(&g_uart_sample_ctx.timer, timer_handler, NULL);

	k_sem_init(&g_uart_sample_ctx.rx_sem, 0, 1);

    uart_dma_receive_init(g_uart_sample_ctx.uart_dev, uart_ctrl_rx_dma_handler, NULL);
    uart_rx_dma_switch(g_uart_sample_ctx.uart_dev, 1, NULL, NULL);
    uart_ctrl_rx_dma_start(g_uart_sample_ctx.uart_dev);	

	while(1) {
		read_size = uart_read_to_display(g_uart_sample_ctx.display_buff, UART_DMA_RX_DISP_BUF_SIZE, 5000);
		if(read_size > 0) {
			g_uart_sample_ctx.display_data_len += read_size;
			printk("Rev len: %d\n", g_uart_sample_ctx.display_data_len);
			printk("Rev data: %s\n", g_uart_sample_ctx.display_buff);

			if(g_uart_sample_ctx.display_data_len > DATA_SIZE) {
				break;
			}
		}

		k_sleep(K_MSEC(500));
	}

	hrtimer_stop(&g_uart_sample_ctx.timer);

	uart_dma_receive_exit(g_uart_sample_ctx.uart_dev);
	uart_rx_dma_switch(g_uart_sample_ctx.uart_dev, 0, NULL, NULL);

	if(g_uart_sample_ctx.display_buff) {
		mem_free(g_uart_sample_ctx.display_buff);
	}

	if(g_uart_sample_ctx.temp_buff) {
		mem_free(g_uart_sample_ctx.temp_buff);
	}	

	if (g_uart_sample_ctx.rx_fbuf) {
		mem_free(g_uart_sample_ctx.rx_fbuf);
	}	

	return 0;
}

int	uart_dma_api_test(void)
{
	int result;

	result = test_uart_dma_send();
	if(result == 0) {
		printk("uart dma send test pass!\n");
	} else {
		printk("uart dma send test fail!\n");
	}

	result = test_uart_dma_receive();
	if(result == 0) {
		printk("uart dma receive test pass!\n");
	} else {
		printk("uart dma receive test fail!\n");
	}	

	return 0;
}


static void uart_irq_callback(const struct device *dev, void *user_data)
{
	int ret;
	uint32_t pending_len;

	ARG_UNUSED(user_data);

	ret = uart_irq_is_rxto_pending(dev);
	if(ret != 0) {
		//rx timeout pending
		uart_clear_rxto_pending(dev);

		//disable rxto irq
		uart_irq_rxto_disable(dev);

		pending_len = uart_dma_receive_status(dev);
		printk("pending len: %d, receive len: %d\n", pending_len, \
			UART_DMA_RX_TEMP_BUF_SIZE - pending_len);

		g_uart_sample_ctx.need_stop_rx = true;

		printk("need exit!\n");
	}
}


static void uart_ctrl_rx_dma_handler_new(const struct device *dma_dev, void *user_data,
			       uint32_t channel, int status)
{
	printk("dma handle: %d\n", status);

	if (status == 0) {
		g_uart_sample_ctx.need_stop_rx = true;
		printk("transfer complete, exit!\n");
	}
}

int uart_dma_rx_test_new(void)
{
    g_uart_sample_ctx.temp_buff = mem_malloc(UART_DMA_RX_TEMP_BUF_SIZE);
	if (!g_uart_sample_ctx.temp_buff) {
		printk("rx tempbuff malloc fail!\n");
		return -1;
	}

	uart_irq_callback_set(g_uart_sample_ctx.uart_dev, uart_irq_callback);

    uart_dma_receive_init(g_uart_sample_ctx.uart_dev, uart_ctrl_rx_dma_handler_new, NULL);
    uart_rx_dma_switch(g_uart_sample_ctx.uart_dev, 1, NULL, NULL);
	uart_dma_receive(g_uart_sample_ctx.uart_dev, g_uart_sample_ctx.temp_buff, UART_DMA_RX_TEMP_BUF_SIZE);

	printk("enable rxto irq!\n");
	uart_irq_rxto_enable(g_uart_sample_ctx.uart_dev, 16);
	
	while(!g_uart_sample_ctx.need_stop_rx) {
		//printk("wait!\n\n\n");
	}

	printk("remain len: %d\n", uart_dma_receive_status(g_uart_sample_ctx.uart_dev));

	printk("Rev data: %s\n", g_uart_sample_ctx.temp_buff);
	
	uart_dma_receive_exit(g_uart_sample_ctx.uart_dev);
	uart_rx_dma_switch(g_uart_sample_ctx.uart_dev, 0, NULL, NULL);    

	if(g_uart_sample_ctx.temp_buff) {
		mem_free(g_uart_sample_ctx.temp_buff);
	}	

	return 0;
}

#endif


static void sample_system_reboot(void)
{
	int err;
	int wdt_channel_id;
	const struct device *const wdt = DEVICE_DT_GET(DT_ALIAS(watchdog0));

	if (!device_is_ready(wdt)) {
		printk("%s: device not ready.\n", wdt->name);
		return;
	}

	struct wdt_timeout_cfg wdt_config = {
		/* Reset SoC when watchdog timer expires. */
		.flags = WDT_FLAG_RESET_SOC,

		/* Expire watchdog after max window */
		.window.min = 0,
		.window.max = WDT_MAX_WINDOW,
	};

	/* Set up watchdog callback. */
	wdt_config.callback = NULL;

	wdt_channel_id = wdt_install_timeout(wdt, &wdt_config);
	if (wdt_channel_id == -ENOTSUP) {
		printk("Watchdog flag error!\n");
		return;
	}
	if (wdt_channel_id < 0) {
		printk("Watchdog install error\n");
		return;
	}

	err = wdt_setup(wdt, 0);
	if (err < 0) {
		printk("Watchdog setup error\n");
		return;
	}	
	
	/* Waiting for the SoC reset. */
	printk("Waiting for reset...\n");
	while(1) {
		k_sleep(K_MSEC(100));
	};
}



/* uart driver samples */
int main(void)
{
	int cnt;
	char receive_char;
	char poll_out_sting[]="This is a poll out string!\n";

	memset(&g_uart_sample_ctx, 0, sizeof(uart_sample_ctx_t));

#if (TEST_USE_UART_IDX == 1)
	g_uart_sample_ctx.uart_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(UARTNODE(1)));
#elif (TEST_USE_UART_IDX == 2)
	g_uart_sample_ctx.uart_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(UARTNODE(2)));
#else
	g_uart_sample_ctx.uart_dev = (struct device *)device_get_binding(DEVICE_DT_NAME(UARTNODE(3)));
#endif

	if(g_uart_sample_ctx.uart_dev == NULL){
		printk("no uart sample device!\n");
		return -1;
	} else {
#if (TEST_USE_UART_IDX == 1)			
		printk("test uart dev: %s\n", DEVICE_DT_NAME(UARTNODE(1)));
#elif (TEST_USE_UART_IDX == 2)
		printk("test uart dev: %s\n", DEVICE_DT_NAME(UARTNODE(2)));
#else
		printk("test uart dev: %s\n", DEVICE_DT_NAME(UARTNODE(3)));
#endif
	}

	//normal api
	printk("set uart config!\n");
#if (TEST_USE_UART_IDX == 1)	
	g_uart_sample_ctx.uart_cfg.baudrate = BAUDRATE(1);
#elif (TEST_USE_UART_IDX == 2)
	g_uart_sample_ctx.uart_cfg.baudrate = BAUDRATE(2);
#else
	g_uart_sample_ctx.uart_cfg.baudrate = BAUDRATE(3);
#endif

	g_uart_sample_ctx.uart_cfg.parity = 0;
	g_uart_sample_ctx.uart_cfg.stop_bits = 1; //1 stop bit
	g_uart_sample_ctx.uart_cfg.data_bits = 3; //8 data bit
	g_uart_sample_ctx.uart_cfg.flow_ctrl = 0; //no flow ctrl
	uart_configure(g_uart_sample_ctx.uart_dev, &g_uart_sample_ctx.uart_cfg);

	memset(&g_uart_sample_ctx.uart_cfg, 0, sizeof(struct uart_config));
	printk("get uart config!\n");
	uart_config_get(g_uart_sample_ctx.uart_dev, &g_uart_sample_ctx.uart_cfg);
	printk("br:%d,parity:%d,stop_bits:%d,data_bits:%d,flow_ctrl:%d\n", \
		g_uart_sample_ctx.uart_cfg.baudrate,\
		g_uart_sample_ctx.uart_cfg.parity,\
		g_uart_sample_ctx.uart_cfg.stop_bits,\
		g_uart_sample_ctx.uart_cfg.data_bits,\
		g_uart_sample_ctx.uart_cfg.flow_ctrl);

	printk("test uart dma rx new!\n");
	uart_dma_rx_test_new();

	printk("please enter char!\n");
	uart_poll_in(g_uart_sample_ctx.uart_dev, &receive_char);
	printk("poll in char: %c\n", receive_char);
	k_sleep(K_MSEC(1000));

	for(cnt=0; cnt<sizeof(poll_out_sting); cnt++) {
		uart_poll_out(g_uart_sample_ctx.uart_dev, poll_out_sting[cnt]);
	}

	k_sleep(K_MSEC(1000));
	
#ifdef CONFIG_UART_INTERRUPT_DRIVEN
	uart_irq_api_test();
#endif

	k_sleep(K_MSEC(1000));

#ifdef CONFIG_UART_DMA_DRIVEN
	uart_dma_api_test();
#endif

	printk("Serial Sample Run Finish!");

	//wait reboot
	sample_system_reboot();	

	return 0;
}

