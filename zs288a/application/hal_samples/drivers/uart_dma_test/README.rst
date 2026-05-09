
uartdma 传输测试demo

1. 代码目录：
 src/hal/hal_serial.c   基于zephyr 的uart 驱动封装一层uart传输处理代码，实现了dma 收发处理，dma收的时候适应reload 模式，通过uart 的rx byte timeout 接收超时数据。
 src/hal/hal_serail.h   导出的封装的uart封装的驱动接口
 src/main.c   uart 收发测试代码。
2. 参数配置(在src/hal/hal_serial.c)：
	DMA_RX_TO_BYTES: 默认是64，是64个字节的uart 接收超时时间，意思dma接收不是完整dma长度的时候，字节之间超时后中断接收剩余的数据(可以理解是一帧数据结束）
	DMA_UART_RX_BUFFER_LEN: 默认是1KB, dma 结束的长度，dma 接收的时候，半满和全满的时候会产生dma中断，然后把dma buf 的数据push 到ringbuf 里。
    UART_RX_RING_BUFFER_LEN: 默认是2KB, uart dma 接收的数据先push 到这个ringbuf里，调用读接口的时候直接从ringbuf 里取数据，一般比dma buf 要大一倍以上，以防止接收溢出丢数据。

3. 函数接口说明:

void *hal_uart_open(int com);
打开一个串口，com 一般是0-n，表示uart0---uartn。成功返回一个非空handle。

void hal_uart_close(void *handle);
关闭一个串口。

size_t hal_uart_write(void *handle, const void *buffer, size_t size);
uart 发送，是通过dma 发送的， buffer 是要在ram 里的地址。

size_t hal_uart_read(void *handle, void *buffer, size_t size);
uart 阻塞接收，接收的时候是从ringbuf 里取，如果ringbuf 没有数据，阻塞等dma 接收到数据，有数据就直接取，有多少就返回多少。

size_t hal_uart_read_ov(void *handle, void *buffer, size_t size, uint32_t ms);
uart 超时接收，接收的时候是从ringbuf 里取，如果ringbuf 没有数据，阻塞等dma 接收到数据，超时后如果还没有数据，返回0，有数据就直接取，有多少就返回多少。

void hal_uart_cfg_set(void *handle, struct uart_config *cfg);
uart 参数配置.


void hal_uart_cfg_get(void *handle, struct uart_config *cfg);
uar 参数读取。
	 


