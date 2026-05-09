/*
 * Copyright (c) 2018-2019 Nordic Semiconductor ASA
 * Copyright (c) 2015 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public APIs for UART dma drivers
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_UART_DMA_H_
#define ZEPHYR_INCLUDE_DRIVERS_UART_DMA_H_

/**
 * @brief UART Interface
 * @defgroup uart_interface UART Interface
 * @ingroup io_interfaces
 * @{
 */

#include <errno.h>
#include <stddef.h>
#include <zephyr/device.h>
//#include <zephyr/drivers/dma.h>
#include <drivers/dma_acts.h>


#ifdef __cplusplus
extern "C" {
#endif


#ifdef CONFIG_UART_DMA_DRIVEN

#define UART_FIFO_TYPE_CPU         0
#define UART_FIFO_TYPE_DMA         1


int uart_acts_dma_send_init(const struct device *dev,  dma_callback_t callback, void *arg);
int uart_acts_dma_send_exit(const struct device *dev);
int uart_acts_dma_send(const struct device *dev, char *s, int len);
int uart_acts_dma_send_complete(const struct device *dev);
int uart_acts_dma_send_stop(const struct device *dev);
int uart_acts_fifo_switch(const struct device *dev, uint32_t is_tx, uint32_t fifo_type);

int uart_acts_dma_receive_init(const struct device *dev, dma_callback_t callback, void *arg);
int uart_acts_dma_receive_exit(const struct device *dev);
int uart_acts_dma_receive(const struct device *dev, char *d, int len);
int uart_acts_dma_receive_complete(const struct device *dev);
int uart_acts_dma_receive_stop(const struct device *dev);
int uart_acts_dma_receive_status(const struct device *dev);
int uart_acts_dma_receive_drq_switch(const struct device *dev, bool drq_enable);
int uart_acts_dma_is_rx_pending(const struct device *dev);
int uart_acts_dma_is_tx_pending(const struct device *dev);

int uart_acts_clear_rx_pending(const struct device *dev);
int uart_acts_clear_tx_pending(const struct device *dev);
void uart_acts_irq_enable(const struct device *dev);
void uart_acts_irq_disable(const struct device *dev);
void uart_acts_irq_rxto_enable(const struct device *dev, uint8_t byte_num);
void uart_acts_irq_rxto_disable(const struct device *dev);
int uart_acts_clear_rxto_pending(const struct device *dev);
int uart_acts_irq_is_rxto_pending(const struct device *dev);

static inline int uart_dma_send_init(const struct device *dev,  dma_callback_t stream_handler, void *stream_data)
{
	return uart_acts_dma_send_init(dev, stream_handler, stream_data);
}

static inline int uart_dma_send_exit(const struct device *dev)
{
	return uart_acts_dma_send_exit(dev);
}

static inline int uart_dma_send(const struct device *dev, char *s, int len)
{
	return uart_acts_dma_send(dev, s, len);
}

static inline int uart_dma_send_complete(const struct device *dev)
{
	return uart_acts_dma_send_complete(dev);
}

static inline int uart_dma_send_stop(const struct device *dev)
{
	return uart_acts_dma_send_stop(dev);
}

static inline int uart_fifo_switch(const struct device *dev, uint32_t is_tx, uint32_t fifo_type)
{
	return uart_acts_fifo_switch(dev, is_tx, fifo_type);
}

static inline int uart_dma_receive_init(const struct device *dev,  dma_callback_t stream_handler, void *stream_data)
{
	return uart_acts_dma_receive_init(dev, stream_handler, stream_data);
}

static inline int uart_dma_receive_exit(const struct device *dev)
{
	return uart_acts_dma_receive_exit(dev);
}

static inline int uart_dma_receive(const struct device *dev, char *d, int len)
{
	return uart_acts_dma_receive(dev, d, len);
}

static inline int uart_dma_receive_complete(const struct device *dev)
{
	return uart_acts_dma_receive_complete(dev);
}

static inline int uart_dma_receive_remain(const struct device *dev)
{
	return uart_acts_dma_receive_status(dev);
}

static inline int uart_dma_receive_stop(const struct device *dev)
{
	return uart_acts_dma_receive_stop(dev);
}

static inline int uart_dma_receive_status(const struct device *dev)
{
	return uart_acts_dma_receive_status(dev);
}

static inline int uart_dma_receive_drq_switch(const struct device *dev, bool drq_enable)
{
	return uart_acts_dma_receive_drq_switch(dev, drq_enable);
}

static inline int uart_rx_dma_switch(const struct device *dev, bool use_dma, dma_callback_t callback, void *arg)
{
	if(use_dma)
    {
		uart_fifo_switch(dev, 0, UART_FIFO_TYPE_DMA);
	}
    else
    {
		uart_fifo_switch(dev, 0, UART_FIFO_TYPE_CPU);
	}

	return 0;
}

static inline int uart_tx_dma_switch(const struct device *dev, bool use_dma, dma_callback_t callback, void *arg)
{
	if(use_dma)
	{
		uart_fifo_switch(dev, 1, UART_FIFO_TYPE_DMA);
	}
	else
	{
		uart_fifo_switch(dev, 1, UART_FIFO_TYPE_CPU);
	}

	return 0;
}

static inline int uart_dma_is_rx_pending(const struct device *dev)
{
	return uart_acts_dma_is_rx_pending(dev);
}

static inline int uart_dma_is_tx_pending(const struct device *dev)
{
	return uart_acts_dma_is_tx_pending(dev);
}

static inline int uart_clear_rx_pending(const struct device *dev)
{
	return uart_acts_clear_rx_pending(dev);
}

static inline int uart_clear_tx_pending(const struct device *dev)
{
	return uart_acts_clear_tx_pending(dev);
}

static inline void uart_irq_enable(const struct device *dev)
{
	uart_acts_irq_enable(dev);
}

static inline void uart_irq_disable(const struct device *dev)
{
	uart_acts_irq_disable(dev);
}

static inline void uart_irq_rxto_enable(const struct device *dev, uint8_t byte_num)
{
	uart_acts_irq_rxto_enable(dev, byte_num);
}

static inline void uart_irq_rxto_disable(const struct device *dev)
{
	uart_acts_irq_rxto_disable(dev);
}

static inline int uart_clear_rxto_pending(const struct device *dev)
{
	return uart_acts_clear_rxto_pending(dev);
}

static inline int uart_irq_is_rxto_pending(const struct device *dev)
{
	return uart_acts_irq_is_rxto_pending(dev);
}

#endif


#ifdef __cplusplus
}
#endif


/**
 * @}
 */

#endif /* ZEPHYR_INCLUDE_DRIVERS_UART_DMA_H_ */
