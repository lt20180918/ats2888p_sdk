/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio spdifrx physical implementation
 */

/*
 * Features
 *    - 32 level * 24bits FIFO
 *  - Support HDMI ARC
 *    - Support Sample Rate Change & Timeout Detect
 *    - Sample rate support up to 96KHz
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pinctrl.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include "../phy_audio_common.h"
#include <drivers/audio/audio_in.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(spdifrx0, LOG_LEVEL_INF);

/********************************** SPDIFRX CONFIGURATION **********************************/

/* Specify minimal CORE_PLL clock for spdifrx. */
#define CONFIG_AUDIO_SPDIFRX_0_MIN_COREPLL_CLOCK (50000000)
/******************************************************************************************/
#define SPDIFRXNODE  DT_NODELABEL(spdifrx)
#define PROP(prop)  DT_PROP(SPDIFRXNODE, prop)
#define HAS_PROP(prop)  DT_NODE_HAS_PROP(SPDIFRXNODE, prop)

#define REG_BASE DT_REG_ADDR(SPDIFRXNODE)
#define CLK_ID PROP(clock_id)
#define RST_ID PROP(reset_id)
#if DT_NODE_HAS_STATUS(SPDIFRXNODE, okay)
PINCTRL_DT_DEFINE(SPDIFRXNODE);
#endif
#define DATA_SRC DT_PROP_OR(SPDIFRXNODE, data_src, 0)
/* Specify minimal CORE_PLL clock for spdifrx. */
#define CONFIG_AUDIO_SPDIFRX_0_MIN_COREPLL_CLOCK (50000000)

/**
*   SPDIF LOOPBACK EN
*   0: DISABLE
*   1: ENABLE
*/
#define CONFIG_AUDIO_SPDIFRX_0_LOOPBACK_EN               (0)

/*
* SPDIF IRQ SEND
* 0 :cpu
* 1: dsp
*/
#define CONFIG_AUDIO_SPDIFRX_0_IRQ_TO_CPU                  (0)

/*
 * SPDIFRX_CTL
 */
#define SPDIFR0_CTL_SENDDSP_INTEN                   BIT(31)
#define SPDIFR0_CTL_SENDCPU_INTEN                   BIT(30)
#define SPDIFR0_CTL_DATA_SRC_SHIFT                 17
#define SPDIFR0_CTL_DATA_SRC_MASK                  (0x7<<17)
#define SPDIFR0_CTL_DATA_SRC(x)                    (x<<17)
#define SPDIFR0_CTL_CHAN_MODE                       BIT(2)
#define SPDIFR0_CTL_LOOPBACK_EN                     BIT(1) /* Enable internal loopback */
#define SPDIFR0_CTL_SPDIF_RXEN                      BIT(0) /* SPDIF RX Enable */

/*
 * SPDIFRX_FIFOCTL
 */
#define SPDIFR0_FIFOCTL_FIFO_SRCNT_IE               BIT(31)
#define SPDIFR0_FIFOCTL_FIFO_MASK                   BIT(30)
#define SPDIFR0_FIFOCTL_VALIDITYCHECK               BIT(29)
#define SPDIFR0_FIFOCTL_PARITYCHECK                 BIT(28)
#define SPDIFR0_FIFOCTL_SRCNT_TH(x)                 (x<<26)
#define SPDIFR0_FIFOCTL_CHSTA_IE                    BIT(25)
#define SPDIFR0_FIFOCTL_SR_IE                       BIT(24)
#define SPDIFR0_FIFOCTL_PARITY_IE                   BIT(23)
#define SPDIFR0_FIFOCTL_BBEGIN_IE                   BIT(22)
#define SPDIFR0_FIFOCTL_SYNLOCK_IE                  BIT(21)
#define SPDIFR0_FIFOCTL_SYNCERR_IE                  BIT(20)
#define SPDIFR0_FIFOCTL_SIGON_IE                    BIT(19)
#define SPDIFR0_FIFOCTL_SIGOFF_IE                   BIT(18)
#define SPDIFR0_FIFOCTL_FILL_LEVEL_SHIFT            12
#define SPDIFR0_FIFOCTL_FILL_LEVEL_MASK             (0x1F<<12)
#define SPDIFR0_FIFOCTL_FILL_LEVEL(x)               (x<<12)
#define SPDIFR0_FIFOCTL_RXFIFO_DMAWIDTH             BIT(7)
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL_SHIFT          4
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL_MASK           (0x7<<4)
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL(x)             (x<<4)
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL_CPU            SPDIFR0_FIFOCTL_FIFO_OUT_SEL(0)
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL_DMA            SPDIFR0_FIFOCTL_FIFO_OUT_SEL(1)
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL_DSP            SPDIFR0_FIFOCTL_FIFO_OUT_SEL(3)
#define SPDIFR0_FIFOCTL_FIFO_OUT_SEL_DSP_DMA        SPDIFR0_FIFOCTL_FIFO_OUT_SEL(4)
#define SPDIFR0_FIFOCTL_RXFF_DSPDMA_DEN             BIT(3)
#define SPDIFR0_FIFOCTL_RXFFIE                      BIT(2)
#define SPDIFR0_FIFOCTL_RXFFDE                      BIT(1)
#define SPDIFR0_FIFOCTL_RXFRT                       BIT(0)

/*
 * SPDIFRX_FIFOSTA
 */
#define SPDIFRX_FIFOSTA_SRCNT_PD                    BIT(31)
#define SPDIFRX_FIFOSTA_CHSTA_PD                    BIT(25)
#define SPDIFRX_FIFOSTA_SAMPLEACK_PD                BIT(24)
#define SPDIFRX_FIFOSTA_PARITYO_PD                  BIT(23)
#define SPDIFRX_FIFOSTA_BLOCKBEGIN_PD               BIT(22)
#define SPDIFRX_FIFOSTA_SYNCLOCK_PD                 BIT(21)
#define SPDIFRX_FIFOSTA_SYNCERR_PD                  BIT(20)
#define SPDIFRX_FIFOSTA_SIGON_PD                    BIT(19)
#define SPDIFRX_FIFOSTA_SIGOFF_PD                   BIT(18)
#define SPDIFRX_FIFOSTA_PD_SHIFT                    (18)
#define SPDIFRX_FIFOSTA_SAMPLERATE_E                17
#define SPDIFRX_FIFOSTA_SAMPLERATE_SHIFT            10
#define SPDIFRX_FIFOSTA_SAMPLERATE_MASK             (0xFF<<10)
#define SPDIFRX_FIFOSTA_FIFO_ER                     BIT(9)
#define SPDIFRX_FIFOSTA_RXFEF                       BIT(8)
#define SPDIFRX_FIFOSTA_RXFIP                       BIT(7)
#define SPDIFRX_FIFOSTA_RXFS_SHIFT                  (0)
#define SPDIFRX_FIFOSTA_RXFS_MASK                   (0x3F<<0)
#define SPDIFRX_FIFOSTA_RXFS(x)                     ((x)<<0)

/*
 * SPDIFRX_DAT
 */
#define SPDIFRX_DAT_RXDAT_E                         31
#define SPDIFRX_DAT_RXDAT_SHIFT                     8
#define SPDIFRX_DAT_RXDAT_MASK                      (0xFFFFFF<<8)
#define SPDIFRX_DAT_VALIDITY                        BIT(7)
#define SPDIFRX_DAT_USERDATA                        BIT(6)
#define SPDIFRX_DAT_CHAN_STA                        BIT(5)
#define SPDIFRX_DAT_PARITY                          BIT(4)
#define SPDIFRX_DAT_CHAN_INDICAT                    BIT(3)
#define SPDIFRX_DAT_BLOCK_BEGIN                     BIT(2)

/*
 * SPDIFRX_CSL
 */
#define SPDIFR0_CSL_SPDCSL_E                        (31) /* SPDIFRX Channel State Low */
#define SPDIFR0_CSL_SPDCSL_SHIFT                    (0)
#define SPDIFR0_CSL_SPDCSL_MASK                     (0xFFFFFFFF << SPDIFR0_CSL_SPDCSL_SHIFT)

/*
 * SPDIFRX_CSH
 */
#define SPDIFR0_CSH_SPDCSH_SHIFT                    (0) /* SPDIFRX Channel State High */
#define SPDIFR0_CSH_SPDCSH_MASK                     (0xFFFF << SPDIFR0_CSH_SPDCSH_SHIFT)

/*
 * SPDIFRX_HW_TRIG
 */
#define     HW_TRIG_SPDIFRX_INT_TO_RXEN             BIT(6)
#define     HW_TRIG_SPDIFRX_INT_TO_FIFODMA_EN       BIT(5)
#define     HW_TRIG_SPDIFRX_INT_TO_FIFO_DSPDMA_EN   BIT(4)
#define     HW_TRIG_SPDIFRX_INT_TO_I2STX_MASK       (0x7<<4)
#define     HW_TRIG_SPDIFRX_TRIGGER_SRC_SEL(x)      ((x) << 0)
#define     HW_TRIG_SPDIFRX_TRIGGER_SRC_SEL_SHIFT   0
#define     HW_TRIG_SPDIFRX_TRIGGER_SRC_SEL_MASK    (0xF<<0)

/*
 * SPDIFRX_SIGNAL_DET
 */
#define     SIGNAL_DET_DET_SRCNT_MASK               (0xFFFF<<16)
#define     SIGNAL_DET_DET_SRCNT_SHIFT              16
#define     SIGNAL_DET_DET_SRCNT(x)                 ((x) << 16)
#define     SIGNAL_DET_DET_THRESH_E                 15
#define     SIGNAL_DET_DET_THRESH_SHIFT             4
#define     SIGNAL_DET_DET_THRESH_MASK              (0xFFF<<4)
#define     SIGNAL_DET_DET_PERIOD_E                 3
#define     SIGNAL_DET_DET_PERIOD_SHIFT             2
#define     SIGNAL_DET_DET_PERIOD_MASK              (0x3<<2)
#define     SIGNAL_DET_SIGDET_EN                    BIT(0)

#define SPDIF_RX_SR_DETECT_MS                       (1)
/*
 * enum a_spdifrx_srd_sts_e
 * @brief The SPDIFRX sample rate detect status
 */
typedef enum {
    RX_SR_STATUS_NOTGET = 0, /* Still not get the sample rate */
    RX_SR_STATUS_CHANGE, /* sample rate detect change happened */
    RX_SR_STATUS_GET, /* has gotten the sample rate */
} a_spdifrx_srd_sts_e;

/**
 * struct phy_spdifrx_drv_data
 * @brief The software related data that used by physical spdifrx driver.
 */
struct phy_spdifrx_drv_data {
    int (*srd_callback)(void *cb_data, uint32_t cmd, void *param); /* sample rate detect callback */
    void *cb_data; /* callback user data */
    a_spdifrx_srd_sts_e srd_status; /* sample rate detect status */
    uint8_t sample_rate; /* channel sample rate */
    uint8_t spdif_clk_m; /* SPDIF clock M */
};

/**
 * struct phy_spdifrx_config_data
 * @brief The hardware related data that used by physical spdifrx driver.
 */
struct phy_spdifrx_config_data {
    uint32_t reg_base; /* SPDIFRX controller register base address */
    struct audio_dma_dt dma_fifo0; /* DMA resource for SPDIFRX */
    uint32_t min_corepll_clock; /* min_corepll_clock >= 8 x 128 x sr */
    void (*irq_config)(void); /* IRQ configuration function */
    uint8_t clk_id; /* SPDIFRX devclk id */
    uint8_t rst_id; /* SPDIFRX reset id */
    uint8_t irq_to_cpu; /* SPDIFRX IRQ to CPU */
    uint8_t data_src;
    uint8_t spdif_loopback;
    const struct pinctrl_dev_config *pcfg;
};

/*
 * @struct acts_audio_spdifrx
 * @brief SPDIFRX controller hardware register
 */
struct acts_audio_spdifrx {
    volatile uint32_t ctl; /* SPDIFRX Control0 */
    volatile uint32_t fifoctl; /* SPDIFRX FIFO control */
    volatile uint32_t fifostat; /* SPDIFRX FIFO state */
    volatile uint32_t fifodat; /* SPDIFRX FIFO data */
    volatile uint32_t csl; /* SPDIFRX Channel State Low */
    volatile uint32_t csh; /* SPDIFRX Channel State High */
    volatile uint32_t hw_trig; /* SPDIFRX sample rate detect */
    volatile uint32_t signal_det; /* SPDIFRX  sample rate detect timeout threshold */

};

/* @brief get the base address of SPDIFRX register */
static inline struct acts_audio_spdifrx *get_spdifrx_reg_base(struct device *dev)
{
    const struct phy_spdifrx_config_data *cfg = dev->config;
    return (struct acts_audio_spdifrx *)cfg->reg_base;
}

/* @brief dump spdifrx controller register */
static void spdifrx_dump_register(struct device *dev)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);

    LOG_WRN("** spdifrx contoller regster **");
    LOG_WRN("               BASE: %08x", (uint32_t)spdifrx_base);
    LOG_WRN("       SPDIFRX_CTL0: %08x", spdifrx_base->ctl);
    LOG_WRN("    SPDIFRX_FIFOCTL: %08x", spdifrx_base->fifoctl);
    LOG_WRN("    SPDIFRX_FIFOSTA: %08x", spdifrx_base->fifostat);
    LOG_WRN("   SPDIFRX_DAT_FIFO: %08x", spdifrx_base->fifodat);
    LOG_WRN("        SPDIFRX_CSL: %08x", spdifrx_base->csl);
    LOG_WRN("        SPDIFRX_CSH: %08x", spdifrx_base->csh);
    LOG_WRN("    SPDIFRX_HW_TRIG: %08x", spdifrx_base->hw_trig);
    LOG_WRN(" SPDIFRX_SIGNAL_DET: %08x", spdifrx_base->signal_det);
    LOG_WRN("      CMU_DEVCLKEN2: %08x", sys_read32(CMU_DEVCLKEN2));
    LOG_WRN("     CMU_SPDIFRXCLK: %08x", sys_read32(CMU_SPDIFRXCLK));
    LOG_WRN("       COREPLL_CTL: %08x", sys_read32(COREPLL_CTL));
}

/* @brief Prepare the clock and pinmux resources for the SPDIFRX enable */
static int phy_spdifrx_prepare_enable(struct device *dev, uint8_t sr)
{
    const struct phy_spdifrx_config_data *cfg = dev->config;
    struct phy_spdifrx_drv_data *data = dev->data;
    uint32_t core_pll;
    // struct board_pinmux_info pinmux_info;

    // board_get_spdifrx0_pinmux_info(&pinmux_info);

    // /* Config the spdifrx pin state */
    // acts_pinmux_setup_pins(pinmux_info.pins_config, pinmux_info.pins_num);

    /* SPDIFRX RMU normal */
    acts_reset_peripheral(cfg->rst_id);

    /* clear SPDIFRX clock */
    sys_write32((sys_read32(CMU_SPDIFRXCLK) & ~(CMU_SPDIFRXCLK_SPDIFRXCLKSRC_MASK
                | CMU_SPDIFRXCLK_SPDIFRXCLKDIV_MASK)), CMU_SPDIFRXCLK);

    /*set devpll*/
    // sys_write32(0x000000a2, DEVPLL_CTL);
    /* Select SPDIFRX clock source to be core_pll */
    sys_write32((sys_read32(CMU_SPDIFRXCLK) | CMU_SPDIFRXCLK_SPDIFRXCLKSRC(2)), CMU_SPDIFRXCLK);
    /* Select SPDIFRX clock divider */
    sys_write32((sys_read32(CMU_SPDIFRXCLK) | CMU_SPDIFRXCLK_SPDIFRXCLKDIV(2)), CMU_SPDIFRXCLK);//4 frequency division
    /* Select SPDIFRX clock enable */
    sys_write32((sys_read32(CMU_SPDIFRXCLK) | CMU_SPDIFRXCLK_SPDIFRXFIFOCLKEN), CMU_SPDIFRXCLK);
    if (sr < SAMPLE_RATE_8KHZ) {
        uint8_t pll_index, seires;
        if (SAMPLE_RATE_11KHZ == sr) {
            seires = AUDIOPLL_44KSR;
            data->spdif_clk_m = (90);
        } else {
            seires = AUDIOPLL_48KSR;
            data->spdif_clk_m = (98);
        }
        if (audio_pll_check_config(seires, &pll_index)) {
            LOG_ERR("pll check and config error");
            return -EFAULT;
        }
        sys_write32((sys_read32(CMU_SPDIFRXCLK) & (~0x3FF))
            | ((pll_index << 8)), CMU_SPDIFRXCLK);
    } else {
        core_pll = clk_rate_get_corepll();
        if (core_pll < cfg->min_corepll_clock) {
            LOG_ERR("too low frequency core_pll:%d mininum:%d", core_pll, cfg->min_corepll_clock);
            return -EACCES;
        }
        data->spdif_clk_m = (core_pll / 4000000);//4 frequency division
    }
    LOG_INF("sr:%d, spdif_clk_m:%d", sr, data->spdif_clk_m);
    /* this will also enable the HOSC clock to detect Audio Sample Rate */
    acts_clock_peripheral_enable(cfg->clk_id);

    return 0;
}

/* @brief Config the SPDIFRX FIFO source */
static int phy_spdifrx_fifo_config(struct device *dev, audio_fifouse_sel_e sel, audio_dma_width_e width)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    uint32_t fifoctl_val = 0;

    if (FIFO_SEL_CPU == sel) {
        fifoctl_val = (SPDIFR0_FIFOCTL_RXFFIE | SPDIFR0_FIFOCTL_RXFRT);
    } else if (FIFO_SEL_DMA == sel) {
        fifoctl_val = (SPDIFR0_FIFOCTL_FIFO_OUT_SEL_DMA | SPDIFR0_FIFOCTL_RXFFDE |
                        SPDIFR0_FIFOCTL_FILL_LEVEL(0x10) | SPDIFR0_FIFOCTL_RXFRT);
        if (DMA_WIDTH_16BITS == width)
            fifoctl_val |= SPDIFR0_FIFOCTL_RXFIFO_DMAWIDTH;
    } else if (FIFO_SEL_DSP == sel) {
        fifoctl_val = (SPDIFR0_FIFOCTL_FIFO_OUT_SEL_DSP | SPDIFR0_FIFOCTL_RXFFIE |
                        SPDIFR0_FIFOCTL_RXFRT);
    } else if (FIFO_SEL_DSP_DMA == sel) {
        fifoctl_val = (SPDIFR0_FIFOCTL_FIFO_OUT_SEL_DSP_DMA | SPDIFR0_FIFOCTL_RXFF_DSPDMA_DEN |
                        SPDIFR0_FIFOCTL_FILL_LEVEL(0x10) | SPDIFR0_FIFOCTL_RXFRT);
        if (DMA_WIDTH_16BITS == width)
            fifoctl_val |= SPDIFR0_FIFOCTL_RXFIFO_DMAWIDTH;
    } else {
        LOG_ERR("invalid fifo sel %d", sel);
        return -EINVAL;
    }

    spdifrx_base->fifoctl = fifoctl_val;

    return 0;
}

/* @brief SPDIF control and config */
static void phy_spdifrx_ctl_config(struct device *dev)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
     const struct phy_spdifrx_config_data *cfg = dev->config;
    spdifrx_base->ctl = 0;

    spdifrx_base->ctl |= SPDIFR0_CTL_DATA_SRC(cfg->data_src);
    if(cfg->spdif_loopback)
        spdifrx_base->ctl |= SPDIFR0_CTL_LOOPBACK_EN;
    /* spdif rx enable */
    spdifrx_base->ctl |= SPDIFR0_CTL_SPDIF_RXEN;
    return;
}

/* @brief Get the SPDIFRX channel status */
static void phy_spdifrx_channel_status_get(struct device *dev, audio_spdif_ch_status_t *sts)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);

    if (sts) {
        sts->csl = spdifrx_base->csl;
        sts->csh = (uint16_t)spdifrx_base->csh;
    }
}

/* @brief Check if the stream is the PCM format stream */
static bool phy_spdifrx_check_is_pcm(struct device *dev)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);

    /* The channel status bit1 indicats the stream is a linear PCM samples */
    if (spdifrx_base->csl & (1 << 1))
        return false;

    return true;
}

/* @brief Check if decode error happened */
static bool phy_spdifrx_check_decode_err(struct device *dev)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    bool ret = false;

    if (spdifrx_base->fifodat & SPDIFRX_FIFOSTA_FIFO_ER) {
        spdifrx_base->fifodat |= SPDIFRX_FIFOSTA_FIFO_ER;
        ret = true;
    }

    return ret;
}

static int __spdifrx_external_trigger_src(struct device *dev, uint8_t trigger_src)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);

    if (trigger_src > SRC_TWS1_IRQ1) {
        LOG_ERR("Invalid spdifrx trigger source %d", trigger_src);
        return -EINVAL;
    }
    spdifrx_base->hw_trig &= ~HW_TRIG_SPDIFRX_INT_TO_I2STX_MASK;
    spdifrx_base->hw_trig &= ~HW_TRIG_SPDIFRX_TRIGGER_SRC_SEL_MASK;
    spdifrx_base->hw_trig |= HW_TRIG_SPDIFRX_TRIGGER_SRC_SEL(trigger_src);

    LOG_INF("set spdifrx external trigger_src:%d", trigger_src);

    return 0;
}

static int __spdifrx_external_trigger_control(struct device *dev, spdif_ext_trigger_ctl_t *trigger_ctl)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    uint32_t reg = spdifrx_base->hw_trig;
    bool valid = false;

    LOG_DBG("extern trigger ctl:0x%x",trigger_ctl->trigger_ctl);

    if (!trigger_ctl) {
        LOG_ERR("Invalid parameter");
        return -EINVAL;
    }

    if (trigger_ctl->t.spdif_trigger_en) {
      /* disable spdifrx_en until external IRQ to trigger enable */
      if (spdifrx_base->ctl & SPDIFR0_CTL_SPDIF_RXEN) {
        spdifrx_base->ctl &= ~(SPDIFR0_CTL_SPDIF_RXEN);
      }

      reg |= HW_TRIG_SPDIFRX_INT_TO_RXEN;
      valid = true;
      LOG_INF("enable external trigger spdifrx enable");
    }

    if (trigger_ctl->t.spdif_fifo_drq_trigger_en) {
      /* disable spdifrx_fifo and drq until external IRQ to trigger enable */
      if (spdifrx_base->fifoctl & SPDIFR0_FIFOCTL_RXFRT) {
        spdifrx_base->fifoctl &= ~(SPDIFR0_FIFOCTL_RXFRT);
      }
      if (spdifrx_base->fifoctl & SPDIFR0_FIFOCTL_RXFFDE) {
        spdifrx_base->fifoctl &= ~(SPDIFR0_FIFOCTL_RXFFDE);
      }

      reg |= HW_TRIG_SPDIFRX_INT_TO_FIFODMA_EN;
      valid = true;
      LOG_INF("enable external trigger spdifrx drq enable");
    }

    if (trigger_ctl->t.spdif_fifo_dspdrq_trigger_en) {
        /* disable spdifrx_fifo and dspdrq until external IRQ to trigger enable */
      if (spdifrx_base->fifoctl & SPDIFR0_FIFOCTL_RXFRT) {
        spdifrx_base->fifoctl &= ~(SPDIFR0_FIFOCTL_RXFRT);
      }
      if (spdifrx_base->fifoctl & SPDIFR0_FIFOCTL_RXFF_DSPDMA_DEN) {
        spdifrx_base->fifoctl &= ~(SPDIFR0_FIFOCTL_RXFF_DSPDMA_DEN);
      }

		  reg |= HW_TRIG_SPDIFRX_INT_TO_FIFO_DSPDMA_EN;
		  valid = true;
		  LOG_INF("enable external trigger spdifrx dspdrq enable");
    }

    if (valid)
        spdifrx_base->hw_trig = reg;

    return 0;
}

/* @brief Enable spdifrx irq events */
static void phy_spdifrx_irq_en(struct device *dev)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    const struct phy_spdifrx_config_data *cfg = dev->config;
    /* config irq to cpu or dsp*/
    if(cfg->irq_to_cpu)
        spdifrx_base->ctl |= SPDIFR0_CTL_SENDDSP_INTEN;
    else
        spdifrx_base->ctl |= SPDIFR0_CTL_SENDCPU_INTEN;
    /* SPDIF RX receivcer becomes synch with input data stream input enable */
    spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_SYNLOCK_IE;
    /* SPDIF RX receivcer becomes synch err occ interrupt enable */
    spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_SYNCERR_IE;
    // spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_BBEGIN_IE;
    spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_FIFO_SRCNT_IE | SPDIFR0_FIFOCTL_SRCNT_TH(0x2);

    /* clear all IRQ pendings */
    spdifrx_base->fifostat = (SPDIFRX_FIFOSTA_SIGOFF_PD | SPDIFRX_FIFOSTA_SIGON_PD
                            | SPDIFRX_FIFOSTA_SYNCERR_PD | SPDIFRX_FIFOSTA_SYNCLOCK_PD
                            | SPDIFRX_FIFOSTA_BLOCKBEGIN_PD | SPDIFRX_FIFOSTA_PARITYO_PD
                            | SPDIFRX_FIFOSTA_SAMPLEACK_PD | SPDIFRX_FIFOSTA_CHSTA_PD
                            | SPDIFRX_FIFOSTA_SRCNT_PD);
    return;
}

static int phy_spdifrx_enable(struct device *dev, void *param)
{
    struct phy_spdifrx_drv_data *data = dev->data;
    ain_param_t *in_param = (ain_param_t *)param;
    spdifrx_setting_t *spdifrx_setting = in_param->spdifrx_setting;
    int ret;
    uint8_t width;
    audio_fifouse_sel_e sel = in_param->output_to;

    if (!in_param) {
        LOG_ERR("Invalid parameters");
        return -EINVAL;
    }

    if (in_param->sample_rate)
        data->sample_rate = in_param->sample_rate;

    if (spdifrx_setting && spdifrx_setting->srd_callback) {
        data->srd_callback = spdifrx_setting->srd_callback;
        data->cb_data = spdifrx_setting->cb_data;
    } else {
        data->srd_callback = NULL;
        data->cb_data = NULL;
    }

    /* Prepare the spdifrx clock and pinmux etc. */
    ret = phy_spdifrx_prepare_enable(dev, data->sample_rate);
    if (ret)
        return ret;

    /* Config the SPDIFRX FIFO */
    width = (in_param->channel_width == CHANNEL_WIDTH_16BITS)
                ?  DMA_WIDTH_16BITS : DMA_WIDTH_32BITS;
    ret = phy_spdifrx_fifo_config(dev, sel, width);
    if (ret) {
        LOG_ERR("Config SPDIFRX FIFO error %d", ret);
        return ret;
    }

    /* Control spdifrx and enable sample rate detect function */
    phy_spdifrx_ctl_config(dev);

    /* Enable SPDIFRX IRQs */
    phy_spdifrx_irq_en(dev);
    LOG_WRN("spdifrx0: enable is ok fifo se sel:%d", sel);
    return 0;
}

static int phy_spdifrx_disable(struct device *dev, void *param)
{
    const struct phy_spdifrx_config_data *cfg = dev->config;
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    struct phy_spdifrx_drv_data *data = dev->data;
    // uint8_t i;
    // struct board_pinmux_info pinmux_info;

    // board_get_spdifrx0_pinmux_info(&pinmux_info);

    // /* Set the spdifrx pins to be GPIO state for the power consume */
    // for (i = 0; i < pinmux_info.pins_num; i++)
    //     acts_pinmux_set(pinmux_info.pins_config[i].pin_num, 0);

    /* SPDIFRX FIFO reset */
    spdifrx_base->fifoctl &= ~SPDIFR0_FIFOCTL_RXFRT;

    /* SPDIF RX disable */
    spdifrx_base->ctl &= ~SPDIFR0_CTL_SPDIF_RXEN;

    /* SPDIF RX clock gating disable */
    acts_clock_peripheral_disable(cfg->clk_id);

    data->srd_callback = NULL;
    data->cb_data = NULL;
    data->sample_rate = 0;

    return 0;
}


static int phy_spdifrx_ioctl(struct device *dev, uint32_t cmd, void *param)
{
    const struct phy_spdifrx_config_data *cfg = dev->config;

    switch (cmd) {
    case PHY_CMD_DUMP_REGS:
    {
        spdifrx_dump_register(dev);
        break;
    }
    case AIN_CMD_SPDIF_GET_CHANNEL_STATUS:
    {
        audio_spdif_ch_status_t *sts = (audio_spdif_ch_status_t *)param;
        if (!sts) {
            LOG_ERR("Invalid parameters");
            return -EINVAL;
        }
        phy_spdifrx_channel_status_get(dev, sts);
        break;
    }
    case AIN_CMD_SPDIF_IS_PCM_STREAM:
    {
        if (phy_spdifrx_check_is_pcm(dev))
            *(bool *)param = true;
        else
            *(bool *)param = false;
        break;
    }
    case AIN_CMD_SPDIF_CHECK_DECODE_ERR:
    {
        if (phy_spdifrx_check_decode_err(dev))
            *(bool *)param = true;
        else
            *(bool *)param = false;
        break;
    }
    case PHY_CMD_GET_AIN_DMA_INFO:
    {
        struct audio_out_dma_info *info = (struct audio_out_dma_info *)param;
        info->dma_info.dma_chan = cfg->dma_fifo0.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo0.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo0.dma_id;
        break;
    }
  case AIN_CMD_SET_SPDIFRX_TRIGGER_SRC:
    {
        int ret = 0;
        uint8_t src = *(uint8_t *)param;
        ret = __spdifrx_external_trigger_src(dev, src);
        break;
    }
    case AIN_CMD_SPDIFRX_TRIGGER_CONTROL:
    {
        int ret = 0;
        spdif_ext_trigger_ctl_t *trigger_ctl = (spdif_ext_trigger_ctl_t *)param;
        ret = __spdifrx_external_trigger_control(dev, trigger_ctl);
        break;
    }
    default:
        LOG_ERR("Unsupport command %d", cmd);
        return -ENOTSUP;

    }

    return 0;
}

const struct phy_audio_driver_api phy_spdifrx_drv_api = {
    .audio_enable = phy_spdifrx_enable,
    .audio_disable = phy_spdifrx_disable,
    .audio_ioctl = phy_spdifrx_ioctl,
};

#if DT_NODE_HAS_STATUS(SPDIFRXNODE, okay)
/* dump spdifrx device tree infomation */
static void __spdifrx_dt_dump_info(const struct phy_spdifrx_config_data *cfg)
{
#if (PHY_DEV_SHOW_DT_INFO == 1)
    LOG_INF("**     SPDIFRX BASIC INFO     **");
    LOG_INF("             BASE: %08x", cfg->reg_base);
    LOG_INF("           CLK-ID: %08x", cfg->clk_id);
    LOG_INF("           RST-ID: %08x", cfg->rst_id);
    LOG_INF("        DMA0-NAME: %s", cfg->dma_fifo0.dma_dev_name);
    LOG_INF("          DMA0-ID: %08x", cfg->dma_fifo0.dma_id);
    LOG_INF("          DMA0-CH: %08x", cfg->dma_fifo0.dma_chan);
    LOG_INF("MIN-COREPLL-CLOCK: %08x", cfg->min_corepll_clock);
#endif
}

int phy_spdifrx_samplerate_detect(struct device *dev, int wait_time_ms)
{
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    struct phy_spdifrx_drv_data *data = dev->data;
    uint8_t rsamplerate = 0;
    uint8_t result = 0;
    uint32_t sr_cnt = 0;

    /* get the sample rate detect counter */
    sr_cnt = (spdifrx_base->signal_det & SIGNAL_DET_DET_SRCNT_MASK)>>
                SIGNAL_DET_DET_SRCNT_SHIFT;
    if (sr_cnt == 0) {
        LOG_WRN("sample rate detect counter is 0\n");
    }else
      rsamplerate =  ((data->spdif_clk_m * 192 * 1000) / (256 * sr_cnt));
    LOG_INF("data->spdif_clk_m:%d, reg counter = %d\n", data->spdif_clk_m, sr_cnt);
    LOG_INF("sample rate detect = %d\n", rsamplerate);
    if((rsamplerate == SAMPLE_RATE_8KHZ) ||
        (rsamplerate == SAMPLE_RATE_11KHZ) ||
        (rsamplerate == SAMPLE_RATE_12KHZ) ||
        (rsamplerate == SAMPLE_RATE_16KHZ) ||
        (rsamplerate == SAMPLE_RATE_22KHZ) ||
        (rsamplerate == SAMPLE_RATE_24KHZ) ||
        (rsamplerate == SAMPLE_RATE_32KHZ) ||
        (rsamplerate == SAMPLE_RATE_44KHZ) ||
        (rsamplerate == SAMPLE_RATE_48KHZ) ||
        (rsamplerate == SAMPLE_RATE_64KHZ) ||
        (rsamplerate == SAMPLE_RATE_88KHZ) ||
        (rsamplerate == SAMPLE_RATE_96KHZ) ||
        (rsamplerate == SAMPLE_RATE_176KHZ) ||
        (rsamplerate == SAMPLE_RATE_192KHZ) ||
        (rsamplerate == SAMPLE_RATE_384KHZ)){
      data->sample_rate = rsamplerate;
      result = 0;
    }else{
      data->sample_rate = 0;
      result = -EFAULT;
    }

    return result;
}

static void phy_spdifrx_isr(const void *arg)
{
    struct device *dev = (struct device *)arg;
    struct acts_audio_spdifrx *spdifrx_base = get_spdifrx_reg_base(dev);
    struct phy_spdifrx_drv_data *data = dev->data;
    uint32_t pending;
    uint8_t result= 0;
    LOG_WRN("irq pending 0x%x", spdifrx_base->fifostat);

    pending = spdifrx_base->fifostat;
    // spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_BBEGIN_IE;//延时一个包检测采样率
    // if(spdifrx_base->fifostat & SPDIFRX_FIFOSTA_BLOCKBEGIN_PD)
    // {
    //   spdifrx_base->fifostat |= SPDIFRX_FIFOSTA_BLOCKBEGIN_PD;
    //   LOG_WRN("SPDIFRX_FIFOSTA_BLOCKBEGIN_PD===\n");
    // }

    if(spdifrx_base->fifostat & SPDIFRX_FIFOSTA_SRCNT_PD)
    {
      spdifrx_base->fifostat = SPDIFRX_FIFOSTA_SRCNT_PD;
      // spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_BBEGIN_IE;//延时一个包检测采样率
      // if(spdifrx_base->fifostat & SPDIFRX_FIFOSTA_BLOCKBEGIN_PD)
      // {
      // spdifrx_base->fifoctl &= ~SPDIFR0_FIFOCTL_BBEGIN_IE;
        result = phy_spdifrx_samplerate_detect(dev, SPDIF_RX_SR_DETECT_MS);
        if (result == 0) {
            /* notify the sample rate event to user */
            if (data->srd_callback)
                data->srd_callback(data->cb_data, SPDIFRX_SRD_FS_CHANGE, (void *)&data->sample_rate);
        }

    }
    /* spdifrx receiver error */
    if (spdifrx_base->fifostat & SPDIFRX_FIFOSTA_SYNCERR_PD) {
        /* 关开2个互斥中断使能， */
        spdifrx_base->fifoctl &= ~SPDIFR0_FIFOCTL_SYNCERR_IE;
        spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_SYNLOCK_IE;
        if (data->srd_callback)
          data->srd_callback(data->cb_data, SPDIFRX_REV_ERR, (void *)&data->sample_rate);
        LOG_WRN("SPDIFRX_FIFOSTA_RECEIVER ERR\n");
    }
    /* spdifrx receiver data */
    if (spdifrx_base->fifostat & SPDIFRX_FIFOSTA_SYNCLOCK_PD) {
        /* 关开2个互斥中断使能 */
        spdifrx_base->fifoctl &= ~SPDIFR0_FIFOCTL_SYNLOCK_IE;
        spdifrx_base->fifoctl |= SPDIFR0_FIFOCTL_SYNCERR_IE;
        /* sample rate detect pending */
        if(spdifrx_base->fifostat & SPDIFRX_FIFOSTA_SAMPLEACK_PD)
        {
          spdifrx_base->fifostat |= SPDIFRX_FIFOSTA_SAMPLEACK_PD;
          /* notify the sample rate event to user */
          if (data->srd_callback)
            data->srd_callback(data->cb_data, SPDIFRX_REV_DATA, (void *)&data->sample_rate);
        }
        LOG_WRN("SPDIFRX_FIFOSTA_RECEIVER DATA\n");
    }

    /* clear pending */
    // spdifrx_base->fifostat |= pending;
    return;
}


static int phy_spdifrx_init(const struct device *dev)
{
    const struct phy_spdifrx_config_data *cfg = dev->config;
    struct phy_spdifrx_drv_data *data = dev->data;
    int err;
    /* clear driver data */
    memset(data, 0, sizeof(struct phy_spdifrx_drv_data));

    __spdifrx_dt_dump_info(cfg);

    /* reset SPDIFRX controller */
    acts_reset_peripheral(cfg->rst_id);

    if (cfg->irq_config)
        cfg->irq_config();

    if (cfg->pcfg == NULL) {
        return -ENODEV;
    }
    err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_DEFAULT);
    if (err < 0) {
        return err;
    }
    printk("SPDIFRX init successfully\n");

    return 0;
}

static void phy_spdifrx_irq_config(void);

/* physical spdifrx driver data */
static struct phy_spdifrx_drv_data phy_spdifrx_drv_data0;


/* physical spdifrx config data */
static const struct phy_spdifrx_config_data phy_spdifrx_config_data0 = {
    .reg_base = AUDIO_SPDIFRX_REG_BASE,
    AUDIO_DMA_FIFO_DEF(SPDIFRX, 0),
    .clk_id = CLOCK_ID_SPDIFRX,
    .rst_id = RESET_ID_SPDIFRX,
    .min_corepll_clock = CONFIG_AUDIO_SPDIFRX_0_MIN_COREPLL_CLOCK,
    .irq_to_cpu = CONFIG_AUDIO_SPDIFRX_0_IRQ_TO_CPU,
    .data_src = DATA_SRC,
    .spdif_loopback = CONFIG_AUDIO_SPDIFRX_0_LOOPBACK_EN,
    .irq_config = phy_spdifrx_irq_config,
    .pcfg = PINCTRL_DT_DEV_CONFIG_GET(SPDIFRXNODE),
};

DEVICE_DT_DEFINE(SPDIFRXNODE, &phy_spdifrx_init, NULL,
        &phy_spdifrx_drv_data0, &phy_spdifrx_config_data0,
        POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &phy_spdifrx_drv_api);

static void phy_spdifrx_irq_config(void)
{
    IRQ_CONNECT(IRQ_ID_SPDIF, CONFIG_AUDIO_SPDIFRX_0_IRQ_PRI,
            phy_spdifrx_isr,
            DEVICE_DT_GET(SPDIFRXNODE), 0);
    irq_enable(IRQ_ID_SPDIF);
}
#endif
