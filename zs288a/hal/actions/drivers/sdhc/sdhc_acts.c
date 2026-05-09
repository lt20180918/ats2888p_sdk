/*
 * Copyright 2024 Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT actions_acts_sdhc

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <drivers/sdhc_acts.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/pm/device.h>

#include <drivers/dma_acts.h>
#include <soc.h>
#include <string.h>

LOG_MODULE_REGISTER(sdhc, CONFIG_SDHC_LOG_LEVEL);

#define SDHC_ACTS_MAX_FREQ			(50000000)
#define SDHC_ACTS_MIN_FREQ			(100000)

/* SD_EN register */
#define SD_EN_DW_SHIFT                    (0)
#define SD_EN_DW(x)                       ((x) << SD_EN_DW_SHIFT)
#define SD_EN_DW_MASK                     SD_EN_DW(0x3)
#define	SD_EN_DW_1BIT                     SD_EN_DW(0x0)
#define	SD_EN_DW_4BIT                     SD_EN_DW(0x1)
#define	SD_EN_DW_8BIT                     SD_EN_DW(0x2) /* ONLY valid in SD0 */
#define SD_EN_SDIO                        BIT(3)
#define SD_EN_FIFO_WIDTH                  BIT(5) /* 0: 32bits 1: 8bits */
#define SD_EN_BUS_SEL_SHIFT               (6)
#define SD_EN_BUS_SEL(x)                  ((x) << SD_EN_BUS_SEL_SHIFT)
#define SD_EN_BUS_SEL_MASK                SD_EN_BUS_SEL(0x1)
#define	SD_EN_BUS_SEL_AHB                 SD_EN_BUS_SEL(0x0)
#define	SD_EN_BUS_SEL_DMA                 SD_EN_BUS_SEL(0x1)
#define SD_EN_ENABLE                      BIT(7)

#define SD_EN_CLK1                        BIT(8) /* 0: clock to pad SD_CLK0; 1: clock to pad SD_CLK1 */

#define SD_EN_SHIFT                       (9)
#define SD_EN_CSS_MASK                    (1 << SD_EN_SHIFT)
#define	SD_EN_CSS_LOW                     (0 << SD_EN_SHIFT)
#define	SD_EN_CSS_HIGH                    (1 << SD_EN_SHIFT)

#define SD_EN_RAND_SEL                    BIT(30) /* 0: USE EFFUSE bits; 1: use register SDx_SEED value */
#define SD_EN_RAND_EN                     BIT(31) /* 0: randomizer disable; 1: randomizer enable */

/* SD_CTL register */
#define SD_CTL_TM_SHIFT                   (0)
#define SD_CTL_TM(x)                      ((x) << SD_CTL_TM_SHIFT)
#define SD_CTL_TM_MASK                    SD_CTL_TM(0xf)
#define	SD_CTL_TM_CMD_NO_RESP             SD_CTL_TM(0x0)
#define	SD_CTL_TM_CMD_6B_RESP             SD_CTL_TM(0x1)
#define	SD_CTL_TM_CMD_17B_RESP            SD_CTL_TM(0x2)
#define	SD_CTL_TM_CMD_6B_RESP_BUSY        SD_CTL_TM(0x3)
#define	SD_CTL_TM_CMD_RESP_DATA_IN        SD_CTL_TM(0x4)
#define	SD_CTL_TM_CMD_RESP_DATA_OUT       SD_CTL_TM(0x5)
#define	SD_CTL_TM_DATA_IN                 SD_CTL_TM(0x6)
#define	SD_CTL_TM_DATA_OUT                SD_CTL_TM(0x7)
#define	SD_CTL_TM_CLK_OUT_ONLY            SD_CTL_TM(0x8)
#define SD_CTL_C7EN                       BIT(5) /* 0: enable CRC7 check; 1: disable CRC7 check */
#define SD_CTL_LBE                        BIT(6) /* enable last block send 8 more clocks */
#define SD_CTL_START                      BIT(7)
#define SD_CTL_TCN_SHIFT                  (8)
#define SD_CTL_TCN(x)                     ((x) << SD_CTL_TCN_SHIFT)
#define SD_CTL_TCN_MASK                   SD_CTL_TCN(0xf)
#define SD_CTL_SCC                        BIT(12)
#define SD_CTL_CMDLEN                     BIT(13) /* 0: don't drives CMD line to low; 1: drive CMD line to low */
#define SD_CTL_WDELAY_SHIFT               (16)
#define SD_CTL_WDELAY(x)                  ((x) << SD_CTL_WDELAY_SHIFT)
#define SD_CTL_WDELAY_MASK                SD_CTL_WDELAY(0xf)
#define SD_CTL_RDELAY_SHIFT               (20)
#define SD_CTL_RDELAY(x)                  ((x) << SD_CTL_RDELAY_SHIFT)
#define SD_CTL_RDELAY_MASK                SD_CTL_RDELAY(0xf)

/* SD_STATE register */
#define SD_STATE_C7ER                     BIT(0)
#define SD_STATE_RC16ER                   BIT(1)
#define SD_STATE_WC16ER                   BIT(2)
#define SD_STATE_CLC                      BIT(3)
#define SD_STATE_CLNR                     BIT(4)
#define SD_STATE_TRANS_IRQ_PD             BIT(5)
#define SD_STATE_TRANS_IRQ_EN             BIT(6)
#define SD_STATE_DAT0S                    BIT(7)
#define SD_STATE_SDIO_IRQ_EN              BIT(8)
#define SD_STATE_SDIO_IRQ_PD              BIT(9)
#define SD_STATE_DAT1S                    BIT(10)
#define SD_STATE_CMDS                     BIT(11)
#define SD_STATE_MEMRDY                   BIT(12)
#define SD_STATE_FIFO_FULL                BIT(12)
#define SD_STATE_FIFO_EMPTY               BIT(13)
#define SD_STATE_FIFO_RESET               BIT(14)
#define SD_STATE_TIMEOUT_ERROR            BIT(15)

#define SD_STATE_ERR_MASK                 (SD_STATE_CLNR | SD_STATE_WC16ER | \
											SD_STATE_RC16ER | SD_STATE_C7ER)

typedef enum {
	SDHC_DATA_NONE,
	SDHC_DATA_WRITE,
	SDHC_DATA_READ,
	SDHC_DATA_WRITE_DIRECT,
	SDHC_DATA_READ_DIRECT,
} trans_data_type;

/* sdhc hardware controller */
typedef struct {
	volatile uint32_t en;
	volatile uint32_t ctl;
	volatile uint32_t state;
	volatile uint32_t cmd;
	volatile uint32_t arg;
	volatile uint32_t rspbuf[5];
	volatile uint32_t dat;
	volatile uint32_t blk_size;
	volatile uint32_t blk_num;
} Sdhc;

struct sdhc_acts_config {
	Sdhc *base;
	const struct pinctrl_dev_config *pincfg;
	void (*irq_config_func)(void);
	struct gpio_dt_spec cd_gpios;
	struct gpio_dt_spec pwr_gpios;
	const char *dma_dev_name;
	uint32_t clock_max_hz;
	uint8_t clock_id;
	uint8_t reset_id;
	uint8_t clock_sel; /*0 or 1 select clk0 or clk1*/
	uint8_t dma_id;
	uint8_t dma_chan;
	uint8_t rdelay:4;
	uint8_t wdelay:4;
	uint8_t flag_use_dma:1;
	uint8_t bus_width:3;
	uint8_t data_reg_width:3;
};

struct sdhc_acts_data {
	struct k_sem trans_done;
	const struct device *dma_dev;
	uint32_t capability;
	uint8_t rdelay;
	uint8_t wdelay;
	uint8_t dma_chan;
	uint8_t reserved[1];
	struct k_sem dma_sync;
	struct k_mutex mtx;
};

/* this function is used for scanning delaychain */
int sdhc_set_delaychain(const struct device *dev, uint16_t rdelay, uint16_t wdelay)
{
	struct sdhc_acts_data *data;

	if (!dev) {
		LOG_ERR("Invalid sdhc dev");
		return -ENODEV;
	}

	data = dev->data;

	if (!data) {
		LOG_ERR("Invalid sdhc data");
		return -ESRCH;
	}

	data->rdelay = rdelay;
	data->wdelay = wdelay;

	return 0;
}

static int sdhc_acts_send_continuous_clock(Sdhc *sdhc, bool en_sel)
{
	if (en_sel)
		sdhc->ctl = (sdhc->ctl | SD_CTL_SCC);
	else
		sdhc->ctl = (sdhc->ctl & ~SD_CTL_SCC);

	return 0;
}

static int sdhc_acts_send_at_least_74_clocks(Sdhc *sdhc, uint8_t clock_sel)
{
	uint32_t en_bak;

	en_bak = sdhc->en;

	if (clock_sel)
		sdhc->en |= SD_EN_ENABLE | SD_EN_CLK1;
	else
		sdhc->en |= SD_EN_ENABLE;

	sdhc_acts_send_continuous_clock(sdhc, true);
	/* sdclk = 32M/128 or 24M/128, 500us can satisfy the demand of at least 74 clocks */
	k_busy_wait(500);
	sdhc_acts_send_continuous_clock(sdhc, false);

	sdhc->en = en_bak;

	return 0;
}

static int sdhc_acts_set_clock(const struct device *dev, unsigned int rate_hz)
{
	const struct sdhc_acts_config *config = dev->config;
	struct sdhc_acts_data *data = dev->data;
	uint32_t rdelay, wdelay;

	LOG_DBG("%s(clock_id=%d, rate_hz=%d)", __func__, config->clock_id, rate_hz);

	/*
	 * Set the RDELAY and WDELAY based on the sdhc clk.
	 */
	if (rate_hz <= 400000) {
		rdelay = 0xa;
		wdelay = 0xf;
	} else {
		rdelay = config->rdelay;
		wdelay = config->wdelay;
	}

	clk_set_rate(config->clock_id, rate_hz);

	/* config delay chain */
	data->rdelay = rdelay;
	data->wdelay = wdelay;

	return 0;
}

static int sdhc_acts_reset(const struct device *dev)
{
	const struct sdhc_acts_config *config = dev->config;
	Sdhc *sdhc = config->base;

	LOG_DBG("%s", __func__);

	/* backup sdhc controller */
	uint32_t en    = sdhc->en;
	uint32_t ctl   = sdhc->ctl;
	uint32_t state = sdhc->state;

	/* enable sdhc controller clock */
	acts_clock_peripheral_enable(config->clock_id);

	/* reset sdhc controller */
	acts_reset_peripheral(config->reset_id);

	/* restore sdhc controller */
	sdhc->ctl   = ctl;
	sdhc->state = state;
	sdhc->en    = en;
	sdhc->en   |= SD_EN_ENABLE;

	return 0;
}

static int sdhc_acts_get_host_props(const struct device *dev, struct sdhc_host_props *props)
{
	const struct sdhc_acts_config *config = dev->config;

	LOG_DBG("%s", __func__);

	memset(props, 0, sizeof(*props));

	props->f_max = SDHC_ACTS_MAX_FREQ;
	props->f_min = SDHC_ACTS_MIN_FREQ;
	props->host_caps.vol_330_support = true;
	props->host_caps.high_spd_support = true;
	props->power_delay = 20;
	props->is_spi = false;

	if (config->bus_width == 4)
		props->host_caps.bus_4_bit_support = true;
	else if (config->bus_width == 8)
		props->host_caps.bus_8_bit_support = true;

	return 0;
}

static int sdhc_acts_set_io(const struct device *dev, struct sdhc_io *ios)
{
	const struct sdhc_acts_config *config = dev->config;
	Sdhc *sdhc = config->base;

	LOG_DBG("%s(clock=%d, bus_width=%d, timing=%d, mode=%d)", __func__, ios->clock,
		ios->bus_width, ios->timing, ios->bus_mode);

	if (ios->clock > 0) {
		if ((config->clock_max_hz != 0) && (ios->clock > config->clock_max_hz)) {
			LOG_WRN("Upper sets SDCLK=%dMhz, but dts(clock-max-hz) limits %dMhz",
				ios->clock / 1000000, config->clock_max_hz / 1000000);
			ios->clock = config->clock_max_hz;
		} else if (ios->clock > SDHC_ACTS_MAX_FREQ) {
			ios->clock = SDHC_ACTS_MAX_FREQ;
			LOG_WRN("IC does not support SDCLK>%dMhz, so change it to the limit %dMhz",
				SDHC_ACTS_MAX_FREQ / 1000000, ios->clock / 1000000);
		}

		sdhc_acts_set_clock(dev, ios->clock);
		/* it is required to provide at least 74 SD clocks before sending cmd0 */
		if (ios->clock == SDMMC_CLOCK_400KHZ)
			sdhc_acts_send_at_least_74_clocks(sdhc, config->clock_sel);
	}

	if (ios->bus_width)	{
		sdhc->en &= ~SD_EN_DW_MASK;

		switch (ios->bus_width) {
		case SDHC_BUS_WIDTH1BIT:
			sdhc->en |= SD_EN_DW_1BIT;
			break;
		case SDHC_BUS_WIDTH4BIT:
			sdhc->en |= SD_EN_DW_4BIT;
			break;
		case SDHC_BUS_WIDTH8BIT:
			sdhc->en |= SD_EN_DW_8BIT;
		default:
			return -ENOTSUP;
		}
	}

	if (config->pwr_gpios.port) {
		if (ios->power_mode == SDHC_POWER_ON) {
			gpio_pin_set(config->pwr_gpios.port,
						 config->pwr_gpios.pin,
						 !config->pwr_gpios.dt_flags);
		} else {
			gpio_pin_set(config->pwr_gpios.port,
						 config->pwr_gpios.pin,
						 config->pwr_gpios.dt_flags);
		}
	}

	return 0;
}

static void sdhc_acts_isr(void *arg)
{
	struct device *dev = (struct device *)arg;
	const struct sdhc_acts_config *config = dev->config;
	struct sdhc_acts_data *data = dev->data;
	Sdhc *sdhc = config->base;
	uint32_t state;

	state = sdhc->state;

	if ((state & SD_STATE_TRANS_IRQ_EN) &&
		((state & SD_STATE_TRANS_IRQ_PD) ||
		(state & SD_STATE_ERR_MASK))) {
		k_sem_give(&data->trans_done);
	}

	/* clear irq pending, keep the error bits */
	sdhc->state = state & (SD_STATE_TRANS_IRQ_EN | SD_STATE_SDIO_IRQ_EN
					| SD_STATE_TRANS_IRQ_PD | SD_STATE_SDIO_IRQ_PD);
}

static int sdhc_acts_get_trans_mode(struct sdhc_command *cmd,
											  uint32_t flags,
											  uint32_t *trans_mode,
											  uint32_t *rsp_err_mask)
{
	uint32_t mode = 0, err_mask = 0;
	uint8_t rsp_type = cmd->response_type & SDHC_NATIVE_RESPONSE_MASK;

	switch (rsp_type) {
	case SD_RSP_TYPE_NONE:
		mode = SD_CTL_TM_CMD_NO_RESP;
		break;

	case SD_RSP_TYPE_R1:
		if (flags == SDHC_DATA_WRITE)
			mode = SD_CTL_TM_CMD_RESP_DATA_OUT;
		else if (flags == SDHC_DATA_READ)
			mode = SD_CTL_TM_CMD_RESP_DATA_IN;
		else if (flags == SDHC_DATA_WRITE_DIRECT)
			mode = SD_CTL_TM_DATA_OUT;
		else if (flags == SDHC_DATA_READ_DIRECT)
			mode = SD_CTL_TM_DATA_IN;
		else
			mode = SD_CTL_TM_CMD_6B_RESP;

		err_mask = SD_STATE_CLNR | SD_STATE_C7ER | SD_STATE_RC16ER |
		   		   SD_STATE_WC16ER;
		break;

	case SD_RSP_TYPE_R1b:
		mode = SD_CTL_TM_CMD_6B_RESP_BUSY;
		err_mask = SD_STATE_CLNR | SD_STATE_C7ER;
		break;

	case SD_RSP_TYPE_R2:
		mode = SD_CTL_TM_CMD_17B_RESP;
		err_mask = SD_STATE_CLNR | SD_STATE_C7ER;
		break;

	case SD_RSP_TYPE_R3:
	case SD_RSP_TYPE_R4:
		mode = SD_CTL_TM_CMD_6B_RESP;
		err_mask = SD_STATE_CLNR;
		break;

	case SD_RSP_TYPE_R5:
	case SD_RSP_TYPE_R6:
	case SD_RSP_TYPE_R7:
		mode = SD_CTL_TM_CMD_6B_RESP;
		err_mask = SD_STATE_CLNR | SD_STATE_C7ER | SD_STATE_RC16ER |
		   		   SD_STATE_WC16ER;
		break;

	default:
		LOG_ERR("unsupported RSP %d\n", rsp_type);
		return -ENOTSUP;
	}

	if (trans_mode)
		*trans_mode = mode;

	if (rsp_err_mask)
		*rsp_err_mask = err_mask;

	return 0;
}

static int sdhc_acts_wait_cmd(Sdhc *sdhc, int timeout_ms)
{
	uint32_t start_time, curr_time;
	int err = 0;

	start_time = k_cycle_get_32();
	while (sdhc->ctl & SD_CTL_START) {
		curr_time = k_cycle_get_32();
		if (k_cyc_to_us_floor32(curr_time - start_time)
			>= (timeout_ms * 1000)) {
			LOG_ERR("sdhc cmd timeout");
			err = -ETIMEDOUT;
			break;
		}
	}

	/* if cmd/data trans timeout, clear BIT-Transfer Start for next transfer */
	if (err) {
		sdhc->ctl &= ~SD_CTL_START;
		start_time = k_cycle_get_32();
		while (sdhc->ctl & SD_CTL_START) {
			curr_time = k_cycle_get_32();
			if (k_cyc_to_us_floor32(curr_time - start_time)
				>= (10 * 1000)) {
				LOG_ERR("clear TS failed by software");
				break;
			}
		}
	}

	return err;
}

static int sdhc_acts_check_err(const struct sdhc_acts_config *config,
			      Sdhc *sdhc, uint32_t resp_err_mask)
{
	uint32_t state = sdhc->state & resp_err_mask;

	if (!(state & SD_STATE_ERR_MASK))
		return 0;

	if (state & SD_STATE_CLNR)
		LOG_DBG("Command No response");

	if (state & SD_STATE_C7ER)
		LOG_DBG("CRC command response Error");

	if (state & SD_STATE_RC16ER)
		LOG_DBG("CRC Read data Error");

	if (state & SD_STATE_WC16ER)
		LOG_DBG("CRC Write data Error");

	return 1;
}

static void sdhc_acts_trans_irq_setup(Sdhc *sdhc, bool enable)
{
	uint32_t key, state;

	key = irq_lock();

	state = sdhc->state;

	/* don't clear sdio pending */
	state &= ~SD_STATE_SDIO_IRQ_PD;
	if (enable)
		state |= SD_STATE_TRANS_IRQ_EN;
	else
		state &= ~SD_STATE_TRANS_IRQ_EN;

	sdhc->state = state;

	irq_unlock(key);
}

static bool sdhc_acts_data_is_ready(Sdhc *sdhc,
				   bool is_write, bool use_fifo)
{
	uint32_t state = sdhc->state;

	if (use_fifo)
		if (is_write)
			return (!(state & SD_STATE_FIFO_FULL));
		else
			return (!(state & SD_STATE_FIFO_EMPTY));
	else
		return (state & SD_STATE_MEMRDY);
}

static void sdhc_acts_dump_regs(Sdhc *sdhc)
{
	LOG_INF("** sdhc contoller register ** \n");
	LOG_INF("       BASE: %08x\n", (uint32_t)sdhc);
	LOG_INF("      SD_EN: %08x\n", sdhc->en);
	LOG_INF("     SD_CTL: %08x\n", sdhc->ctl);
	LOG_INF("   SD_STATE: %08x\n", sdhc->state);
	LOG_INF("     SD_CMD: %08x\n", sdhc->cmd);
	LOG_INF("     SD_ARG: %08x\n", sdhc->arg);
	LOG_INF(" SD_RSPBUF0: %08x\n", sdhc->rspbuf[0]);
	LOG_INF(" SD_RSPBUF1: %08x\n", sdhc->rspbuf[1]);
	LOG_INF(" SD_RSPBUF2: %08x\n", sdhc->rspbuf[2]);
	LOG_INF(" SD_RSPBUF3: %08x\n", sdhc->rspbuf[3]);
	LOG_INF(" SD_RSPBUF4: %08x\n", sdhc->rspbuf[4]);
	LOG_INF("SD_BLK_SIZE: %08x\n", sdhc->blk_size);
	LOG_INF(" SD_BLK_NUM: %08x\n", sdhc->blk_num);
#ifdef CMU_SD0CLK
	LOG_INF(" CMU_SD0CLK: %08x\n", sys_read32(CMU_SD0CLK));
#endif

#ifdef CMU_SD1CLK
	LOG_INF(" CMU_SD1CLK: %08x\n", sys_read32(CMU_SD1CLK));
#endif
}

static int sdhc_acts_transfer_by_cpu(const struct device *dev,
				    bool is_write, uint8_t *buf,
				    int len, uint32_t timeout_ms)
{
	const struct sdhc_acts_config *config = dev->config;
	Sdhc *sdhc = config->base;
	uint32_t start_time, curr_time;
	uint32_t data, data_len;

	sdhc->ctl |= SD_CTL_START;

	start_time = k_cycle_get_32();
	while (len > 0) {
		if (sdhc_acts_check_err(config, sdhc, SD_STATE_CLNR)) {
			return -EIO;
		}
		if (sdhc_acts_data_is_ready(sdhc, is_write, 0)) {
			data_len = len < config->data_reg_width ? len : config->data_reg_width;

			if (is_write) {
				if (((uint32_t)buf & 0x3) || data_len < config->data_reg_width)
					memcpy(&data, buf, data_len);
				else
					data = *((uint32_t *)buf);

				sdhc->dat = data;
			} else {
				data = sdhc->dat;

				if (((uint32_t)buf & 0x3) || data_len < config->data_reg_width)
					memcpy(buf, &data, data_len);
				else
					*((uint32_t *)buf) = data;
			}

			buf += data_len;
			len -= data_len;
		}

		curr_time = k_cycle_get_32();
		if (k_cyc_to_us_floor32(curr_time - start_time)
			>= (timeout_ms * 1000)) {
			LOG_ERR("mmc io timeout, is_write %d", is_write);
			return -ETIMEDOUT;
		}
	}

	return 0;
}

#define DMA_IRQ_TC                           (0) /* DMA completion flag */
#define DMA_IRQ_HF                           (1) /* DMA half-full flag */
static void dma_done_callback(const struct device *dev, void *callback_data, uint32_t ch , int type)
{
	struct sdhc_acts_data *data = (struct sdhc_acts_data *)callback_data;

	ARG_UNUSED(dev);
	ARG_UNUSED(ch);

	if (type != DMA_IRQ_TC)
		return;

	LOG_DBG("sdhc dma transfer is done:0x%x\n", (u32_t)data);

	k_sem_give(&data->dma_sync);
}

static int sdhc_acts_transfer_by_dma(const struct device *dev,
				    bool is_write, uint8_t *buf,
				    int len, uint32_t timeout_ms)
{
	const struct sdhc_acts_config *config = dev->config;
	Sdhc *sdhc = config->base;
	struct sdhc_acts_data *data = dev->data;
	struct dma_config dma_cfg = {0};
	struct dma_block_config dma_block_cfg = {0};
	int err;

	dma_cfg.dma_callback = dma_done_callback;
	dma_cfg.user_data = data;
	dma_cfg.complete_callback_en = 1;

	dma_cfg.block_count = 1;
	dma_cfg.head_block = &dma_block_cfg;
	dma_block_cfg.block_size = len;

	if (config->data_reg_width == 1) { /* if sd only supports one byte fifo depth */
		dma_cfg.dest_data_size = 1; /* fifo width is 8bit */
		dma_cfg.dest_burst_length = 1; /* dma single trans mode */
	} else {
		if (sdhc->en & SD_EN_FIFO_WIDTH) {
			dma_cfg.dest_data_size = 1; /* fifo width is 8bit */
		} else {
			dma_cfg.dest_data_size = 4; /* fifo width is 32bit */
		}
	}

	if (is_write) {
		dma_cfg.dma_slot = config->dma_id;
		dma_cfg.channel_direction = MEMORY_TO_PERIPHERAL;
		dma_block_cfg.source_address = (uint32_t)buf;
		dma_block_cfg.dest_address = (uint32_t)&sdhc->dat;
	} else {
		dma_cfg.dma_slot = config->dma_id;
		dma_cfg.channel_direction = PERIPHERAL_TO_MEMORY;
		dma_block_cfg.source_address = (uint32_t)&sdhc->dat;
		dma_block_cfg.dest_address = (uint32_t)buf;
	}

	if (dma_config(data->dma_dev, data->dma_chan, &dma_cfg)) {
		LOG_ERR("dma%d config error\n", data->dma_chan);
		return -1;
	}

	if (dma_start(data->dma_dev, data->dma_chan)) {
		LOG_ERR("dma%d start error\n", data->dma_chan);
		return -1;
	}

	sdhc->en |= SD_EN_BUS_SEL_DMA;
	sdhc_acts_trans_irq_setup(sdhc, true);

	/* start mmc controller state machine */
	sdhc->ctl |= SD_CTL_START;

	/* wait until data transfer is done */
	err = k_sem_take(&data->trans_done, K_MSEC(timeout_ms));

	if(!err) {
		err = k_sem_take(&data->dma_sync, K_MSEC(timeout_ms));
	} else {
		LOG_ERR("sd trans irq, timeout=%dms\n", timeout_ms);
	}

	if (!err) {
		/* wait controller idle */
		err = sdhc_acts_wait_cmd(sdhc, timeout_ms);
	} else {
		LOG_ERR("dma%d sdhc trans, timeout=%dms\n", data->dma_chan, timeout_ms);
	}

	sdhc_acts_trans_irq_setup(sdhc, false);
	sdhc->en &= ~SD_EN_BUS_SEL_DMA;
	dma_stop(data->dma_dev, data->dma_chan);

	return err;
}

static int sdhc_acts_send_cmd(const struct device *dev, struct sdhc_command *cmd,
			      struct sdhc_data *sd_data)
{
	const struct sdhc_acts_config *config = dev->config;
	struct sdhc_acts_data *data = dev->data;
	Sdhc *sdhc = config->base;
	uint32_t flags, opcode_cmdidx;
	uint32_t ctl, rsp_err_mask, len, trans_mode;
	int err = 0;
	uint8_t rsp_type = cmd->response_type & SDHC_NATIVE_RESPONSE_MASK;

	opcode_cmdidx = (cmd->opcode) & (SD_DATAXFR_MASK | SD_CMDIDX_MASK);
	switch (opcode_cmdidx) {
	case SD_STREAM | SD_READ_MULTIPLE_BLOCK:
		flags = SDHC_DATA_READ_DIRECT;
		break;

	case SD_STREAM | SD_WRITE_MULTIPLE_BLOCK:
		flags = SDHC_DATA_WRITE_DIRECT;
		break;

	case SD_WRITE_SINGLE_BLOCK:
	case SD_WRITE_MULTIPLE_BLOCK:
		flags = SDHC_DATA_WRITE;
		break;

	case SD_READ_SINGLE_BLOCK:
	case SD_READ_MULTIPLE_BLOCK:
		flags = SDHC_DATA_READ;
		break;

	default:
		if (sd_data)
			flags = SDHC_DATA_READ;
		else
			flags = SDHC_DATA_NONE;
		break;
	}

	trans_mode = 0;
	err = sdhc_acts_get_trans_mode(cmd, flags, &trans_mode, &rsp_err_mask);
	if (err) {
		return err;
	}

	ctl = trans_mode | SD_CTL_RDELAY(data->rdelay) |
	      SD_CTL_WDELAY(data->wdelay);

	if ((sd_data) && !(cmd->opcode & SD_LBE_DIS))
		ctl |= SD_CTL_LBE;

	if (config->data_reg_width == 4) {
		if(sd_data && ((u32_t)sd_data->data & 0x3)) {
			sdhc->en |= SD_EN_FIFO_WIDTH;
			LOG_WRN("SDHC AppAddr=0x%08x is not 4-bytes Alignment\n", (u32_t)sd_data->data);
		} else {
			sdhc->en &= ~SD_EN_FIFO_WIDTH;
		}
	} else {
		sdhc->en |= SD_EN_FIFO_WIDTH;
	}

	if (config->clock_sel)
		sdhc->en |= SD_EN_ENABLE | SD_EN_CLK1;
	else
		sdhc->en |= SD_EN_ENABLE;

	/* Fix the issue of cmd12 clk stopped.
	 * Needed to extrally config TM1 in CTL reg when using TM3, for example:
	 * 1.TM1 2.TM3 3.start
	 */
	if (trans_mode == SD_CTL_TM_CMD_6B_RESP_BUSY) {
		sdhc->ctl = (ctl & ~SD_CTL_TM_MASK) | SD_CTL_TM_CMD_6B_RESP;
	}

	sdhc->ctl = ctl;
	sdhc->arg = cmd->arg;
	sdhc->cmd = (cmd->opcode & SD_CMDIDX_MASK);
	sdhc->blk_num = 0;
	sdhc->blk_size = 0;

	if (!sd_data) {
		/* only command need to transfer */
		sdhc->ctl |= SD_CTL_START;
	} else {
		sdhc->blk_num = sd_data->blocks;
		sdhc->blk_size = sd_data->block_size;
		/* command with data transfer */
		len = sd_data->blocks * sd_data->block_size;
		/* When SD0 FIFO and DMA width is 32bits, data address in memory shall align by 32bits */
		if (!config->flag_use_dma) {
			err = sdhc_acts_transfer_by_cpu(dev,
			      ((flags == SDHC_DATA_WRITE) || (flags == SDHC_DATA_WRITE_DIRECT)) ? true : false,
			      sd_data->data, len, sd_data->timeout_ms);
		} else {
			err = sdhc_acts_transfer_by_dma(dev,
			      ((flags == SDHC_DATA_WRITE) || (flags == SDHC_DATA_WRITE_DIRECT)) ? true : false,
			      sd_data->data, len, sd_data->timeout_ms);
		}
	}

	err |= sdhc_acts_wait_cmd(sdhc, cmd->timeout_ms);
	err |= sdhc_acts_check_err(config, sdhc, rsp_err_mask);
	if (err) {
		/* CMD8/CMD55/ACMD41 err log is printed in upper
		 * not here for avoid sdhc_acts.c flooding the sreen.
		 */
		if ((cmd->opcode != SD_SEND_IF_COND) \
			&& (cmd->opcode != SD_APP_CMD) \
			&& (cmd->opcode != SD_APP_SEND_OP_COND) \
			&& (cmd->opcode != SD_SEND_STATUS)) {
			LOG_ERR("send cmd 0x%08x error, state 0x%x \n",
			         cmd->opcode, sdhc->state);
			sdhc_acts_dump_regs(sdhc);
		}
		sdhc_acts_reset(dev);
		return -EIO;
	}

	/* process responses */
	if (!sd_data && (rsp_type != SD_RSP_TYPE_NONE)) {
		if (rsp_type == SD_RSP_TYPE_R2) {
			/* LSB first */
			cmd->response[3] = sdhc->rspbuf[3];
			cmd->response[2] = sdhc->rspbuf[2];
			cmd->response[1] = sdhc->rspbuf[1];
			cmd->response[0] = sdhc->rspbuf[0];
		} else {
			cmd->response[0] = (sdhc->rspbuf[1] << 24) |
				(sdhc->rspbuf[0] >> 8);
			cmd->response[1] = (sdhc->rspbuf[1] << 24) >> 8;
		}
	}

	return 0;
}

static int sdhc_acts_init(const struct device *dev)
{
	const struct sdhc_acts_config *config = dev->config;
	struct sdhc_acts_data *data = dev->data;
	//Sdhc *sdhc = config->base;
	int chan, ret;

	/* Connect pins to the peripheral */
	ret = pinctrl_apply_state(config->pincfg, PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		LOG_ERR("pinctrl_apply_state() => %d", ret);
		return ret;
	}

	/* Enable module's clock */
	acts_clock_peripheral_enable(config->clock_id);

	/* reset sdhc controller */
	acts_reset_peripheral(config->reset_id);

	/* init sdhc power (if set) */
	if (config->pwr_gpios.port != NULL) {
		if (!gpio_is_ready_dt(&config->pwr_gpios)) {
			LOG_ERR("GPIO port for pwr_gpios pin is not ready");
			return -ENODEV;
		}
		ret = gpio_pin_configure_dt(&config->pwr_gpios, GPIO_OUTPUT);
		if (ret < 0) {
			LOG_ERR("Couldn't configure pwr_gpios pin; (%d)", ret);
			return ret;
		}
	}

	/* init carrier detect (if set) */
	if (config->cd_gpios.port != NULL) {
		if (!gpio_is_ready_dt(&config->cd_gpios)) {
			LOG_ERR("GPIO port for carrier-detect pin is not ready");
			return -ENODEV;
		}
		ret = gpio_pin_configure_dt(&config->cd_gpios, GPIO_INPUT | GPIO_PULL_UP);
		if (ret < 0) {
			LOG_ERR("Couldn't configure carrier-detect pin; (%d)", ret);
			return ret;
		}
	}

	if(config->flag_use_dma) {
		data->dma_dev = device_get_binding(config->dma_dev_name);
		if (!data->dma_dev) {
			LOG_ERR("cannot found dma device\n");
			return -ENODEV;
		}
		chan = dma_request(data->dma_dev, config->dma_chan);
		if(chan < 0){
			LOG_ERR("request dma chan config err chan=%d\n", config->dma_chan);
			return -ENODEV;
		}
		data->dma_chan = chan;
		LOG_INF("use dma=%d\n", chan);
		k_sem_init(&data->dma_sync, 0, 1);
	}

	k_sem_init(&data->trans_done, 0, 1);
	k_mutex_init(&data->mtx);

	config->irq_config_func();

	return 0;
}

/*
 * @brief check card insert status according to detect pin.
 * @retval <0-not inserted; 1-inserted; 2-detect pin not configed>
 */
static int sdhc_acts_get_card_present(const struct device *dev)
{
	const struct sdhc_acts_config *config = dev->config;

	if (config->cd_gpios.port == NULL) {
		return -1;
	}

	return gpio_pin_get_dt(&config->cd_gpios);
}

static int sdhc_acts_card_busy(const struct device *dev)
{
	const struct sdhc_acts_config *config = dev->config;
	Sdhc *sdhc = config->base;

	return (sdhc->ctl & SD_CTL_START) ? -EBUSY : 0;
}

static int sdhc_acts_request_inner(const struct device *dev, struct sdhc_command *cmd,
				   struct sdhc_data *sd_data)
{
	int ret;

	LOG_DBG("%s(opcode=%d, arg=0x%08x, data=0x%08x, rsptype=%d)", __func__, cmd->opcode, cmd->arg,
		(uint32_t)sd_data, cmd->response_type & SDHC_NATIVE_RESPONSE_MASK);

	ret = sdhc_acts_send_cmd(dev, cmd, sd_data);

	LOG_DBG("RSP0=%08x, RPS1=%08x, RPS2=%08x,RSP3=%08x", cmd->response[0],
		cmd->response[1], cmd->response[2], cmd->response[3]);

	return ret;
}

static int sdhc_acts_request(const struct device *dev, struct sdhc_command *cmd,
			     struct sdhc_data *sd_data)
{
	struct sdhc_acts_data *data = dev->data;
	int ret;

	ret = k_mutex_lock(&data->mtx, K_MSEC(cmd->timeout_ms));
	if (ret) {
		LOG_ERR("Could not access card");
		return -EBUSY;
	}

	do {
		ret = sdhc_acts_request_inner(dev, cmd, sd_data);
	} while (ret != 0 && (cmd->retries-- > 0));

	k_mutex_unlock(&data->mtx);

	return ret;
}

#ifdef CONFIG_PM_DEVICE
static void sdhc_acts_suspend(const struct device *sdhc_dev)
{
	const struct sdhc_acts_config *config = sdhc_dev->config;

	if (config->pwr_gpios.port) {
		gpio_pin_set(config->pwr_gpios.port,
                     config->pwr_gpios.pin,
                     config->pwr_gpios.dt_flags);
	}

	pinctrl_apply_state(config->pincfg, PINCTRL_STATE_SLEEP);
	acts_reset_peripheral_assert(config->reset_id);
	acts_clock_peripheral_disable(config->clock_id);
}

static void sdhc_acts_resume(const struct device *sdhc_dev)
{
	const struct sdhc_acts_config *config = sdhc_dev->config;

	if (config->pwr_gpios.port) {
		gpio_pin_set(config->pwr_gpios.port,
                     config->pwr_gpios.pin,
                     !config->pwr_gpios.dt_flags);
	}

	pinctrl_apply_state(config->pincfg, PINCTRL_STATE_DEFAULT);
	acts_clock_peripheral_enable(config->clock_id);
	acts_reset_peripheral_deassert(config->reset_id);
}

int sdhc_acts_pm_control(const struct device *dev, enum pm_device_action action)
{
	int ret = 0;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		sdhc_acts_resume(dev);
		break;

	case PM_DEVICE_ACTION_SUSPEND:
		sdhc_acts_suspend(dev);
		break;

	default:
		break;
	}

	return ret;
}
#endif

static const struct sdhc_driver_api sdhc_api = {
	.reset = sdhc_acts_reset,
	.get_host_props = sdhc_acts_get_host_props,
	.set_io = sdhc_acts_set_io,
	.get_card_present = sdhc_acts_get_card_present,
	.request = sdhc_acts_request,
	.card_busy = sdhc_acts_card_busy,
};

#define dma_use(N)  	(\
		.dma_dev_name =  DEVICE_DT_NAME(DT_NODELABEL(pdma0)), \
		.dma_id = DT_INST_PROP(N, dma_id),\
		.dma_chan = DT_INST_PROP(N, dma_chan),\
		.flag_use_dma = 1,					\
		)

#define dma_not(N)	(\
		.flag_use_dma = 0, \
		 )

#define SDHC_ACTS_DEFINE_CONFIG(N)                                                           \
	static void sdhc_acts_##N##_irq_config(void)                                \
	{\
		IRQ_CONNECT(DT_INST_IRQN(N), DT_INST_IRQ(N, priority),      \
				sdhc_acts_isr,                 \
				DEVICE_DT_INST_GET(N), 0);  \
		irq_enable(DT_INST_IRQN(N));                    \
	}\
	PINCTRL_DT_INST_DEFINE(N);                                                       \
	static const struct sdhc_acts_config sdhc_##N##_config = {                     \
		.base = (Sdhc *)DT_INST_REG_ADDR(N),                                        \
		.irq_config_func = sdhc_acts_##N##_irq_config,                              \
		.pincfg = PINCTRL_DT_INST_DEV_CONFIG_GET(N),                                 \
		.clock_id = DT_INST_PROP(N, clock_id),                                       \
		.reset_id = DT_INST_PROP(N, reset_id),                                       \
		.clock_sel = DT_INST_PROP(N, clock_sel),                                     \
		.clock_max_hz = DT_INST_PROP(N, clock_max_hz),                               \
		.bus_width = DT_INST_PROP(N, bus_width),                                     \
		.data_reg_width = DT_INST_PROP(N, data_reg_width),                           \
		.cd_gpios  = GPIO_DT_SPEC_INST_GET_OR(N, cd_gpios, {0}),                     \
		.pwr_gpios = GPIO_DT_SPEC_INST_GET_OR(N, pwr_gpios, {0}),                    \
		.rdelay    = DT_INST_PROP(N, rdelay),                                        \
		.wdelay    = DT_INST_PROP(N, wdelay),                                        \
		COND_CODE_1(DT_NODE_HAS_PROP(DT_INST(N, DT_DRV_COMPAT), use_dma), dma_use(N), dma_not(N))\
	}

#define SDHC_ACTS_INIT(N) \
	SDHC_ACTS_DEFINE_CONFIG(N); \
	static struct sdhc_acts_data sdhc_##N##_data = {}; \
	DEVICE_DT_INST_DEFINE(N, &sdhc_acts_init, NULL, &sdhc_##N##_data, &sdhc_##N##_config, \
			      POST_KERNEL, CONFIG_SDHC_INIT_PRIORITY, &sdhc_api);

DT_INST_FOREACH_STATUS_OKAY(SDHC_ACTS_INIT)
