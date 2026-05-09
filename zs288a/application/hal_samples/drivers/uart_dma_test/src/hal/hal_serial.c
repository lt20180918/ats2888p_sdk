#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/reset.h>
#include <zephyr/sys/printk.h>
#include <stdbool.h>
#include <string.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/dma.h>
#include <zephyr/sys/ring_buffer.h>
#include <drivers/uart_dma.h>
#include <zephyr/sys/util.h>
#include <drivers/hrtimer.h>


#define UARTNODE(idx)	DT_NODELABEL(uart##idx)


//#define CFG_TIMER_CHECK

//#define HAL_UART_DEBUG
#ifdef HAL_UART_DEBUG
#define dbg_print       printk
#else
#define dbg_print(...)
#endif

#ifdef CFG_TIMER_CHECK
#define DMA_RX_CHECK_TIMER_MS       4
#else
#define DMA_RX_TO_BYTES       		64   // RX idle timeout (byte time)
#endif

#define DMA_UART_RX_BUFFER_LEN      0x400
#define UART_RX_RING_BUFFER_LEN     0x800

#define TIMER_FOREVER  0xffffffff

static char __attribute__ ((aligned(32))) s_rx_dma_buf[DMA_UART_RX_BUFFER_LEN];
static char __attribute__ ((aligned(32))) s_rx_ring_buf[UART_RX_RING_BUFFER_LEN];

typedef struct uart_dma_handle{
    struct device *dev;
    struct k_mutex mutex;
    struct k_sem dma_tx_completion;
    struct k_sem rx_fifo_data;
    uint8_t *rx_dma_buf; //rx DMA buffer addr
    struct ring_buf rx_ringbuf;
    uint32_t recv_remain_prev;         //bytes remain in fifo last time
    uint32_t recv_index;         //bytes remain in fifo last time
#ifdef CFG_TIMER_CHECK
    struct hrtimer h_timer;
    uint32_t cnt_ms;
#endif
}uart_dma_handle_t;


static size_t uart_read_timedwait(void *handle, void *buffer, size_t size,  uint32_t ms)
{
    uart_dma_handle_t *h = (uart_dma_handle_t *)handle;
    size_t recv_size;
    int ret;
	uint32_t key;
    do {
		key = irq_lock();
        recv_size = ring_buf_get(&h->rx_ringbuf, buffer, size);
		irq_unlock(key);
        if (recv_size <= 0) {
			if(ms == TIMER_FOREVER){
				k_sem_take(&h->rx_fifo_data, K_FOREVER);
			}else{
	            ret = k_sem_take(&h->rx_fifo_data, K_MSEC(ms));
	            if (ret) {
	                dbg_print("uart read: timeout\n");
	                return 0;
	            }
			}
        }
    } while (recv_size <= 0);

    dbg_print("uart_read: size(%d), need readsize(%d)\n", recv_size, size);

    return recv_size;
}

size_t hal_uart_read(void *handle, void *buffer, size_t size)
{
    return uart_read_timedwait(handle, buffer, size, TIMER_FOREVER);
}
size_t hal_uart_read_ov(void *handle, void *buffer, size_t size, uint32_t ms)
{
    return uart_read_timedwait(handle, buffer, size, ms);
}

size_t hal_uart_write(void *handle, const void *buffer, size_t size)
{
    int overt_ms, ret;
    size_t send_size = size;
    uart_dma_handle_t *h = (uart_dma_handle_t *)handle;
    struct uart_config cfg;
    uart_config_get(h->dev, &cfg);
    overt_ms = 10*10000*size /cfg.baudrate + 2;
    k_mutex_lock(&h->mutex, K_FOREVER);
    /* reset sem to tx dma irq callback*/
    k_sem_reset(&h->dma_tx_completion);
    uart_dma_send(h->dev, (char *)buffer, size);
    ret = k_sem_take(&h->dma_tx_completion, K_MSEC(overt_ms));
    if (ret) {
        /* wait timeout */
        printk("hal_uart_write err(%d)\n", ret);
        send_size = 0;
    }
    uart_dma_send_stop(h->dev);
    k_mutex_unlock(&h->mutex);
    dbg_print("hal_uart_write: tx_size(%d),size(%d)\n", send_size, size);
    return send_size;
}

/*dma reload handler*/
static void hal_uart_dma_rx_handler(uart_dma_handle_t *handle)
{
    uint32_t remain, size, put_size,  index;
    remain = uart_dma_receive_remain(handle->dev);
    index = DMA_UART_RX_BUFFER_LEN - remain;
    if(handle->recv_index != index){
        if(index > handle->recv_index){
            put_size = index-handle->recv_index;
			size = ring_buf_put(&handle->rx_ringbuf, handle->rx_dma_buf+handle->recv_index, put_size); //push to ring buf
        }else{
			put_size = DMA_UART_RX_BUFFER_LEN - handle->recv_index;
			size = ring_buf_put(&handle->rx_ringbuf, handle->rx_dma_buf+handle->recv_index, put_size); //push to ring buf
			if(index){
				size += ring_buf_put(&handle->rx_ringbuf, handle->rx_dma_buf, index); //push to ring buf
				put_size += index;
			}
        }

        if(size != put_size){
            printk("err:w rx buf full lost=%d \n", put_size-size);
        }
        k_sem_give(&handle->rx_fifo_data);
        dbg_print("hal_uart rx :rxlen=%d rx_index=%d,save_index=%d\n", put_size, index, handle->recv_index);
        handle->recv_index = index;
    }
}


#ifdef CFG_TIMER_CHECK
static void hal_uart_timer_ov_fun(struct hrtimer *ttimer, void *expiry_fn_arg)
{
	uart_dma_handle_t *handle = CONTAINER_OF(ttimer, uart_dma_handle_t, h_timer);
    uint32_t remain,key;
    key = irq_lock();
    handle->cnt_ms++;
    if(handle->cnt_ms >= DMA_RX_CHECK_TIMER_MS){
        remain = uart_dma_receive_remain(handle->dev);
        if(handle->recv_remain_prev != remain){
            dbg_print("hal_uart timer: %d!=%d\n", handle->recv_remain_prev, remain);
            handle->recv_remain_prev = remain;
        }else{
            hal_uart_dma_rx_handler(handle);
        }
		handle->cnt_ms = 0;
    }
    irq_unlock(key);
}
static void hal_uart_timer_init(uart_dma_handle_t *handle)
{
	hrtimer_init(&handle->h_timer, hal_uart_timer_ov_fun, NULL);
	hrtimer_start(&handle->h_timer, 1000, 1000);
}
static void hal_uart_timer_stop(uart_dma_handle_t *handle)
{
	hrtimer_stop(&handle->h_timer);
}
#else
static void uart_irq_rxto_handler(const struct device *dev, void *user_data)
{
    uart_dma_handle_t *handle = (uart_dma_handle_t *)user_data;
    if(!uart_acts_irq_is_rxto_pending(handle->dev))// if rx fifo empty, return
        return;
    dbg_print("uart rxto irq\n");
	uart_acts_clear_rxto_pending(handle->dev);
	hal_uart_dma_rx_handler(handle);
}
#endif


/*dma rx complete handler*/
static void hal_uart_dma_rx_callback(const struct device *dev, void *priv_data, uint32_t channel, int status)
{
    uint32_t key;
    uart_dma_handle_t *handle =(uart_dma_handle_t *)priv_data;
    dbg_print("uart rxdma callback =%d\n", status);
    key = irq_lock();
    hal_uart_dma_rx_handler(handle);
#ifdef CFG_TIMER_CHECK
	handle->cnt_ms = 0;
#endif
    irq_unlock(key);
}

/*dma send complete handler*/
static void hal_uart_dma_tx_callback(const struct device *dev, void *priv_data, uint32_t channel, int status)
{
    uart_dma_handle_t *handle =(uart_dma_handle_t *)priv_data;
    uart_dma_send_stop(handle->dev);
    k_sem_give(&handle->dma_tx_completion);
    dbg_print("*** tx dma_tx_handler\n");
}

const char * hal_uart_dev_name(int com)
{
    if(com == 0){
		#if DT_NODE_HAS_STATUS(UARTNODE(0), okay)
	    	return DEVICE_DT_NAME(UARTNODE(0));
		#endif
    }else  if(com == 1){
		#if DT_NODE_HAS_STATUS(UARTNODE(1), okay)
			return DEVICE_DT_NAME(UARTNODE(1));
		#endif
    }else  if(com == 2){
		#if DT_NODE_HAS_STATUS(UARTNODE(2), okay)
			return DEVICE_DT_NAME(UARTNODE(2));
		#endif
    }else  if(com == 3){
		#if DT_NODE_HAS_STATUS(UARTNODE(3), okay)
			return DEVICE_DT_NAME(UARTNODE(3));
		#endif
    }else  if(com == 4){
		#if DT_NODE_HAS_STATUS(UARTNODE(4), okay)
			return DEVICE_DT_NAME(UARTNODE(4));
		#endif
    }
    return NULL;
}

void *hal_uart_open(int com)
{
    const struct device *uart_dev;
    const char *dev_name;
    struct uart_config cfg;
    uart_dma_handle_t *handle;
    int ret;
    dev_name = hal_uart_dev_name(com);
    if(dev_name == NULL){
        printk("hal_uart_open() com=%d not exist\n", com);
        return NULL;
    }

    uart_dev = device_get_binding(dev_name);
    if(uart_dev == NULL){
        printk("hal_uart_open() com=%d binding fail\n", com);
        return NULL;
    }
    /* malloc space for uart  */
    handle = (uart_dma_handle_t *)k_malloc(sizeof(uart_dma_handle_t));
    if(handle == NULL){
        printk("hal_uart_open() com=%d malloc size:%d ail\n", com, sizeof(uart_dma_handle_t));
        return NULL;
    }
    handle->dev = (struct device *)uart_dev;
    handle->rx_dma_buf = s_rx_dma_buf;
    ring_buf_init(&handle->rx_ringbuf, UART_RX_RING_BUFFER_LEN,  s_rx_ring_buf);

    k_sem_init(&handle->dma_tx_completion, 0, 1);
    k_sem_init(&handle->rx_fifo_data, 0, 1);
    k_mutex_init(&handle->mutex);

    uart_config_get(uart_dev, &cfg);
	printk("uart%d baud=%d\n", com, cfg.baudrate);
   // cfg.baudrate = 115200;
   // uart_configure(uart_dev, &cfg);

    /*init tx uart*/
    ret = uart_dma_send_init(handle->dev, hal_uart_dma_tx_callback, handle);// register dma callback function
    if(ret)	{
        printk("uart%d dma send init err\n", com);
        k_free(handle);
        return NULL;
    }
    /*init recv*/
    ret = uart_acts_dma_receive_init(handle->dev, hal_uart_dma_rx_callback, handle);// register drq callback function, reload
    if(ret) {
        printk("uart%d dma recv init err\n", com);
        k_free(handle);
        return NULL;
    }
    /*disable irq*/
    uart_irq_tx_disable(handle->dev);
    uart_irq_rx_disable(handle->dev);

    /*cpu rx*/
    uart_rx_dma_switch(handle->dev, 0, NULL, NULL);// set uart rx fifo accecced by cpu
    /*dma tx*/
    uart_tx_dma_switch(handle->dev, 1, NULL, NULL);// set uart tx fifo accecced by dma
    uart_irq_rx_disable(handle->dev); // disable rx irq
    handle->recv_remain_prev = DMA_UART_RX_BUFFER_LEN;
    handle->recv_index = 0;
    uart_rx_dma_switch(handle->dev, 1, NULL, NULL); // rx fifo accessed by dma
    uart_dma_receive(handle->dev, handle->rx_dma_buf, DMA_UART_RX_BUFFER_LEN);// start rx dma
    #ifdef CFG_TIMER_CHECK
	hal_uart_timer_init(handle);
	#else
    uart_irq_callback_user_data_set(handle->dev, uart_irq_rxto_handler, handle);
	uart_irq_rxto_enable(handle->dev, DMA_RX_TO_BYTES);
	#endif
    //uart1_stat = sys_read32(UART1_STA);
    dbg_print("hal_uart_open() success\n");
    return handle;
}

void hal_uart_close(void *handle)
{
    uart_dma_handle_t *h = handle;
#ifdef CFG_TIMER_CHECK
	hal_uart_timer_stop(h);
#else
	uart_irq_rxto_disable(h->dev);
#endif
    uart_irq_tx_disable(h->dev);
    uart_irq_rx_disable(h->dev);
    uart_dma_send_stop(h->dev);
    uart_dma_send_exit(h->dev);
    uart_dma_receive_stop(h->dev);
    uart_dma_receive_exit(h->dev);
    k_free(handle);
    dbg_print("hal_uart_close() success\n");
}
void hal_uart_cfg_set(void *handle, struct uart_config *cfg)
{
    uart_dma_handle_t *h = handle;
    uart_configure(h->dev, cfg);
}
void hal_uart_cfg_get(void *handle, struct uart_config *cfg)
{
    uart_dma_handle_t *h = handle;
    uart_config_get(h->dev, cfg);
}
