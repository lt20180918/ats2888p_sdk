/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief SPI driver for Actions SoC
 */

#define LOG_LEVEL CONFIG_SPI_LOG_LEVEL
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(spi_acts);

#include "spi_context.h"
#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <zephyr/init.h>
#include <zephyr/drivers/spi.h>
#include <drivers/uart_dma.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/shell/shell.h>
#include <soc.h>

#ifdef CONFIG_PDMA_ACTS
#define DMANODE DT_NODELABEL(pdma0)
#else
#define DMANODE DT_NODELABEL(vdma0)
#endif

#define SPI1NODE DT_NODELABEL(spi1)
#define SPI2NODE DT_NODELABEL(spi2)
#define SPI3NODE DT_NODELABEL(spi3)
#define SPI4NODE DT_NODELABEL(spi4)

#define SPINODE(idx) DT_NODELABEL(spi##idx)

#define PROP(idx, prop)     DT_PROP(SPINODE(idx), prop)
#define PROP_OR(idx, prop)  DT_PROP_OR(SPINODE(idx), prop, 0)
#define HAS_PROP(idx, prop) DT_NODE_HAS_PROP(SPINODE(idx), prop)

#define REG_BASE(idx)       DT_REG_ADDR(SPINODE(idx))
#define CLK_FREQ(idx)       PROP(idx, clock_frequency)
#define CLK_ID(idx)         PROP(idx, clock_id)
#define RST_ID(idx)         PROP(idx, reset_id)
#define SPI_TXDMA_ID(idx)   PROP(idx, tx_dma_id)
#define SPI_TXDMA_CHAN(idx) PROP(idx, tx_dma_chan)
#define SPI_RXDMA_ID(idx)   PROP(idx, rx_dma_id)
#define SPI_RXDMA_CHAN(idx) PROP(idx, rx_dma_chan)

#define IRQN(idx)       DT_IRQN(SPINODE(idx))
#define IRQ_PRIO(idx)   DT_IRQ(SPINODE(idx), priority)
#define SLAVE_INIT(idx) PROP_OR(idx, slave_init)

/* SPI registers macros*/
#define SPI_CTL_CLK_SEL_MASK (0x1 << 31)
#define SPI_CTL_CLK_SEL_CPU  (0x0 << 31)
#define SPI_CTL_CLK_SEL_DMA  (0x1 << 31)

#define SPI_CTL_FIFO_WIDTH_MASK  (0x1 << 30)
#define SPI_CTL_FIFO_WIDTH_8BIT  (0x0 << 30)
#define SPI_CTL_FIFO_WIDTH_32BIT (0x1 << 30)

#define SPI_CTL_MODE_MASK (3 << 28)
#define SPI_CTL_MODE(x)   ((x) << 28)
#define SPI_CTL_MODE_CPHA (1 << 28)
#define SPI_CTL_MODE_CPOL (1 << 29)

// #define SPI_CTL_DUAL_QUAD_SEL_MASK			(0x0 << 27)
// #define SPI_CTL_DUAL_QUAD_SEL_2x_4x			(0x0 << 27)
// #define SPI_CTL_DUAL_QUAD_SEL_DUAL_QUAL		(0x1 << 27)

#define SPI_CTL_RXW_DELAY_MASK   (0x1 << 26)
#define SPI_CTL_RXW_DELAY_2CYCLE (0x0 << 26)
#define SPI_CTL_RXW_DELAY_3CYCLE (0x1 << 26)

#define SPI_CTL_DMS_MASK   (0x1 << 25)
#define SPI_CTL_DMS_BURST8 (0x0 << 25)
#define SPI_CTL_DMS_SINGLE (0x1 << 25)

#define SPI_CTL_TXCEB_MASK        (0x0 << 24)
#define SPI_CTL_TXCEB_NOT_CONVERT (0x0 << 24)
#define SPI_CTL_TXCEB_CONVERT     (0x1 << 24)

#define SPI_CTL_RXCEB_MASK        (0x0 << 23)
#define SPI_CTL_RXCEB_NOT_CONVERT (0x0 << 23)
#define SPI_CTL_RXCEB_CONVERT     (0x1 << 23)

#define SPI_CTL_MS_SEL_MASK   (0x1 << 22)
#define SPI_CTL_MS_SEL_MASTER (0x0 << 22)
#define SPI_CTL_MS_SEL_SLAVE  (0x1 << 22)

#define SPI_CTL_SB_SEL_MASK (0x1 << 21)
#define SPI_CTL_SB_SEL_MSB  (0x0 << 21)
#define SPI_CTL_SB_SEL_LSB  (0x1 << 21)

#if defined(CONFIG_SOC_SERIES_EAGLE) || defined(CONFIG_SOC_SERIES_FALCON)
#define SPI_CTL_DELAYCHAIN_MASK  (0x1f << 15)
#define SPI_CTL_DELAYCHAIN_SHIFT (15)
#define SPI_CTL_DELAYCHAIN(x)    ((x) << 15)

#define SPI_STATUS_RX_HALF_FULL (1 << 13)
#define SPI_STATUS_TX_HALF_FULL (1 << 12)
#else
#define SPI_CTL_DELAYCHAIN_MASK  (0xf << 16)
#define SPI_CTL_DELAYCHAIN_SHIFT (16)
#define SPI_CTL_DELAYCHAIN(x)    ((x) << 16)
#endif

#define SPI_CTL_REQ_MASK    (0x0 << 15)
#define SPI_CTL_REQ_DISABLE (0x0 << 15)
#define SPI_CTL_REQ_ENABLE  (0x1 << 15)

#define SPI_CTL_QPIEN_MASK    (0x0 << 14)
#define SPI_CTL_QPIEN_DISABLE (0x0 << 14)
#define SPI_CTL_QPIEN_ENABLE  (0x1 << 14)

#define SPI_CTL_TOUT_CTRL_MASK (0x0 << 12)
#define SPI_CTL_TOUT_CTRL_(x)  ((x) << 12)

#define SPI_CTL_IO_MODE_MASK (0x0 << 10)
#define SPI_CTL_IO_MODE_(x)  ((x) << 10)
#define SPI_CTL_IO_MODE_DUAL (0x2 << 10)
#define SPI_CTL_IO_MODE_QUAD (0x3 << 10)

#define SPI_CTL_TX_IRQ_EN          (1 << 9)
#define SPI_CTL_RX_IRQ_EN          (1 << 8)
#define SPI_CTL_TX_DRQ_EN          (1 << 7)
#define SPI_CTL_RX_DRQ_EN          (1 << 6)
#define SPI_CTL_TX_FIFO_EN         (1 << 5)
#define SPI_CTL_RX_FIFO_EN         (1 << 4)
#define SPI_CTL_SS                 (1 << 3)
#define SPI_CTL_LOOP               (1 << 2)
#define SPI_CTL_WR_MODE_MASK       (0x3 << 0)
#define SPI_CTL_WR_MODE_DISABLE    (0x0 << 0)
#define SPI_CTL_WR_MODE_READ       (0x1 << 0)
#define SPI_CTL_WR_MODE_WRITE      (0x2 << 0)
#define SPI_CTL_WR_MODE_READ_WRITE (0x3 << 0)

#define SPI_STATUS_RX_FIFO_WERR (1 << 9)
#define SPI_STATUS_RX_FIFO_RERR (1 << 8)
#define SPI_STATUS_RX_FULL      (1 << 7)
#define SPI_STATUS_RX_EMPTY     (1 << 6)
#define SPI_STATUS_TX_FULL      (1 << 5)
#define SPI_STATUS_TX_EMPTY     (1 << 4)
#define SPI_STATUS_TX_IRQ_PD    (1 << 3)
#define SPI_STATUS_RX_IRQ_PD    (1 << 2)
#define SPI_STATUS_BUSY         (1 << 0)
#define SPI_STATUS_ERR_MASK     (SPI_STATUS_RX_FIFO_RERR | SPI_STATUS_RX_FIFO_WERR)

#define STANDARD_SPI
#define SPI_DMA_STRANFER_MIN_LEN 8
#define SPI_FIFO_LEN             64
#define SPI_RX_BUFF_SIZE         2048
#define SPI_TX_BUFF_SIZE         8
u8_t spi_rx_buff[SPI_RX_BUFF_SIZE];
u8_t spi_tx_buff[SPI_TX_BUFF_SIZE];
uint32_t rx_count = 0;

struct acts_spi_controller {
    volatile uint32_t ctrl;
    volatile uint32_t status;
    volatile uint32_t txdat;
    volatile uint32_t rxdat;
    volatile uint32_t bc;
};

typedef struct acts_spi_controller *acts_spi_controller_t;
typedef void (*spi_irq_config_func_t)(const struct device *dev);

struct acts_spi_config {
    uint32_t spi_reg_base;
    const char *dma_dev_name;
    uint8_t txdma_id;
    uint8_t txdma_chan;
    uint8_t rxdma_id;
    uint8_t rxdma_chan;
    uint8_t clock_id;
    uint8_t reset_id;
    const struct pinctrl_dev_config *pcfg;
    uint8_t flag_use_dma: 1;
    uint8_t spi_3wire: 1;
    uint8_t delay_chain: 5;
    spi_irq_config_func_t irq_config_func;
};

struct acts_spi_data {
    struct spi_context ctx;
    const struct device *dma_dev;
    spi_slave_callback_t call_back;
    struct k_sem dma_sync;
    uint8_t rxdma_chan;
    uint8_t txdma_chan;
    uint8_t spi_slave_init;
};

#define DEV_CFG(dev)  ((const struct acts_spi_config *const)(dev)->config)
#define DEV_DATA(dev) ((struct acts_spi_data *const)(dev)->data)

static void spi_wake_lock(void)
{
#ifdef CONFIG_SYS_WAKELOCK
    sys_wake_lock(PARTIAL_WAKE_LOCK);
#endif
}

static void spi_wake_unlock(void)
{
#ifdef CONFIG_SYS_WAKELOCK
    sys_wake_unlock(PARTIAL_WAKE_LOCK);
#endif
}

void spi_acts_isr(void *arg)
{
    struct device *dev = arg;
    const struct acts_spi_config *cfg = DEV_CFG(dev);
    ;
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    u8_t tmp;
    if (spi->status & SPI_STATUS_RX_IRQ_PD) {
        spi->status |= SPI_STATUS_RX_IRQ_PD;
        while (!(spi->status & SPI_STATUS_RX_EMPTY)) {
            if (rx_count > SPI_RX_BUFF_SIZE - 1) {
                LOG_WRN("spi rx buffer overflow,discard rx data");
                tmp = spi->rxdat;
            } else {
                spi_rx_buff[rx_count] = spi->rxdat;
                rx_count++;
            }
        }
    }
    return;
}

bool spi_acts_transfer_ongoing(struct acts_spi_data *data)
{
    return spi_context_tx_on(&data->ctx) || spi_context_rx_on(&data->ctx);
}

static void spi_acts_wait_tx_complete(struct acts_spi_controller *spi)
{
    int i;
    /* wait until TX FIFO empty */
    for (i = 0; i < 40; i++) { // 400 us
        if (spi->status & SPI_STATUS_TX_EMPTY) {
            break;
        }
        k_busy_wait(10);
    }
    if (i == 40) {
        for (i = 0; i < 10; i++) { // 10 ms
            if (spi->status & SPI_STATUS_TX_EMPTY) {
                break;
            }
            k_msleep(1);
        }
        if (i == 10) {
            LOG_ERR("spi fifo not enmpty= stat=0x%x, bc=0x%x, ctl=0x%x\n", spi->status, spi->bc,
                    spi->ctrl);
        }
    }
    /* wait until tx fifo is empty for master mode*/
    while (((spi->ctrl & SPI_CTL_MS_SEL_MASK) == SPI_CTL_MS_SEL_MASTER) &&
           spi->status & SPI_STATUS_BUSY)
        ;
}

static void spi_acts_set_clk(const struct acts_spi_config *cfg, uint32_t freq_khz)
{
#if 1
    /* setup spi1 clock to 78MHz, coreclk/2 */
    // sys_write32((sys_read32(CMU_SPICLK) & ~0xff00) | 0x0100, CMU_SPICLK);

    /* FIXME: call soc_freq_set_spi_freq()
     * setup spi2 clock to 396/6 =66m bps, coreclk/6
     */
    // devclk=180M, spiclk=devclk/2=90M
    clk_set_rate(cfg->clock_id, freq_khz * 1000);
    k_busy_wait(100);
#endif
}

static void dma_write_done_callback(const struct device *dev, void *callback_data, uint32_t ch,
                                    int type)
{
    struct acts_spi_data *data = (struct acts_spi_data *)callback_data;

    LOG_DBG("spi dma write is done\n");
#ifdef CONFIG_SPI_ASYNC
    LOG_INF("asynchronous:%d\n", data->ctx.asynchronous);
    if (!data->ctx.asynchronous) {
        k_sem_give(&data->dma_sync);
    } else {
        dma_stop(dev, data->txdma_chan);
    }
#else
    k_sem_give(&data->dma_sync);
#endif

    return;
}

static void dma_read_done_callback(const struct device *dev, void *callback_data, uint32_t ch,
                                   int type)
{
    struct acts_spi_data *data = (struct acts_spi_data *)callback_data;

    LOG_DBG("spi dma read is done\n");
#ifdef CONFIG_SPI_ASYNC
    LOG_INF("asynchronous:%d\n", data->ctx.asynchronous);
    if (!data->ctx.asynchronous) {
        k_sem_give(&data->dma_sync);
    } else {
        if (data->ctx.callback) {
            data->ctx.callback(dev, 1, data->ctx.callback_data);
        }
        if (!(data->ctx.config->operation & SPI_LOCK_ON)) {
            data->ctx.owner = NULL;
            k_sem_give(&data->ctx.lock);
        }
        dma_stop(dev, data->rxdma_chan);
    }
#else
    k_sem_give(&data->dma_sync);
#endif
    return;
}

static void dma_transceive_done_callback(const struct device *dev, void *callback_data, uint32_t ch,
                                         int type)
{
    struct acts_spi_data *data = (struct acts_spi_data *)callback_data;

    LOG_DBG("spi dma transceive is done\n");
#ifdef CONFIG_SPI_ASYNC
    LOG_INF("asynchronous:%d\n", data->ctx.asynchronous);
    if (!data->ctx.asynchronous) {
        k_sem_give(&data->dma_sync);
    } else {
        if (data->ctx.callback) {
            data->ctx.callback(dev, 1, data->ctx.callback_data);
        }
        if (!(data->ctx.config->operation & SPI_LOCK_ON)) {
            data->ctx.owner = NULL;
            k_sem_give(&data->ctx.lock);
        }
        dma_stop(dev, data->rxdma_chan);
        dma_stop(dev, data->txdma_chan);
    }
#else
    k_sem_give(&data->dma_sync);
#endif

    return;
}

static int spi_acts_start_dma(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                              uint32_t dma_chan, uint8_t *buf, int32_t len, bool is_tx,
                              dma_callback_t callback)
{
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    struct dma_config dma_cfg = {0};
    struct dma_block_config dma_block_cfg = {0};

    if (callback) {
        dma_cfg.dma_callback = callback;
        dma_cfg.user_data = data;
        dma_cfg.complete_callback_en = 1;
    }

    dma_cfg.block_count = 1;
    dma_cfg.head_block = &dma_block_cfg;
    dma_block_cfg.block_size = len;
    if (is_tx) {
        dma_cfg.dma_slot = cfg->txdma_id;
        dma_cfg.channel_direction = MEMORY_TO_PERIPHERAL;
        dma_block_cfg.source_address = (uint32_t)buf;
        dma_block_cfg.dest_address = (uint32_t)&spi->txdat;
        dma_cfg.dest_data_size = 1;
    } else {
        dma_cfg.dma_slot = cfg->rxdma_id;
        dma_cfg.channel_direction = PERIPHERAL_TO_MEMORY;
        dma_block_cfg.source_address = (uint32_t)&spi->rxdat;
        dma_block_cfg.dest_address = (uint32_t)buf;
        dma_cfg.source_data_size = 1;
    }

    if (len < 8) { // data length is too short
        dma_cfg.source_burst_length = 1;
    }

    if (dma_config(data->dma_dev, dma_chan, &dma_cfg)) {
        LOG_ERR("dma%d config error", dma_chan);
        return -1;
    }

    if (dma_start(data->dma_dev, dma_chan)) {
        LOG_ERR("dma%d start error", dma_chan);
        return -1;
    }

    return 0;
}

static void spi_acts_stop_dma(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                              uint32_t dma_chan)
{
    dma_stop(data->dma_dev, dma_chan);
}

static int spi_acts_read_data_by_dma(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                                     uint8_t *buf, int32_t len)
{
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    int ret;

    spi->bc = len;
    spi->ctrl = (spi->ctrl & ~(SPI_CTL_WR_MODE_MASK | SPI_CTL_DMS_MASK)) | SPI_CTL_WR_MODE_READ |
                SPI_CTL_CLK_SEL_DMA | SPI_CTL_RX_DRQ_EN;

    if (len < 8) {
        spi->ctrl |= SPI_CTL_DMS_SINGLE;
    }
    k_sem_reset(&data->dma_sync);
    ret = spi_acts_start_dma(cfg, data, data->rxdma_chan, buf, len, false, dma_read_done_callback);
    if (ret) {
        LOG_ERR("faield to start dma chan 0x%x\n", data->rxdma_chan);
        goto out;
    }
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        /* wait until dma transfer is done */
        k_sem_take(&data->dma_sync, K_FOREVER);
    }
#else
    if (data->call_back) {
        ret = data->call_back(SPI_STAGE_PREPARE, len);
        if (ret > 0) {
            if (k_sem_take(&data->dma_sync, K_MSEC(ret))) {
                LOG_ERR("wait dma rx timeout=%d\n", ret);
            } else {
                ret = 0;
            }
        } else {
            LOG_ERR("spi callback err,stop rx,ret=%d\n", ret);
        }
        data->call_back(SPI_STAGE_FINSHED, len);
    } else {
        /* wait until dma transfer is done */
        k_sem_take(&data->dma_sync, K_FOREVER);
    }
#endif

out:
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        spi_acts_stop_dma(cfg, data, data->rxdma_chan);
        spi->ctrl = spi->ctrl & ~(SPI_CTL_CLK_SEL_DMA | SPI_CTL_RX_DRQ_EN);
    }
#else
    spi_acts_stop_dma(cfg, data, data->rxdma_chan);
    spi->ctrl = spi->ctrl & ~(SPI_CTL_CLK_SEL_DMA | SPI_CTL_RX_DRQ_EN);
#endif

    return ret;
}

static int spi_acts_write_data_by_dma(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                                      const uint8_t *buf, int32_t len)
{
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    int ret, i;

    spi->bc = len;
    spi->ctrl = (spi->ctrl & ~(SPI_CTL_WR_MODE_MASK | SPI_CTL_DMS_MASK)) | SPI_CTL_WR_MODE_WRITE |
                SPI_CTL_CLK_SEL_DMA | SPI_CTL_TX_DRQ_EN;

    if (len < 8) {
        spi->ctrl |= SPI_CTL_DMS_SINGLE;
    }
    k_sem_reset(&data->dma_sync);
    ret = spi_acts_start_dma(cfg, data, data->txdma_chan, (uint8_t *)buf, len, true,
                             dma_write_done_callback);
    if (ret) {
        LOG_ERR("faield to start tx dma chan 0x%x\n", data->txdma_chan);
        goto out;
    }
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        /* wait until dma transfer is done */
        k_sem_take(&data->dma_sync, K_FOREVER);
        /* wait until TX FIFO empty */
        while (!(spi->status & SPI_STATUS_TX_EMPTY))
            ;
    }
#else
    if (data->call_back) {
        ret = data->call_back(SPI_STAGE_PREPARE, len);
        if (ret > 0) {
            if (k_sem_take(&data->dma_sync, K_MSEC(ret))) {
                LOG_ERR("wait dma tx timeout=%d\n", ret);
            } else {
                ret = 0;
            }
        } else {
            LOG_ERR("spi callback err,stop tx,ret=%d\n", ret);
        }
        data->call_back(SPI_STAGE_FINSHED, len);
    } else {
        /* wait until dma transfer is done */
        k_sem_take(&data->dma_sync, K_FOREVER);
    }
#endif

    /* wait until TX FIFO empty */
    for (i = 0; i < 40; i++) { // 400 us
        if (spi->status & SPI_STATUS_TX_EMPTY) {
            break;
        }
        k_busy_wait(10);
    }
    if (i == 40) {
        for (i = 0; i < 10; i++) { // 10 ms
            if (spi->status & SPI_STATUS_TX_EMPTY) {
                break;
            }
            k_msleep(1);
        }
        if (i == 10) {
            LOG_ERR("spi fifo not enmpty\n");
        }
    }

out:
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        spi_acts_stop_dma(cfg, data, data->txdma_chan);
        spi->ctrl = spi->ctrl & ~(SPI_CTL_CLK_SEL_DMA | SPI_CTL_TX_DRQ_EN);
    }
#else
    spi_acts_stop_dma(cfg, data, data->txdma_chan);
    spi->ctrl = spi->ctrl & ~(SPI_CTL_CLK_SEL_DMA | SPI_CTL_TX_DRQ_EN);
#endif

    return ret;
}

int spi_acts_write_read_data_by_dma(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                                    const uint8_t *tx_buf, uint8_t *rx_buf, int32_t len)
{
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    int ret;

    spi->bc = len;
    spi->ctrl = (spi->ctrl & ~(SPI_CTL_WR_MODE_MASK | SPI_CTL_DMS_MASK)) |
                SPI_CTL_WR_MODE_READ_WRITE | SPI_CTL_CLK_SEL_DMA | SPI_CTL_TX_DRQ_EN |
                SPI_CTL_RX_DRQ_EN;

    if (len < 8) {
        spi->ctrl |= SPI_CTL_DMS_SINGLE;
    }
    k_sem_reset(&data->dma_sync);
    ret = spi_acts_start_dma(cfg, data, data->rxdma_chan, rx_buf, len, false,
                             dma_transceive_done_callback);
    if (ret) {
        LOG_ERR("faield to start dma rx chan 0x%x\n", data->rxdma_chan);
        goto out;
    }

    ret = spi_acts_start_dma(cfg, data, data->txdma_chan, (uint8_t *)tx_buf, len, true, NULL);
    if (ret) {
        LOG_ERR("faield to start dma tx chan 0x%x\n", data->txdma_chan);
        goto out;
    }
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        /* wait until dma transfer is done */
        k_sem_take(&data->dma_sync, K_FOREVER);
    }
#else
    if (data->call_back) {
        ret = data->call_back(SPI_STAGE_PREPARE, len);
        if (ret > 0) {
            if (k_sem_take(&data->dma_sync, K_MSEC(ret))) {
                LOG_ERR("wait dma txrx timeout=%d\n", ret);
            } else {
                ret = 0;
            }
        } else {
            LOG_ERR("spi callback err,stop txrx,ret=%d\n", ret);
        }
        data->call_back(SPI_STAGE_FINSHED, len);
    } else {
        /* wait until dma transfer is done */
        k_sem_take(&data->dma_sync, K_FOREVER);
    }

#endif

out:
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        spi_acts_stop_dma(cfg, data, data->rxdma_chan);
        spi_acts_stop_dma(cfg, data, data->txdma_chan);

        spi->ctrl = spi->ctrl & ~(SPI_CTL_CLK_SEL_DMA | SPI_CTL_TX_DRQ_EN | SPI_CTL_RX_DRQ_EN);
    }
#else
    spi_acts_stop_dma(cfg, data, data->rxdma_chan);
    spi_acts_stop_dma(cfg, data, data->txdma_chan);
    spi->ctrl = spi->ctrl & ~(SPI_CTL_CLK_SEL_DMA | SPI_CTL_TX_DRQ_EN | SPI_CTL_RX_DRQ_EN);
#endif

    return 0;
}

static int spi_acts_write_data_by_cpu(struct acts_spi_controller *spi, const uint8_t *wbuf,
                                      int32_t len)
{
    int tx_len = 0;

    /* switch to write mode */
    spi->bc = len;
    spi->ctrl = (spi->ctrl & ~SPI_CTL_WR_MODE_MASK) | SPI_CTL_WR_MODE_WRITE;
    while (tx_len < len) {
        if (!(spi->status & SPI_STATUS_TX_FULL)) {
            spi->txdat = *wbuf++;
            tx_len++;
        }
    }
    /* wait until TX FIFO empty */

    while (!(spi->status & SPI_STATUS_TX_EMPTY))
        ;
    return 0;
}

static int spi_acts_read_data_by_cpu(struct acts_spi_controller *spi, uint8_t *rbuf, int32_t len)
{
    int rx_len = 0;

    /* switch to write mode */
    spi->bc = len;
    spi->ctrl = (spi->ctrl & ~SPI_CTL_WR_MODE_MASK) | SPI_CTL_WR_MODE_READ;

    while (rx_len < len) {
        if (!(spi->status & SPI_STATUS_RX_EMPTY)) {
            *rbuf++ = spi->rxdat;
            rx_len++;
        }
    }

    return 0;
}

static int spi_acts_write_read_data_by_cpu(struct acts_spi_controller *spi, const uint8_t *wbuf,
                                           uint8_t *rbuf, int32_t len)
{
    int rx_len = 0, tx_len = 0;
    uint32_t cycle;
    /* switch to write mode */
    spi->bc = len;
    spi->ctrl = (spi->ctrl & ~SPI_CTL_WR_MODE_MASK) | SPI_CTL_WR_MODE_READ_WRITE;
    cycle = k_cycle_get_32();
    while (rx_len < len || tx_len < len) {

        while ((tx_len < rx_len + SPI_FIFO_LEN - 2) && (tx_len < len) &&
               !(spi->status & SPI_STATUS_TX_FULL)) {
            spi->txdat = *wbuf++;
            tx_len++;
        }

        while ((rx_len < len) && !(spi->status & SPI_STATUS_RX_EMPTY)) {
            *rbuf++ = spi->rxdat;
            rx_len++;
        }

        if (k_cyc_to_ms_ceil32(k_cycle_get_32() - cycle) > 1000) {
            LOG_ERR("spi err: txlen=%d, rxlen=%d, bc=0x%x, ctl=0x%x, status=0x%x\n", tx_len, rx_len,
                    spi->bc, spi->ctrl, spi->status);
            break;
        }
    }
    return 0;
}

int spi_acts_write_data(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                        const uint8_t *tx_buf, int len)
{
    int ret;

    if (cfg->flag_use_dma) {
        ret = spi_acts_write_data_by_dma(cfg, data, tx_buf, len);
    } else {
        ret = spi_acts_write_data_by_cpu((acts_spi_controller_t)cfg->spi_reg_base, tx_buf, len);
    }

    return ret;
}

int spi_acts_read_data(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                       uint8_t *rx_buf, int len)
{
    int ret;

    if (cfg->flag_use_dma) {
        ret = spi_acts_read_data_by_dma(cfg, data, rx_buf, len);
    } else {

        ret = spi_acts_read_data_by_cpu((acts_spi_controller_t)cfg->spi_reg_base, rx_buf, len);
    }

    return ret;
}

int spi_acts_write_read_data(const struct acts_spi_config *cfg, struct acts_spi_data *data,
                             uint8_t *tx_buf, uint8_t *rx_buf, int len)
{
    int ret;

    if (cfg->flag_use_dma) {

        ret = spi_acts_write_read_data_by_dma(cfg, data, tx_buf, rx_buf, len);
    } else {

        ret = spi_acts_write_read_data_by_cpu((acts_spi_controller_t)cfg->spi_reg_base, tx_buf,
                                              rx_buf, len);
    }

    return ret;
}

int spi_acts_transfer_data(const struct acts_spi_config *cfg, struct acts_spi_data *data)
{
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    struct spi_context *ctx = &data->ctx;
    int chunk_size;
    int ret = 0;

    chunk_size = spi_context_longest_current_buf(ctx);

    LOG_DBG("tx_len %d, rx_len %d, chunk_size %d", ctx->tx_len, ctx->rx_len, chunk_size);

    spi->ctrl |= SPI_CTL_RX_FIFO_EN | SPI_CTL_TX_FIFO_EN;

#ifdef STANDARD_SPI
    if (ctx->tx_buf && ctx->rx_buf) {
        ret = spi_acts_write_read_data(cfg, data, (uint8_t *)ctx->tx_buf, ctx->rx_buf, chunk_size);
        spi_context_update_tx(ctx, 1, chunk_size);
        spi_context_update_rx(ctx, 1, chunk_size);
    } else if (ctx->tx_len) {
        ret = spi_acts_write_data(cfg, data, (uint8_t *)ctx->tx_buf, chunk_size);
        spi_context_update_tx(ctx, 1, chunk_size);
    } else {
        ret = spi_acts_read_data(cfg, data, ctx->rx_buf, chunk_size);
        spi_context_update_rx(ctx, 1, chunk_size);
    }
#else
    if (ctx->tx_len && ctx->rx_len) {
        if (ctx->tx_buf != NULL) {
            ret = spi_acts_write_data(cfg, data, ctx->tx_buf, ctx->tx_len);
        }
        if (ctx->rx_buf != NULL) {
            ret = spi_acts_read_data(cfg, data, ctx->rx_buf, ctx->rx_len);
        }
        spi_context_update_tx(ctx, 1, ctx->tx_len);
        spi_context_update_rx(ctx, 1, ctx->rx_len);
    } else if (ctx->tx_len) {
        ret = spi_acts_write_data(cfg, data, (uint8_t *)ctx->tx_buf, chunk_size);
        spi_context_update_tx(ctx, 1, chunk_size);
    } else {
        ret = spi_acts_read_data(cfg, data, ctx->rx_buf, chunk_size);
        spi_context_update_rx(ctx, 1, chunk_size);
    }
#endif
    if (!ret) {
        spi_acts_wait_tx_complete(spi);
        if (spi->status & SPI_STATUS_ERR_MASK) {
            ret = -EIO;
        }
    }
    if (ret) {
        LOG_ERR("spi(%p) transfer error: ctrl: 0x%x, status: 0x%x", spi, spi->ctrl, spi->status);
    }
#ifdef CONFIG_SPI_ASYNC
    if (!data->ctx.asynchronous) {
        spi->ctrl = (spi->ctrl & ~SPI_CTL_WR_MODE_MASK) | SPI_CTL_WR_MODE_DISABLE;
        spi->ctrl &= ~SPI_CTL_MS_SEL_SLAVE;
        spi->status |= SPI_STATUS_ERR_MASK;
    }
#else
    spi->ctrl = (spi->ctrl & ~SPI_CTL_WR_MODE_MASK) | SPI_CTL_WR_MODE_DISABLE;
    spi->ctrl &= ~(SPI_CTL_RX_FIFO_EN | SPI_CTL_TX_FIFO_EN /*| SPI_CTL_MS_SEL_SLAVE*/);
    spi->status |= SPI_STATUS_ERR_MASK;
#endif

    return ret;
}

int spi_acts_configure(const struct acts_spi_config *cfg, struct acts_spi_data *spi_data,
                       const struct spi_config *config)
{
    uint32_t ctrl, word_size;
    uint32_t op = config->operation;
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    LOG_DBG("%p (prev %p): op 0x%x", config, spi_data->ctx.config, op);

    ctrl = SPI_CTL_DELAYCHAIN(cfg->delay_chain);
    if (!(op & SPI_MODE_CPOL)) {
        spi->ctrl &= ~SPI_CTL_MODE_MASK;
    }
    if (SPI_OP_MODE_MASTER == SPI_OP_MODE_GET(op)) {
        spi_acts_set_clk(cfg, config->frequency / 1000);
    }

    if (op & SPI_LINES_DUAL) {
        ctrl |= SPI_CTL_IO_MODE_DUAL;
    }
    if (op & SPI_LINES_QUAD) {
        ctrl |= SPI_CTL_IO_MODE_QUAD;
    }
    ctrl |= SPI_CTL_TOUT_CTRL_(cfg->spi_3wire);

    if (SPI_OP_MODE_SLAVE == SPI_OP_MODE_GET(op)) {
        ctrl |= SPI_CTL_MS_SEL_SLAVE;
    }

    word_size = SPI_WORD_SIZE_GET(op);
    if (word_size == 1) {
        ctrl |= SPI_CTL_FIFO_WIDTH_8BIT;
    } else if (word_size == 4) {
        ctrl |= SPI_CTL_FIFO_WIDTH_32BIT;
    } else {
        ctrl |= SPI_CTL_FIFO_WIDTH_8BIT;
    }

    if (op & SPI_MODE_CPOL) {
        ctrl |= SPI_CTL_MODE_CPOL;
    }

    if (op & SPI_MODE_CPHA) {
        ctrl |= SPI_CTL_MODE_CPHA;
    }

    if (op & SPI_MODE_LOOP) {
        ctrl |= SPI_CTL_LOOP;
    }

    if (op & SPI_TRANSFER_LSB) {
        ctrl |= SPI_CTL_SB_SEL_LSB;
    }

#if defined(CONFIG_SOC_SERIES_FALCON)
    if (cfg->clock_id == CLOCK_ID_SPI1) {
        ctrl |= SPI_CTL_REQ_ENABLE;
    }
#endif
    spi->ctrl = ctrl;

    /* At this point, it's mandatory to set this on the context! */
    spi_data->ctx.config = config;

    spi_context_cs_configure_all(&spi_data->ctx);

    return 0;
}

static int spi_acts_reset_control(const struct device *device)
{
    const struct acts_spi_config *config = DEV_CFG(device);
    struct acts_spi_data *data = DEV_DATA(device);
    const struct spi_config *spi_cfg;
    LOG_ERR("err:reset spi=0x%x\n", config->spi_reg_base);
    acts_clock_peripheral_enable(config->clock_id);
    acts_reset_peripheral(config->reset_id);
    spi_cfg = data->ctx.config;
    data->ctx.config = NULL;                   // spi power in s3, so init by next transfer
    spi_acts_configure(config, data, spi_cfg); // recvoery old mode

    return 0;
}
int transceive(const struct device *dev, const struct spi_config *config,
               const struct spi_buf_set *tx_bufs, const struct spi_buf_set *rx_bufs,
               bool asynchronous, spi_callback_t cb, void *userdata)
{
    const struct acts_spi_config *cfg = DEV_CFG(dev);
    ;
    struct acts_spi_data *data = DEV_DATA(dev);
    ;
    struct acts_spi_controller *spi = (acts_spi_controller_t)cfg->spi_reg_base;
    int ret;

    if ((tx_bufs && !tx_bufs->count) && (rx_bufs && !rx_bufs->count)) {
        return 0;
    }

    spi_context_lock(&data->ctx, asynchronous, cb, userdata, config);

    /* Configure */
    ret = spi_acts_configure(cfg, data, config);
    if (ret) {
        goto out;
    }

    /* Set buffers info */

    spi_context_buffers_setup(&data->ctx, tx_bufs, rx_bufs, 1);

    /* assert chip select */
    if (SPI_OP_MODE_MASTER == SPI_OP_MODE_GET(config->operation)) {
        spi->ctrl &= ~SPI_CTL_SS;
    }
    data->call_back = config->call_back;
    do {
        ret = spi_acts_transfer_data(cfg, data);
    } while (!ret && spi_acts_transfer_ongoing(data));

    /* deassert chip select */
    if (SPI_OP_MODE_MASTER == SPI_OP_MODE_GET(config->operation)) {
        spi->ctrl |= SPI_CTL_SS;
    } else {
        if (ret) {
            spi_acts_reset_control(dev);
        }
    }

out:
    spi_context_release(&data->ctx, ret);

    return ret;
}

static int spi_acts_transceive(const struct device *dev, const struct spi_config *config,
                               const struct spi_buf_set *tx_bufs, const struct spi_buf_set *rx_bufs)
{
    int ret;
    spi_wake_lock();
    ret = transceive(dev, config, tx_bufs, rx_bufs, false, NULL, NULL);
    spi_wake_unlock();
    return ret;
}

#ifdef CONFIG_SPI_ASYNC
static int spi_acts_transceive_async(const struct device *dev, const struct spi_config *config,
                                     const struct spi_buf_set *tx_bufs,
                                     const struct spi_buf_set *rx_bufs, spi_callback_t cb,
                                     void *userdata)
{
    return transceive(dev, config, tx_bufs, rx_bufs, true, cb, userdata);
}
#endif /* CONFIG_SPI_ASYNC */

static int spi_acts_release(const struct device *dev, const struct spi_config *config)
{
    // const struct acts_spi_config *cfg = DEV_CFG(dev);
    struct acts_spi_data *data = dev->data;
    if (SPI_OP_MODE_SLAVE == SPI_OP_MODE_GET(config->operation)) {
        spi_acts_reset_control(dev);
    } else {
        spi_context_unlock_unconditionally(&data->ctx);
    }
    return 0;
}

// #define SPI_TEST
#ifdef SPI_TEST
static int spi_test(const struct device *dev)
{
    struct spi_config config = {
        .frequency = 24000000,
        .operation = SPI_OP_MODE_MASTER | SPI_WORD_SET(1) | SPI_MODE_CPHA | SPI_MODE_CPOL,
        .slave = 0,
    };

    struct spi_buf_set tx_bufs;
    struct spi_buf_set rx_bufs;
    struct spi_buf tx_buf[1];
    struct spi_buf rx_buf[1];
    u8_t buf_tx[16];
    u8_t buf_rx[16] = {0};
    int ret;

    memset(buf_tx, 0x86, 16);

    printk("spi test:%s\n", dev->name);

    tx_buf[0].buf = buf_tx;
    tx_buf[0].len = 16;
    rx_buf[0].buf = buf_rx;
    rx_buf[0].len = 16;
    rx_bufs.buffers = rx_buf;
    rx_bufs.count = 1;
    tx_bufs.buffers = tx_buf;
    tx_bufs.count = 1;
    ret = spi_transceive(dev, &config, &tx_bufs, &rx_bufs);
    if (ret) {
        printk("spi test error\n");
    } else {
        printk("spi test pass\n");
    }
    printk("buf_rx : 0x%x 0x%x 0x%x 0x%x\n", buf_rx[0], buf_rx[1], buf_rx[14], buf_rx[15]);

    return 0;
}
#endif

#ifdef CONFIG_PM_DEVICE
int spi_acts_pm_control(const struct device *device, enum pm_device_action action)
{
    const struct acts_spi_config *config = DEV_CFG(device);
    struct acts_spi_data *data = DEV_DATA(device);
    const struct spi_config *spi_cfg;
    if (action == PM_DEVICE_ACTION_SUSPEND) {
        acts_reset_peripheral(config->reset_id);
        acts_clock_peripheral_disable(config->reset_id);
        pinctrl_apply_state(config->pcfg, PINCTRL_STATE_SLEEP);
    }
    if (action == PM_DEVICE_ACTION_RESUME) {
        acts_clock_peripheral_enable(config->clock_id);
        acts_reset_peripheral_deassert(config->reset_id);
        spi_cfg = data->ctx.config;
        data->ctx.config = NULL;                   // spi power in s3, so init by next transfer
        spi_acts_configure(config, data, spi_cfg); // recvoery old mode
        pinctrl_apply_state(config->pcfg, PINCTRL_STATE_DEFAULT);
    }
    return 0;
}
#else
#define spi_acts_pm_control NULL
#endif
int spi_acts_init(const struct device *dev)
{
    const struct acts_spi_config *config = DEV_CFG(dev);
    struct acts_spi_data *data = DEV_DATA(dev);
    struct acts_spi_controller *spi = (acts_spi_controller_t)config->spi_reg_base;
    int chan;
    int err;

    k_sem_init(&data->dma_sync, 0, 1);
    if (config->flag_use_dma) {

        data->dma_dev = device_get_binding(config->dma_dev_name);
        if (!data->dma_dev) {
            LOG_ERR("dma-dev binding err:%s\n", config->dma_dev_name);
            return -ENODEV;
        }
        chan = dma_request(data->dma_dev, config->txdma_chan);
        if (chan < 0) {
            LOG_ERR("dma-dev txchan config err chan=%d\n", config->txdma_chan);
            return -ENODEV;
        }
        data->txdma_chan = chan;
        chan = dma_request(data->dma_dev, config->rxdma_chan);
        if (chan < 0) {
            LOG_ERR("dma-dev rxchan config err chan=%d\n", config->txdma_chan);
            return -ENODEV;
        }
        data->rxdma_chan = chan;
    }
    printk("spi:clkreg=0x%x, dma=%d \n", config->spi_reg_base, config->flag_use_dma);

    /* enable spi controller clock */
    acts_clock_peripheral_enable(config->clock_id);
    /* reset spi controller */
    acts_reset_peripheral(config->reset_id);
    if (!data->spi_slave_init) {
        spi->ctrl &= ~SPI_CTL_MS_SEL_SLAVE;
    } else {
        spi->ctrl |= SPI_CTL_MS_SEL_SLAVE;
    }
    spi_context_unlock_unconditionally(&data->ctx);
    /* set spi mode */
    err = pinctrl_apply_state(config->pcfg, PINCTRL_STATE_DEFAULT);
    if (err < 0) {
        return err;
    }
#ifdef SPI_TEST
    spi_test(dev);
#endif

    return 0;
}

const struct spi_driver_api spi_acts_driver_api = {
    .transceive = spi_acts_transceive,
#ifdef CONFIG_SPI_ASYNC
    .transceive_async = spi_acts_transceive_async,
#endif
    .release = spi_acts_release,
};

#define dma_use(idx)                                                                               \
    (.dma_dev_name = DEVICE_DT_NAME(DMANODE), .txdma_id = SPI_TXDMA_ID(idx),                       \
     .txdma_chan = SPI_TXDMA_CHAN(idx), .rxdma_id = SPI_TXDMA_ID(idx),                             \
     .rxdma_chan = SPI_RXDMA_CHAN(idx), .flag_use_dma = 1, )

#define dma_not(idx) (.flag_use_dma = 0, )

#define SPI_ACTS_DEFINE_CONFIG(idx)                                                                \
    static void spi##idx##_irq_config(const struct device *port)                                   \
    {                                                                                              \
        IRQ_CONNECT(IRQN(idx), IRQ_PRIO(idx), spi_acts_isr, DEVICE_DT_GET(SPINODE(idx)), 0);       \
        irq_enable(IRQN(idx));                                                                     \
    }                                                                                              \
    static const struct acts_spi_config spi_acts_config_##idx = {                                  \
        .spi_reg_base = REG_BASE(idx),                                                             \
        .clock_id = CLK_ID(idx),                                                                   \
        .reset_id = RST_ID(idx),                                                                   \
        .spi_3wire = 0,                                                                            \
        .delay_chain = 0,                                                                          \
        COND_CODE_1(PROP(idx, use_tx_dma), dma_use(idx), dma_not(idx)).pcfg =                      \
            PINCTRL_DT_DEV_CONFIG_GET(SPINODE(idx)),                                               \
        .irq_config_func = spi##idx##_irq_config,                                                  \
    }

#define SPI_ACTS_DEVICE_INIT(idx)                                                                  \
    PINCTRL_DT_DEFINE(SPINODE(idx));                                                               \
    SPI_ACTS_DEFINE_CONFIG(idx);                                                                   \
    static struct acts_spi_data spi_acts_dev_data_##idx = {                                        \
        SPI_CONTEXT_INIT_LOCK(spi_acts_dev_data_##idx, ctx),                                       \
        SPI_CONTEXT_INIT_SYNC(spi_acts_dev_data_##idx, ctx),                                       \
        .spi_slave_init = SLAVE_INIT(idx),                                                         \
    };                                                                                             \
    PM_DEVICE_DT_DEFINE(SPINODE(idx), spi_acts_pm_control);                                        \
    DEVICE_DT_DEFINE(SPINODE(idx), &spi_acts_init, PM_DEVICE_DT_GET(SPINODE(idx)),                 \
                     &spi_acts_dev_data_##idx, &spi_acts_config_##idx, POST_KERNEL,                \
                     CONFIG_SPI_INIT_PRIORITY, &spi_acts_driver_api);

#if DT_NODE_HAS_STATUS(SPI1NODE, okay)
SPI_ACTS_DEVICE_INIT(1)
#endif
#if DT_NODE_HAS_STATUS(SPI2NODE, okay)
SPI_ACTS_DEVICE_INIT(2)
#endif
#if DT_NODE_HAS_STATUS(SPI3NODE, okay)
SPI_ACTS_DEVICE_INIT(3)
#endif
#if defined(CONFIG_SOC_SERIES_FALCON)
#if DT_NODE_HAS_STATUS(SPI4NODE, okay)
SPI_ACTS_DEVICE_INIT(4)
#endif
#endif
#ifdef SPI_TEST
static int cmd_spi_transceive(const struct shell *shell, size_t argc, char **argv)
{
    int ret = 0;
    uint8_t read_cmd[4] = {0x1a, 0x2b, 0x3c, 0x4d};
    uint8_t rdbuf[4] = {0};

    struct spi_config spi2_cfg = {
        .operation = SPI_OP_MODE_MASTER | SPI_WORD_SET(1),
        .slave = 0,
        .frequency = 2500000,
        .cs = NULL,
    };

    const struct spi_config *config = &spi2_cfg;

    const struct device *const spi_dev_2 = (struct device *)DEVICE_DT_GET(SPI2NODE);
    if (!spi_dev_2) {
        printk("spi device not found!\n");
        return 0;
    } else {
        printk("spi device has been found!\n");
    }

    struct spi_buf rdcmd_buf[1] = {{.buf = read_cmd, .len = 4}};

    struct spi_buf_set rdcmd_bufset = {.buffers = rdcmd_buf, .count = 1};

    struct spi_buf rd_buf[1] = {{.buf = rdbuf, .len = 4}};
    struct spi_buf_set rd_bufset = {.buffers = rd_buf, .count = 1};

    ret = spi_transceive(spi_dev_2, config, &rdcmd_bufset, &rd_bufset);
    k_msleep(100);
    if (ret) {
        printk("ERRO in trans\n");
    }

    printk("transceive rdbuf[0] = %x\n", rdbuf[0]);
    printk("transceive rdbuf[1] = %x\n", rdbuf[1]);
    printk("transceive rdbuf[2] = %x\n", rdbuf[2]);
    printk("transceive rdbuf[3] = %x\n", rdbuf[3]);

    return ret;
}

SHELL_CMD_REGISTER(spi_master_transceive, NULL, "dbg spi commands test", cmd_spi_transceive);

static int cmd_spi_read(const struct shell *shell, size_t argc, char **argv)
{
    int ret = 0;
    uint8_t rdbuf[4] = {0};

    struct spi_config spi2_cfg = {
        .operation = SPI_OP_MODE_MASTER | SPI_WORD_SET(1),
        .slave = 0,
        .frequency = 2500000,
        .cs = NULL,
    };

    const struct spi_config *config = &spi2_cfg;

    const struct device *const spi_dev_2 = (struct device *)DEVICE_DT_GET(SPI2NODE);
    if (!spi_dev_2) {
        printk("spi device not found!\n");
        return 0;
    } else {
        printk("spi device has been found!\n");
    }

    struct spi_buf rd_buf[1] = {{.buf = rdbuf, .len = 4}};
    struct spi_buf_set rd_bufset = {.buffers = rd_buf, .count = 1};

    ret = spi_read(spi_dev_2, config, &rd_bufset);
    k_msleep(100);
    if (ret) {
        printk("ERRO in trans\n");
    }

    printk("read rdbuf[0] = %x\n", rdbuf[0]);
    printk("read rdbuf[1] = %x\n", rdbuf[1]);
    printk("read rdbuf[2] = %x\n", rdbuf[2]);
    printk("read rdbuf[3] = %x\n", rdbuf[3]);
    return ret;
}
SHELL_CMD_REGISTER(spi_master_read, NULL, "dbg spi commands test", cmd_spi_read);

static int cmd_spi_write(const struct shell *shell, size_t argc, char **argv)
{
    int ret = 0;
    uint8_t tdbuf[4] = {0x1a, 0x2b, 0x3c, 0x4d};

    struct spi_config spi2_cfg = {
        .operation = SPI_OP_MODE_MASTER | SPI_WORD_SET(1),
        .slave = 0,
        .frequency = 2500000,
        .cs = NULL,
    };

    const struct spi_config *config = &spi2_cfg;

    const struct device *const spi_dev_2 = (struct device *)DEVICE_DT_GET(SPI2NODE);
    if (!spi_dev_2) {
        printk("spi device not found!\n");
        return 0;
    } else {
        printk("spi device has been found!\n");
    }

    struct spi_buf td_buf[1] = {{.buf = tdbuf, .len = 4}};
    struct spi_buf_set td_bufset = {.buffers = td_buf, .count = 1};

    ret = spi_write(spi_dev_2, config, &td_bufset);
    k_msleep(100);
    if (ret) {
        printk("ERRO in trans\n");
    }

    return ret;
}
SHELL_CMD_REGISTER(spi_master_write, NULL, "dbg spi commands test", cmd_spi_write);

static int cmd_spi_slave_test(const struct shell *shell, size_t argc, char **argv)
{
    // uint32_t ctrl = 0;
    uint32_t i = 0;
    const struct device *const spi_dev_2 = (struct device *)DEVICE_DT_GET(SPI2NODE);
    if (!spi_dev_2) {
        printk("spi2 slave device not found!\n");
        return 0;
    } else {
        printk("spi2 device has been found!\n");
    }
    // print last rx data
    printk("rx_count:%d\n", rx_count);
    for (i = 0; i < rx_count; i++) {
        printk(" 0x%0x", spi_rx_buff[i]);
        if ((i % 7 == 0) && (i != 0)) {
            printk("\n");
        }
    }
    rx_count = 0;
    // init tx data
    spi_tx_buff[0] = 0x01;
    spi_tx_buff[1] = 0x22;
    spi_tx_buff[2] = 0x33;
    spi_tx_buff[3] = 0x44;
    spi_tx_buff[4] = 0x55;
    spi_tx_buff[5] = 0x66;
    spi_tx_buff[6] = 0x77;
    spi_tx_buff[7] = 0x88;

    const struct acts_spi_config *config = DEV_CFG(spi_dev_2);
    struct acts_spi_controller *spi = (acts_spi_controller_t)config->spi_reg_base;
    k_sleep(K_MSEC(200));
    spi->ctrl &= ~SPI_CTL_MODE_MASK; // Mode0
    // spi->ctrl |= SPI_CTL_MODE_CPHA | SPI_CTL_MODE_CPOL;   //Mode3
    spi->ctrl |= SPI_CTL_RX_FIFO_EN | SPI_CTL_TX_FIFO_EN; // FIFO enable
    spi->ctrl |= SPI_CTL_RX_IRQ_EN;                       // rx irq enable
    spi->ctrl |= SPI_CTL_MS_SEL_SLAVE;                    // slave mode
    spi->ctrl |= SPI_CTL_FIFO_WIDTH_8BIT;                 // FIFO 8bit width
    spi->ctrl |= SPI_CTL_WR_MODE_READ_WRITE;              // spi write and read mode select

    spi->txdat = spi_tx_buff[0];
    spi->txdat = spi_tx_buff[1];
    spi->txdat = spi_tx_buff[2];
    spi->txdat = spi_tx_buff[3];
    spi->txdat = spi_tx_buff[4];
    spi->txdat = spi_tx_buff[5];
    spi->txdat = spi_tx_buff[6];
    spi->txdat = spi_tx_buff[7];

    if (config->irq_config_func != NULL) {
        config->irq_config_func(spi_dev_2);
    }
    return 0;
}
SHELL_CMD_REGISTER(spi_slave_test, NULL, "dbg spi commands test", cmd_spi_slave_test);
#endif