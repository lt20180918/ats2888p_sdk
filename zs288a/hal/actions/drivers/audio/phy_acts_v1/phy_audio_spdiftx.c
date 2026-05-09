/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio SPDIFTX physical implementation
 */

/*
 * Features
 *    - 32 level * 24bits FIFO
 *    - Support multiple devices (DAC + I2STX0 + SPDIFTX)
 *    - Sample rate support 32k/44.1k/48k/88.2k/96k/176.4k/192k
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/pinctrl.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include "../phy_audio_common.h"
#include <drivers/audio/audio_out.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(spdiftx0, LOG_LEVEL_DBG);

/********************************** SPDIFTX CONFIGURATION **********************************/

/* Enable the clock of SPDIFTX source from I2STX div2 clock. */
#define CONFIG_AUDIO_SPDIFTX_0_CLK_I2STX_DIV2       (0)
/******************************************************************************************/
#define SPDIFTXNODE  DT_NODELABEL(spdiftx)
#define PROP(prop)  DT_PROP(SPDIFTXNODE, prop)
#define HAS_PROP(prop)  DT_NODE_HAS_PROP(SPDIFTXNODE, prop)

#define REG_BASE DT_REG_ADDR(SPDIFTXNODE)
#define CLK_ID PROP(clock_id)
#define RST_ID PROP(reset_id)
#if DT_NODE_HAS_STATUS(SPDIFTXNODE, okay)
PINCTRL_DT_DEFINE(SPDIFTXNODE);
#endif
#define DATA_SRC DT_PROP_OR(SPDIFTXNODE, data_src, 0)
#define CLK_SRC DT_PROP_OR(SPDIFTXNODE, clk_src, 0)

/*
 * SPDIFTX_CTL
 */
#define     SPDIFTX_CTL_SENDDSP_INTEN                                         BIT(31)
#define     SPDIFTX_CTL_SENDCPU_INTEN                                         BIT(30)
#define     SPDIFTX_CTL_DATA_SRC_SHIFT                                        17
#define     SPDIFTX_CTL_DATA_SRCL_MASK                                        (0xF<<17)
#define     SPDIFTX_CTL_DATA_SRC(x)                                           (x<<17)
#define     SPDIFTX_CTL_SETPREAMB                                             BIT(16)
#define     SPDIFTX_CTL_PREAMDEL_SHIFT                                        12
#define     SPDIFTX_CTL_PREAMDEL_MASK                                         (0xF<<12)
#define     SPDIFTX_CTL_PREAMDEL(x)                                           (x<<12)
#define     SPDIFTX_CTL_TSAMPLERATE_SHIFT                                     4
#define     SPDIFTX_CTL_TSAMPLERATE_MASK                                      (0xFF<<4)
#define     SPDIFTX_CTL_TSAMPLERATE(x)                                        (x<<4)
#define     SPDIFTX_CTL_CHANN_MODE                                            BIT(2)
#define     SPDIFTX_CTL_DUPLICATE                                             BIT(1)
#define     SPDIFTX_CTL_TX_EN                                                 BIT(0)

/*
 * SPDIFTX_FIFO_CTL
 */
#define     SPDIFTX_FIFOCTL_VALIDITY_SET                                      BIT(20)
#define     SPDIFTX_FIFOCTL_CHANSTA_GEN                                       BIT(19)
#define     SPDIFTX_FIFOCTL_FIFO_SEL_SHIFT                                    17
#define     SPDIFTX_FIFOCTL_FIFO_SEL_MASK                                     (0x3<<17)
#define     SPDIFTX_FIFOCTL_FIFO_SEL(x)                                       (x<<17)
#define     SPDIFTX_FIFOCTL_EMPTY_LEVEL_SHIFT                                 12
#define     SPDIFTX_FIFOCTL_EMPTY_LEVEL_MASK                                  (0xF<<12)
#define     SPDIFTX_FIFOCTL_EMPTY_LEVEL(x)                                    (x<<12)
#define     SPDIFTX_FIFOCTL_TXFIFO_DMAWIDTH                                   BIT(7)
#define     SPDIFTX_FIFOCTL_FIFO_IN_SEL_SHIFT                                 4
#define     SPDIFTX_FIFOCTL_FIFO_IN_SEL_MASK                                  (0x7<<4)
#define     SPDIFTX_FIFOCTL_FIFO_IN_SEL(x)                                    (x<<4)
#define     SPDIFTX_FIFOCTL_FIFO_DSPDMA_DEN                                   BIT(3)
#define     SPDIFTX_FIFOCTL_FIFO_IEN                                          BIT(2)
#define     SPDIFTX_FIFOCTL_FIFO_DEN                                          BIT(1)
#define     SPDIFTX_FIFOCTL_FIFO_RST                                          BIT(0)

/*
 * SPDIFTX_FIFO_STA
 */
#define     SPDIFTX_FIFOSTA_FIFO_ER                                           BIT(9)
#define     SPDIFTX_FIFOSTA_TFFU                                              BIT(8)
#define     SPDIFTX_FIFOSTA_IP                                                BIT(7)
#define     SPDIFTX_FIFOSTA_STA_E                                             5
#define     SPDIFTX_FIFOSTA_STA_SHIFT                                         0
#define     SPDIFTX_FIFOSTA_STA_MASK                                          (0x3F<<0)

/*
 * SPDIFTX_DAT
 */
#define     SPDIFTX_DAT_DAT_E                                                 31
#define     SPDIFTX_DAT_DAT_SHIFT                                             8
#define     SPDIFTX_DAT_DAT_MASK                                              (0xFFFFFF<<8)
#define     SPDIFTX_DAT_CHAN_STA                                              7

/*
 * SPDIFTX_CSL
 */
#define SPDIFT0_CSL_SPDCSL_E                             (31) /* SPDIFTX Channel State Low */
#define SPDIFT0_CSL_SPDCSL_SHIFT                         (0)
#define SPDIFT0_CSL_SPDCSL_MASK                          (0xFFFFFFFF << SPDIFT0_CSL_SPDCSL_SHIFT)

/*
 * SPDIFTX_CSH
 */
#define SPDIFT0_CSH_SPDCSH_E                             (15) /* SPDIFTX Channel State High */
#define SPDIFT0_CSH_SPDCSH_SHIFT                         (0)
#define SPDIFT0_CSH_SPDCSH_MASK                          (0xFFFF << SPDIFT0_CSH_SPDCSH_SHIFT)

/*
 * SPDIFTX_HW_TRIG
 */
#define     HW_TRIG_SPDIFTX_INT_TO_TXEN                                       BIT(6)
#define     HW_TRIG_SPDIFTX_INT_TO_FIFODMA_EN                                 BIT(5)
#define     HW_TRIG_SPDIFTX_INT_TO_FIFODSPDMA_EN                              BIT(4)
#define     HW_TRIG_SPDIFTX_INT_TO_I2STX_MASK                                 (0x7<<4)
#define     HW_TRIG_SPDIFTX_TRIGGER_SRC_SEL(x)                                ((x) << 0)
#define     HW_TRIG_SPDIFTX_TRIGGER_SRC_SEL_SHIFT                             0
#define     HW_TRIG_SPDIFTX_TRIGGER_SRC_SEL_MASK                              (0xF<<0)

/*
 * other audio contl
*/
#define CMU_DACCLK_DACCLKSRC                  (4)
#define CMU_DACCLK_DACCLKDIV_SHIFT            (0)
#define CMU_DACCLK_DACCLKDIV_MASK             (0x3 << CMU_DACCLK_DACCLKDIV_SHIFT)
#define CMU_DACCLK_DACCLKDIV(x)               (x << CMU_DACCLK_DACCLKDIV_SHIFT)

/* test spdif channel state */
#define TEST_SPDTX_CSL                                   (0x12345678)
#define TEST_SPDTX_CSH                                   (0x9abc)

/* spdiftx FIFO source selection */
#define SPDIFTX_FIFO_SRC_DACFIFO1                        (0)
#define SPDIFTX_FIFO_SRC_I2STXFIFO                       (1)
#define SPDIFTX_FIFO_SRC_DACFIFO0_1                      (2) /* Only used in linkage with DAC mode */

/*
 * enum a_spdiftx_clksrc_e
 * @brief The SPDIFTX clock source selection
 */
typedef enum {
    CLK_SRCTX_SPDTX_MCLK = 0, /* DAC_256FS_CLK / 2 */
    CLK_SRCTX_DAC_256FS,
    CLK_SRCTX_I2SG0_MCLK, /* I2STX_MCLK  */
    CLK_SRCTX_I2SG1_MCLK, /* I2STX_MCLK / 2 */
    CLK_SRCTX_I2SG2_MCLK, /* SPDIFTX CLK */
    CLK_SRCTX_I2SG3_MCLK,
    CLK_SRCTX_I2SG4_MCLK
} a_spdiftx_clksrc_e;

/*
 * @struct acts_audio_spdiftx
 * @brief SPDIFTX controller hardware register
 */
struct acts_audio_spdiftx {
     volatile uint32_t ctl; /* SPDIFTX Control */
     volatile uint32_t fifo_ctl; /* SPDIFTX Control */
     volatile uint32_t fifo_sta; /* SPDIFTX Control */
     volatile uint32_t fifo_data; /* SPDIFTX Control */
     volatile uint32_t csl; /* SPDIFTX Channel State Low */
     volatile uint32_t csh; /* SPDIFTX Channel State High */
     volatile uint32_t hw_trig; /* SPDIFTX Channel State High */

};

/**
 * union phy_spdiftx_features
 * @brief The infomation from DTS to control the SPDIFTX features to enable or nor.
 */
typedef union {
    uint8_t raw;
    struct {
        uint8_t data_src : 3;
        uint8_t clk_src : 3; /* SPDIFTX clock from I2STX div2 clock */
    } v;
} phy_spdiftx_features;


/**
 * struct phy_spdiftx_drv_data
 * @brief The software related data that used by physical spdiftx driver.
 */
struct phy_spdiftx_drv_data {
    uint8_t linkage_mode : 1; /* The flag of linkage with i2stx */
    uint16_t sr; /* The flag of linkage with i2stx */
};

/**
 * struct phy_spdiftx_config_data
 * @brief The hardware related data that used by physical spdiftx driver.
 */
struct phy_spdiftx_config_data {
    uint32_t reg_base; /* SPDIFTX controller register base address */
    uint8_t clk_id; /* SPDIFTX devclk id */
    uint8_t rst_id; /* SPDIFTX reset id */
    struct audio_dma_dt dma_fifo0;
    phy_spdiftx_features features; /* SPDIFTX features */
    const struct pinctrl_dev_config *pcfg;
};

/* @brief get the base address of SPDIFTX register */
static inline struct acts_audio_spdiftx *get_spdiftx_reg_base(struct device *dev)
{
    const struct phy_spdiftx_config_data *cfg = dev->config;
    return (struct acts_audio_spdiftx *)cfg->reg_base;
}

/* @brief dump spdiftx controller register */
static void spdiftx_dump_register(struct device *dev)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);

     LOG_WRN("** spdiftx contoller regster **");
     LOG_WRN("          BASE: %08x", (uint32_t)spdiftx_base);
     LOG_WRN("   SPDIFTX_CTL: %08x", spdiftx_base->ctl);
     LOG_WRN("      FIFO_CTL: %08x", spdiftx_base->fifo_ctl);
     LOG_WRN("      FIFO_STA: %08x", spdiftx_base->fifo_sta);
     LOG_WRN("     FIFO_DATA: %08x", spdiftx_base->fifo_data);
     LOG_WRN("   SPDIFTX_CSH: %08x", spdiftx_base->csh);
     LOG_WRN("   SPDIFTX_CSL: %08x", spdiftx_base->csl);
     LOG_WRN("   SPDIFTX_CSH: %08x", spdiftx_base->csh);
     LOG_WRN("SPDIFTX_HW_TRI: %08x", spdiftx_base->hw_trig);
     LOG_WRN(" AUDIOPLL0_CTL: %08x", sys_read32(AUDIO_PLL0_CTL));
    //  LOG_WRN(" AUDIOPLL1_CTL: %08x", sys_read32(AUDIO_PLL1_CTL));
     LOG_WRN(" CMU_DEVCLKEN2: %08x", sys_read32(CMU_DEVCLKEN2));
     LOG_WRN("  CMU_I2SG0CLK: %08x", sys_read32(CMU_I2SG0CLK));
     LOG_WRN("  CMU_I2SG1CLK: %08x", sys_read32(CMU_I2SG1CLK));
     LOG_WRN("  CMU_I2SG2CLK: %08x", sys_read32(CMU_I2SG2CLK));
     LOG_WRN("  CMU_I2SG3CLK: %08x", sys_read32(CMU_I2SG3CLK));
    //  LOG_WRN("  CMU_I2SG4CLK: %08x", sys_read32(CMU_I2SG4CLK));
     LOG_WRN("   CMU_SPDIFTX: %08x", sys_read32(CMU_SPDIFTXCLK));

}

/* @brief SPDIFTX sample rate config */
static int spdiftx_sample_rate_set(struct device *dev, u16_t sr_khz,
                                        a_spdiftx_clksrc_e clksrc, bool direct_set)
{

    int ret;
    uint8_t clk_div, main_clk_div,dac_other_div, series, pll_index;
    uint32_t reg, reg1;
    phy_i2s_gclk1234_features i2s_gx_features;
    a_i2sclk_id_e id;
    ARG_UNUSED(dev);

    /*seting spdif clk src*/
    reg = sys_read32(CMU_SPDIFTXCLK);
    reg &= ~CMU_SPDIFTXCLK_SPDTXCLKSR_MASK;
    reg |= CMU_SPDIFTXCLK_SPDTXCLKSR(clksrc);
    sys_write32(reg, CMU_SPDIFTXCLK);
    LOG_ERR("direct_set:%d\n", direct_set);
    if (direct_set)
        goto out;

    /* Get audio PLL setting */
    if (CLK_SRCTX_SPDTX_MCLK == clksrc)
        ret = audio_get_pll_setting_spdiftx(sr_khz, &clk_div, &main_clk_div, &series);

    else if (CLK_SRCTX_DAC_256FS == clksrc)
    {
        ret = audio_get_pll_setting_dac_fifo0(sr_khz, &clk_div,
                &dac_other_div,  &dac_other_div,  &dac_other_div, &series);
    }
    else
        ret = audio_get_pll_setting_i2s(sr_khz, MCLK_512FS, &clk_div, &series);

    if (ret) {
        LOG_ERR("get pll setting error:%d", ret);
        return ret;
    }

    /* Check the pll usage and then config */
    ret = audio_pll_check_config(series, &pll_index);
    if (ret) {
        LOG_ERR("check pll config error:%d", ret);
        return ret;
    }

    if (CLK_SRCTX_SPDTX_MCLK == clksrc) {
        reg1 = sys_read32(CMU_SPDIFTXCLK) & ~(CMU_SPDIFTXCLK_SPDTXCLKDIV_MASK |
                CMU_SPDIFTXCLK_SPDTXMCLKDIV_MASK);
        /* Select pll0 or pll1 */
        if (pll_index & 0x1)
            reg1 |= CMU_SPDIFTXCLK_SPDTXMCLKSRC;
        else
            reg1 &= ~CMU_SPDIFTXCLK_SPDTXMCLKSRC;
        reg1 |=  (CMU_SPDIFTXCLK_SPDTXCLKDIV(clk_div) | (CMU_SPDIFTXCLK_SPDTXMCLKDIV(main_clk_div)));
        reg1 |= CMU_SPDIFTXCLK_SPDIFTXFIFOCLKEN;
        sys_write32(reg1, CMU_SPDIFTXCLK);
    } else if (CLK_SRCTX_DAC_256FS == clksrc) {
        reg1 = sys_read32(CMU_DACCLK) & ~0x7FFF;//reset falcon fifo0 clk_config

        /*enable dac audio*/

        reg1 |= CMU_DACCLK_DACSDMCLKEN ;
        /* Select audio_clk_div*/
        reg1 |= (pll_index & 0x1) << CMU_DACCLK_DACCLKSRC;
        /* set clk */
        reg1 &= ~CMU_DACCLK_DACCLKDIV_MASK;
        reg1 &= ~(1 << CMU_DACCLK_DACFIRCLKDIV);
        reg1 |=  CMU_DACCLK_DACCLKDIV(clk_div);
        sys_write32(reg1, CMU_DACCLK);
    } else  {
        i2s_gx_features.v.i2sgx_clk_src = pll_index;
        i2s_gx_features.v.gx_clk_div = clk_div;
        id = clksrc-CLK_SRCTX_I2SG0_MCLK;
        i2sgx_clk_cfg(i2s_gx_features , id, true);
    }

out:

    return 0;
}

/* @brief Get the sample rate from the SPDIFTX config */
static int spdiftx_sample_rate_get(struct device *dev)
{
    struct phy_spdiftx_drv_data *data = dev->data;
    return data->sr;
}

/* @brief Set the SPDIFTX channel status */
static void phy_spdiftx_channel_status_set(struct device *dev, audio_spdif_ch_status_t *status)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);

    if (status) {
        spdiftx_base->csl = status->csl;
        spdiftx_base->csh = (uint32_t)status->csh;
    } else {
        spdiftx_base->csl = TEST_SPDTX_CSL;
        spdiftx_base->csh = TEST_SPDTX_CSH;
    }
}

/* @brief Get the SPDIFTX channel status */
static void phy_spdiftx_channel_status_get(struct device *dev, audio_spdif_ch_status_t *status)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);

    if (status) {
        status->csl = spdiftx_base->csl;
        status->csh = (uint16_t)spdiftx_base->csh;
    }
}

static int __spdiftx_external_trigger_src(struct device *dev, uint8_t trigger_src)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);

    if (trigger_src > SRC_TWS1_IRQ1) {
        LOG_ERR("Invalid spdiftx trigger source %d", trigger_src);
        return -EINVAL;
    }
    spdiftx_base->hw_trig &= ~HW_TRIG_SPDIFTX_INT_TO_I2STX_MASK;
    spdiftx_base->hw_trig &= ~HW_TRIG_SPDIFTX_TRIGGER_SRC_SEL_MASK;
    spdiftx_base->hw_trig |= HW_TRIG_SPDIFTX_TRIGGER_SRC_SEL(trigger_src);

    LOG_INF("set spdiftx external trigger_src:%d", trigger_src);

    return 0;
}

static int __spdiftx_external_trigger_control(struct device *dev, spdif_ext_trigger_ctl_t *trigger_ctl)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);
    uint32_t reg = spdiftx_base->hw_trig;
    bool valid = false;

    LOG_DBG("extern trigger ctl:0x%x",trigger_ctl->trigger_ctl);

    if (!trigger_ctl) {
        LOG_ERR("Invalid parameter");
        return -EINVAL;
    }

    if (trigger_ctl->t.spdif_trigger_en) {
      /* disable spdiftx_en until external IRQ to trigger enable */
      if (spdiftx_base->ctl & SPDIFTX_CTL_TX_EN) {
        spdiftx_base->ctl &= ~(SPDIFTX_CTL_TX_EN);
      }

      reg |= HW_TRIG_SPDIFTX_INT_TO_TXEN;
      valid = true;
      LOG_INF("enable external trigger spdiftx enable");
    }

    if (trigger_ctl->t.spdif_fifo_drq_trigger_en) {
      /* disable spdiftx_fifo and drq until external IRQ to trigger enable */
      if (spdiftx_base->fifo_ctl & SPDIFTX_FIFOCTL_FIFO_RST) {
        spdiftx_base->fifo_ctl &= ~(SPDIFTX_FIFOCTL_FIFO_RST);
      }
      if (spdiftx_base->fifo_ctl & SPDIFTX_FIFOCTL_FIFO_DEN) {
        spdiftx_base->fifo_ctl &= ~(SPDIFTX_FIFOCTL_FIFO_DEN);
      }

      reg |= HW_TRIG_SPDIFTX_INT_TO_FIFODMA_EN;
      valid = true;
      LOG_INF("enable external trigger spdiftx drq enable");
    }

    if (trigger_ctl->t.spdif_fifo_dspdrq_trigger_en) {
        /* disable spdiftx_fifo and dspdrq until external IRQ to trigger enable */
      if (spdiftx_base->fifo_ctl & SPDIFTX_FIFOCTL_FIFO_RST) {
        spdiftx_base->fifo_ctl &= ~(SPDIFTX_FIFOCTL_FIFO_RST);
      }
      if (spdiftx_base->fifo_ctl & SPDIFTX_FIFOCTL_FIFO_DSPDMA_DEN) {
        spdiftx_base->fifo_ctl &= ~(SPDIFTX_FIFOCTL_FIFO_DSPDMA_DEN);
      }

		  reg |= HW_TRIG_SPDIFTX_INT_TO_FIFODSPDMA_EN;
		  valid = true;
		  LOG_INF("enable external trigger spdiftx dspdrq enable");
    }

    if (valid)
        spdiftx_base->hw_trig = reg;

    return 0;
}

/* @brief  Disable the I2STX FIFO */
static void spdiftx_fifo_disable(struct device *dev)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);
    spdiftx_base->fifo_ctl &= ~SPDIFTX_FIFOCTL_FIFO_RST;
    return;
}

static void spdiftx_fifo_enable(struct device *dev, audio_fifouse_sel_e sel, audio_dma_width_e width, bool this_use)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);
    uint32_t reg = 0;

    reg &= ~(SPDIFTX_FIFOCTL_FIFO_SEL_MASK | SPDIFTX_FIFOCTL_FIFO_IN_SEL_MASK);
    reg |= SPDIFTX_FIFOCTL_FIFO_SEL(this_use);
    reg |= SPDIFTX_FIFOCTL_FIFO_IN_SEL(sel);
    reg &= ~(SPDIFTX_FIFOCTL_FIFO_IEN | SPDIFTX_FIFOCTL_FIFO_DEN |
                SPDIFTX_FIFOCTL_FIFO_DSPDMA_DEN);
    if(FIFO_SEL_CPU == sel)
        reg |= SPDIFTX_FIFOCTL_FIFO_IEN;
    else if (FIFO_SEL_DMA == sel)
    {
        reg |= SPDIFTX_FIFOCTL_FIFO_DEN;
    }
    else if (FIFO_SEL_DSP_DMA == sel)
    {
        reg |= SPDIFTX_FIFOCTL_FIFO_DSPDMA_DEN;
    }

    if(DMA_WIDTH_16BITS == width)
        reg |= SPDIFTX_FIFOCTL_TXFIFO_DMAWIDTH;
    else
        reg &= ~SPDIFTX_FIFOCTL_TXFIFO_DMAWIDTH;
    reg |= SPDIFTX_FIFOCTL_FIFO_RST;
    spdiftx_base->fifo_ctl |= reg;
    return;
}

static void spdiftx_digital_enable(struct device *dev, bool enable)
{
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);
    const struct phy_spdiftx_config_data *cfg = dev->config;
    uint32_t reg = 0;

    if(enable)
    {
        reg &= ~SPDIFTX_CTL_DATA_SRCL_MASK;
        reg |= SPDIFTX_CTL_DATA_SRC(PHY_DEV_FEATURE(data_src));
        reg |= SPDIFTX_CTL_TSAMPLERATE(0X3);
        reg |= SPDIFTX_CTL_TX_EN;
    }
    else
    {
        reg &= ~SPDIFTX_CTL_TX_EN;
    }
    spdiftx_base->ctl = reg;
    return;
}


/* @brief physical spdiftx device enable */
static int phy_spdiftx_enable(struct device *dev, void *param)
{
    const struct phy_spdiftx_config_data *cfg = dev->config;
    struct phy_spdiftx_drv_data *data = dev->data;
    // struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);
    aout_param_t *out_param = (aout_param_t *)param;
    bool is_linkmode = false;
    uint8_t ret;
    uint8_t sr;
    uint32_t reg;
    // struct board_pinmux_info pinmux_info;

    // board_get_spdiftx0_pinmux_info(&pinmux_info);

    if (!out_param) {
        LOG_ERR("Invalid parameters");
        return -EINVAL;
    }

    sr = out_param->sample_rate;
    //seting tx clk_src
    reg = sys_read32(CMU_SPDIFTXCLK);
    reg &= ~CMU_SPDIFTXCLK_SPDTXCLKSR_MASK;
    reg |= CMU_SPDIFTXCLK_SPDTXCLKSR(PHY_DEV_FEATURE(clk_src));
    sys_write32(reg, CMU_SPDIFTXCLK);
    LOG_WRN("reg,%08x, spdiftxclk:%08x,\n", reg, sys_read32(CMU_SPDIFTXCLK));
    // /* Config the spdiftx pin state */
    // acts_pinmux_setup_pins(pinmux_info.pins_config, pinmux_info.pins_num);

    /* spdiftx clock enable */
    acts_clock_peripheral_enable(cfg->clk_id);
    //src isnot CLK_SRCTX_SPDTX_MCLK
    if((PHY_DEV_FEATURE(clk_src)))
        is_linkmode = true;
    data->linkage_mode = is_linkmode;
    data->sr = sr;

    ret = spdiftx_sample_rate_set(dev, sr, PHY_DEV_FEATURE(clk_src), is_linkmode);
    if (ret) {
        LOG_ERR("Failed to set spdiftx sample rate (err=%d)", ret);
        return ret;
    }
    spdiftx_digital_enable(dev, true);

    phy_spdiftx_channel_status_set(dev, out_param->spdiftx_setting->status);
    spdiftx_fifo_enable(dev, out_param->input_to, (out_param->channel_width == CHANNEL_WIDTH_16BITS)
                            ? DMA_WIDTH_16BITS : DMA_WIDTH_32BITS, is_linkmode);

    // if (!is_linkmode){
    //     reg1 |= SPDIFTX_CTL_TX_EN;
    //     spdiftx_base->ctl = reg1;
    // }
    LOG_WRN("spdiftx0: enable is ok fifo se sel:%d", out_param->input_to);
    return 0;
}

static int phy_spdiftx_disable(struct device *dev, void *param)
{
    const struct phy_spdiftx_config_data *cfg = dev->config;
    struct acts_audio_spdiftx *spdiftx_base = get_spdiftx_reg_base(dev);
    // uint8_t i;
    // struct board_pinmux_info pinmux_info;

    // board_get_spdiftx0_pinmux_info(&pinmux_info);

    // /* set the spdiftx pin state to gpio to save power */
    // for (i = 0; i < pinmux_info.pins_num; i++)
    //     acts_pinmux_set(pinmux_info.pins_config[i].pin_num, 0);

    spdiftx_base->ctl &= (~SPDIFTX_CTL_TX_EN);
    spdiftx_digital_enable(dev, false);
    spdiftx_fifo_disable(dev);

    /* spdif tx clock gating disable */
    acts_clock_peripheral_disable(cfg->clk_id);

    return 0;
}

static int phy_spdiftx_ioctl(struct device *dev, uint32_t cmd, void *param)
{
    int ret = 0;
    struct phy_spdiftx_drv_data *data = dev->data;
    const struct phy_spdiftx_config_data *cfg = dev->config;
    switch (cmd) {
    case PHY_CMD_DUMP_REGS:
    {
        spdiftx_dump_register(dev);
        break;
    }
    case AOUT_CMD_GET_SAMPLERATE:
    {
        ret = spdiftx_sample_rate_get(dev);
        if (ret < 0) {
            LOG_ERR("Failed to get SPDIFTX sample rate (err=%d)", ret);
            return ret;
        }
        *(audio_sr_sel_e *)param = (audio_sr_sel_e)ret;
        ret = 0;
        break;
    }
    case AOUT_CMD_SET_SAMPLERATE:
    {
        audio_sr_sel_e val = *(audio_sr_sel_e *)param;
        ret = spdiftx_sample_rate_set(dev, val, PHY_DEV_FEATURE(clk_src), data->linkage_mode ? true: false);
        if (ret) {
            LOG_ERR("Failed to set I2STX sample rate (err=%d)", ret);
            return ret;
        }
        break;
    }
    case AOUT_CMD_SPDIF_SET_CHANNEL_STATUS:
    {
        audio_spdif_ch_status_t *status = (audio_spdif_ch_status_t *)param;
        if (!status) {
            LOG_ERR("Invalid parameters");
            return -EINVAL;
        }
        phy_spdiftx_channel_status_set(dev, status);
        break;
    }
    case AOUT_CMD_SPDIF_GET_CHANNEL_STATUS:
    {
        phy_spdiftx_channel_status_get(dev, (audio_spdif_ch_status_t *)param);
        break;
    }
    case PHY_CMD_GET_AOUT_DMA_INFO:
    {
        struct audio_out_dma_info *info = (struct audio_out_dma_info *)param;
        info->dma_info.dma_chan = cfg->dma_fifo0.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo0.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo0.dma_id;
        break;
    }
  case AOUT_CMD_SET_SPDIFTX_TRIGGER_SRC:
    {
        uint8_t src = *(uint8_t *)param;
        ret = __spdiftx_external_trigger_src(dev, src);
        break;
    }
    case AOUT_CMD_SPDIFTX_TRIGGER_CONTROL:
    {
        spdif_ext_trigger_ctl_t *trigger_ctl = (spdif_ext_trigger_ctl_t *)param;
        ret = __spdiftx_external_trigger_control(dev, trigger_ctl);
        break;
    }
    default:
        LOG_ERR("Unsupport command %d", cmd);
        return -ENOTSUP;
    }

    return ret;
}

const struct phy_audio_driver_api phy_spdiftx_drv_api = {
    .audio_enable = phy_spdiftx_enable,
    .audio_disable = phy_spdiftx_disable,
    .audio_ioctl = phy_spdiftx_ioctl
};

#if DT_NODE_HAS_STATUS(SPDIFTXNODE, okay)
/* dump spdiftx device tree infomation */
static void __spdiftx_dt_dump_info(const struct phy_spdiftx_config_data *cfg)
{
#if (PHY_DEV_SHOW_DT_INFO == 1)
    LOG_INF("**     SPDIFTX BASIC INFO     **");
    LOG_INF("  BASE: %08x", cfg->reg_base);
    LOG_INF("CLK-ID: %08x", cfg->clk_id);
    LOG_INF("RST-ID: %08x", cfg->rst_id);

    LOG_INF("**   SPDIFTX FEATURES   **");
#endif
}

static int phy_spdiftx_init(const struct device *dev)
{
    const struct phy_spdiftx_config_data *cfg = dev->config;
    struct phy_spdiftx_drv_data *data = dev->data;
    int err;
    memset(data, 0, sizeof(struct phy_spdiftx_drv_data));

    __spdiftx_dt_dump_info(cfg);

    /* reset SPDIFTX controller */
    acts_reset_peripheral(cfg->rst_id);
    if (cfg->pcfg == NULL) {
        return -ENODEV;
    }
    err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_DEFAULT);
    if (err < 0) {
        return err;
    }
    printk("SPDIFTX init successfully\n");

    return 0;
}

/* physical spdiftx driver data */
static struct phy_spdiftx_drv_data phy_spdiftx_drv_data0;


/* physical spdiftx config data */
static const struct phy_spdiftx_config_data phy_spdiftx_config_data0 = {
    .reg_base = AUDIO_SPDIFTX_REG_BASE,
    .clk_id = CLOCK_ID_SPDIFTX,
    .rst_id = RESET_ID_SPDIFTX,
    AUDIO_DMA_FIFO_DEF(SPDIFTX, 0),
    PHY_DEV_FEATURE_DEF(data_src) = DATA_SRC,
    PHY_DEV_FEATURE_DEF(clk_src) = CLK_SRC,
    .pcfg = PINCTRL_DT_DEV_CONFIG_GET(SPDIFTXNODE),
};

DEVICE_DT_DEFINE(SPDIFTXNODE, &phy_spdiftx_init, NULL,
        &phy_spdiftx_drv_data0, &phy_spdiftx_config_data0,
        POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &phy_spdiftx_drv_api);
#endif
