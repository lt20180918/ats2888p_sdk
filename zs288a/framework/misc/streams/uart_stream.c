#include <stdio.h>
#include <soc.h>
#include <zephyr/kernel.h>
#include <zephyr/pm/pm.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/uart.h>
#include <drivers/uart_dma.h>
#include <zephyr/sys/ring_buffer.h>
#include <ringbuff_stream.h>
#include "uart_stream.h"

#define DMA_RXBUF_SIZE		(256)
#define RINGBUF_STREAM_SIZE (DMA_RXBUF_SIZE * 4)

struct uart_stream_info {
    const struct device *uart_dev;
    u32_t uart_baud_rate;
    io_stream_t rbuf_stream;
    struct acts_ringbuf uart_recv_buf;
    u8_t opened;
	u8_t rx_idx;
	u16_t rx_off[2];
    u32_t drop_cnt;
	uint8_t rx_dmabuf[2][DMA_RXBUF_SIZE/2];
	uint8_t raw_buf[RINGBUF_STREAM_SIZE];
};

static struct uart_stream_info g_uart_stream_info;

static void uart_irq_callback(const struct device *dev, void *user_data);

/* @reson 0 transmission complete ,1 half transmission
*/
static void uart_rx_isr(const struct device *dev, void *user_data,
					   uint32_t channel, int status)
{
	uint32_t cplt_idx, rsize, space;
	struct uart_stream_info *info = (struct uart_stream_info *)user_data;

	/* get complete and xfer idx */
	if (status == 1) { /* half pending */
		cplt_idx = 0;
		info->rx_idx = 1;
	} else { /* complete pending */
		cplt_idx = 1;
		info->rx_idx = 0;
	}

	info->rx_off[info->rx_idx] = 0;

	/* get rx dmabuf size */
	rsize = DMA_RXBUF_SIZE / 2 - info->rx_off[cplt_idx];
	if (rsize > 0) {
		/* compare rx size with ringbuf space */
		space = acts_ringbuf_space(&info->uart_recv_buf);
		if (rsize > space) {
			info->drop_cnt = rsize - space;
			printk("err:uart rx lost %d\n", rsize - space);
			rsize = space;
		}

		/* copy data from dmabuf to ringbuf */
		acts_ringbuf_put(&info->uart_recv_buf, info->rx_dmabuf[cplt_idx] + info->rx_off[cplt_idx], rsize);

	}

	//printk("rx isr status %d rsize %d rx off %d idx %d\n", status, rsize, info->rx_off[cplt_idx], cplt_idx);

	/* call dma rx update */
	uart_irq_callback(info->uart_dev, info);
}

/*dma rx update*/
static int uart_dma_rx_update(void *user_data)
{
	struct uart_stream_info *info = (struct uart_stream_info *)user_data;

	uint32_t remain, xfer_idx, rsize, osize, space;

	/* get xfer dmabuf idx */
	remain = uart_dma_receive_remain(info->uart_dev);
	if (remain > DMA_RXBUF_SIZE / 2) {
		xfer_idx = 0;
	} else {
		xfer_idx = 1;
	}

	/* wait for drq if xfer idx changed */
	if (info->rx_idx != xfer_idx) {
		printk("rx idx err %d %d\n", info->rx_idx, xfer_idx);
		return 0;
	}

	/* get rx size */
	osize = acts_ringbuf_size(&info->uart_recv_buf);
	rsize = DMA_RXBUF_SIZE / 2 * (2 - xfer_idx) - remain - info->rx_off[xfer_idx];
	if ((rsize > 0) && ((osize + rsize))) {
		/* check space in ringbuf */
		space = acts_ringbuf_space(&info->uart_recv_buf);
		if (rsize > space) {
			printk("err:uart rx lost %d\n", rsize - space);
			info->drop_cnt = rsize - space;
			rsize = space;
		}

		/* copy data from dmabuf to ringbuf */
		acts_ringbuf_put(&info->uart_recv_buf, info->rx_dmabuf[xfer_idx] + info->rx_off[xfer_idx], rsize);

		/* update dmabuf offset */
		info->rx_off[xfer_idx] += rsize;

		//printk("get remain size %d rsize %d off %d idx %d\n", remain, rsize, info->rx_off[xfer_idx], xfer_idx);
	}

	return (osize + rsize);
}

/*rx irq handler*/
static void uart_irq_callback(const struct device *dev, void *user_data)
{
	if (!uart_irq_is_rxto_pending((struct device *)dev)) {
		return;
	}
	uart_clear_rxto_pending((struct device *)dev);

	/* wait for drq if drq pending */
	if (uart_dma_is_rx_pending((struct device *)dev)) {
		return;
	}

	/* update dma rx data and size */
	uart_dma_rx_update(user_data);

	//printk("uart rxto irq\n");

}

int uart_stream_init(io_stream_t handle,void *param)
{
    struct uart_stream_info* info = NULL;
    struct uart_stream_param *uparam= param;

    int err = 0;

    info = &g_uart_stream_info;

    memset(info, 0, sizeof(struct uart_stream_info));

    info->uart_dev = device_get_binding(uparam->uart_dev_name);
    info->uart_baud_rate = uparam->uart_baud_rate;
    if (!info->uart_dev) {
        SYS_LOG_ERR("device binding fail %s", uparam->uart_dev_name);
        err = -EIO;
        goto error;
    }

	acts_ringbuf_init(&info->uart_recv_buf,  &info->raw_buf, RINGBUF_STREAM_SIZE);

	info->rbuf_stream = ringbuff_stream_create(&info->uart_recv_buf);
    if (!info->rbuf_stream) {
        SYS_LOG_INF("rbuf_stream NULL");
        err = -ENOSR;
        goto error;
    }

    info->opened = 0;
    handle->data = info;

    SYS_LOG_INF("uart stream init %p\n", info);
    return 0;

error:
    return err;
}

static void uart_dma_init(const struct device *dev, struct uart_stream_info* info)
{
	int ret;

	ret = uart_dma_receive_init(dev, uart_rx_isr, (void *)info);
	if(ret)	{
		printk("uart dma recv init err\n");
		return;
	}

	// start dma rx
	uart_dma_receive(dev, (char *)info->rx_dmabuf[0], DMA_RXBUF_SIZE);
}


int uart_stream_open(io_stream_t handle, stream_mode mode)
{
	struct uart_config uart_cfg;

    struct uart_stream_info* info = handle->data;

    if (!info || info->opened){
        return -EACCES;
    }

	memset(&uart_cfg, 0, sizeof(struct uart_config));

	uart_cfg.baudrate = info->uart_baud_rate;
	uart_cfg.parity = UART_CFG_PARITY_NONE;
	uart_cfg.stop_bits = UART_CFG_STOP_BITS_1;
	uart_cfg.data_bits = UART_CFG_DATA_BITS_8;
	uart_cfg.flow_ctrl = UART_CFG_FLOW_CTRL_NONE;

    os_sched_lock();

    stream_open(info->rbuf_stream, MODE_IN_OUT);

    stream_flush(info->rbuf_stream);

	uart_configure(info->uart_dev, &uart_cfg);

    /* uart rx fifo access: dma tx fifo access: cpu */
    uart_fifo_switch(info->uart_dev, 0, UART_FIFO_TYPE_DMA);
    uart_fifo_switch(info->uart_dev, 1, UART_FIFO_TYPE_CPU);

	uart_irq_tx_disable(info->uart_dev);
	uart_irq_rx_disable(info->uart_dev);
	uart_irq_callback_user_data_set(info->uart_dev, uart_irq_callback, (void *)info);

	// enable rx timeout irq
	uart_irq_rxto_enable(info->uart_dev, 2);

    info->opened = true;
    handle->mode = mode;
    handle->total_size = info->rbuf_stream->total_size;
    handle->cache_size = 0;
    handle->rofs = 0;
    handle->wofs = 0;

	uart_dma_init(info->uart_dev, info);

    os_sched_unlock();

    SYS_LOG_INF("uart stream open %p", info);

    return 0;
}

/* If there is not enough data, return directly.
 */
int uart_stream_read(io_stream_t handle, unsigned char *buf, int num)
{
    int read_len;

    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    if (!info)
        return 0;


    read_len = stream_read(info->rbuf_stream, buf, num);
    if (read_len > 0) {
        //SYS_LOG_INF("len %d", read_len);
    }

    handle->rofs = info->rbuf_stream->rofs;

    return read_len;
}

int uart_stream_tell(io_stream_t handle)
{
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    if (!info)
        return -EACCES;

    if (!info->opened) {
        return 0;
    }

    if(info->rbuf_stream)
        return stream_tell(info->rbuf_stream);

    return 0;
}

int uart_stream_get_length(io_stream_t handle)
{
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    if(!info)
        return -EACCES;

    if(info->rbuf_stream)
        return stream_get_length(info->rbuf_stream);

    return 0;
}

int uart_stream_get_space(io_stream_t handle)
{
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    if (!info)
        return -EACCES;

    if (info->rbuf_stream)
        return stream_get_space(info->rbuf_stream);

    return 0;
}

int uart_stream_write(io_stream_t handle, unsigned char *buf, int num)
{
    int tx_num = 0;
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    if (!info)
        return -EACCES;

    //SYS_LOG_INF("len %d", num);
    do {
        uart_poll_out(info->uart_dev, buf[tx_num++]);
    } while (tx_num < num);

    return tx_num;
}

int uart_stream_flush(io_stream_t handle)
{
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    stream_flush(info->rbuf_stream);


    SYS_LOG_INF("rbuf_stream: %d", stream_get_length(info->rbuf_stream));

    return 0;
}

int uart_stream_close(io_stream_t handle)
{
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;
    if (!info)
        return -EACCES;

    os_sched_lock();

	// disable rx timeout irq
	uart_irq_rxto_disable(info->uart_dev);

	// stop dma
	uart_dma_receive_stop(info->uart_dev);

    if (info->rbuf_stream){
        stream_close(info->rbuf_stream);
    }

    info->opened = false;

    os_sched_unlock();

    return 0;
}

int uart_stream_destroy(io_stream_t handle)
{
    int res = 0;
    struct uart_stream_info *info = (struct uart_stream_info *)handle->data;

    if (!info)
        return -EACCES;

    os_sched_lock();

    if (info->rbuf_stream) {
        stream_destroy(info->rbuf_stream);
        info->rbuf_stream = NULL;
    }

    mem_free(info);

    handle->data = NULL;

    os_sched_unlock();

    return res;
}

const stream_ops_t uart_stream_ops = {
    .init = uart_stream_init,
    .open = uart_stream_open,
    .read = uart_stream_read,
    .tell = uart_stream_tell,
    .get_length = uart_stream_get_length,
    .get_space = uart_stream_get_space,
    .write = uart_stream_write,
    .flush = uart_stream_flush,
    .close = uart_stream_close,
    .destroy = uart_stream_destroy,
};

io_stream_t uart_stream_create(struct uart_stream_param *param)
{
	return stream_create(&uart_stream_ops, param);
}

#if 0


#define UARTNODE(idx)	DT_NODELABEL(uart##idx)

/* Device data config */
struct stream_acts_uart_config {
	uint32_t base;
};

static K_THREAD_STACK_DEFINE(test_thread_stack, 1024);
static struct k_thread test_thread_data;


static void uart_test_thread(void *p1, void *p2, void *p3)
{
	int ret = 0;

	io_stream_t uart_stream = (io_stream_t)p1;
	struct uart_stream_info *info = (struct uart_stream_info *)uart_stream->data;

	int read_size;
	uint8_t read_buf[64];

	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	SYS_LOG_INF("uart test thread started");

	while(1){

		read_size = stream_get_length(uart_stream);

		if(read_size <= 0){
			//os_sleep(1);
			continue;
		}

		if(read_size > sizeof(read_buf)){
			read_size = sizeof(read_buf);
		}

		ret = stream_read(uart_stream, read_buf, read_size);

		if(ret != read_size){
			printk("read err expected read %d real %d\n", read_size, ret);
		}

		stream_write(uart_stream, read_buf, read_size);

		//printk("read size %d data %x\n", read_size, read_buf[0]);

		if(info->drop_cnt){
			printk("err: drop cnt %d\n", info->drop_cnt);
			info->drop_cnt = 0;
		}
	}

}
static int test_uart_stream(void)
{
	int ret;
	struct uart_stream_param param;
    struct uart_stream_info *info;
	struct stream_acts_uart_config *uart_config;
	io_stream_t uart_stream;

	param.uart_dev_name = DEVICE_DT_NAME(UARTNODE(1));
	param.uart_baud_rate = 3000000;

	printk("init dev name %s\n", param.uart_dev_name);

	uart_stream = uart_stream_create(&param);

	if(!uart_stream){
		printk("uart stream create failed\n");
		return -EIO;
	}

	ret = stream_open(uart_stream, MODE_IN_OUT);

	if(ret){
		printk("uart stream open failed\n");
		return -EIO;
	}

	printk("\n uart stream read write test %d\n", ret);

	info = (struct uart_stream_info *)uart_stream->data;

	uart_config = (struct stream_acts_uart_config *)info->uart_dev->config;

	sys_write32(0x1, WD_CTL);

	printk("uart_base:0x%x\n", uart_config->base);
	printk("uart_ctrl:0x%x\n", sys_read32(uart_config->base + 0));
	printk("uart_state:0x%x\n", sys_read32(uart_config->base + 0xc));

	k_thread_create(&test_thread_data, test_thread_stack,
			K_THREAD_STACK_SIZEOF(test_thread_stack),
			uart_test_thread, (void *)uart_stream, NULL, NULL,
			11,
			0, K_NO_WAIT);

	k_thread_name_set(&test_thread_data, "uart test thread");

    return 0;
}

SYS_INIT(test_uart_stream, APPLICATION, 10);

#endif
