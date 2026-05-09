#ifndef __PORTABLE_INCLUDE_SERIAL_H__
#define __PORTABLE_INCLUDE_SERIAL_H__
#include <zephyr/drivers/uart.h>
void *hal_uart_open(int com);
void hal_uart_close(void *handle);
size_t hal_uart_write(void *handle, const void *buffer, size_t size);
size_t hal_uart_read(void *handle, void *buffer, size_t size);
size_t hal_uart_read_ov(void *handle, void *buffer, size_t size, uint32_t ms);
void hal_uart_cfg_set(void *handle, struct uart_config *cfg);
void hal_uart_cfg_get(void *handle, struct uart_config *cfg);

#endif /* __PORTABLE_INCLUDE_SERIAL_H__ */
