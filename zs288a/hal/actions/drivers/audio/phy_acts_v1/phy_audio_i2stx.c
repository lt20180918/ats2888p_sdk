/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio I2STX physical implementation
 */

/*
 * Features
 *    - Support master and slave mode
 *    - Support I2S 2ch format
 *  - I2STX FIFO(32 x 24bits level) and DAC FIFO(8 x 24 bits level)
 *  - Support 3 format: left-justified format, right-justified format, I2S format
 *  - Support 16/20/24 effective data width; BCLK support 32/64fs, and MCLK=4BCLK
 *  - Support sample rate auto detect in slave mode
 *    - Sample rate support 8k/12k/11.025k/16k/22.05k/24k/32k/44.1k/48k/88.2k/96k/192k
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include "../phy_audio_common.h"
#include <drivers/audio/audio_out.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(i2stx, LOG_LEVEL_DBG);

/********************************** I2STX CONFIGURATION **********************************/
#define I2STXNODE(idx)       DT_NODELABEL(i2stx##idx)
#define PROP(idx, prop)      DT_PROP(I2STXNODE(idx), prop)
#define PROP_OR(idx, prop)   DT_PROP_OR(I2STXNODE(idx), prop, 1)
#define PROP_OR_N(idx, prop) DT_PROP_OR(I2STXNODE(idx), prop, 0)
#define HAS_PROP(idx, prop)  DT_NODE_HAS_PROP(I2STXNODE(idx), prop)

#define CLK_ID(idx)   PROP(idx, clock_id)
#define RST_ID(idx)   PROP(idx, reset_id)
#define REG_BASE(idx) DT_REG_ADDR(I2STXNODE(idx))

/**
 * I2STX master or slaver mode selection.
 *   - 0: master
 *   - 1: slaver
 */
#define MODE(idx) PROP(idx, mode)

/* Enable the SRD(sample rate detect) function. */
#define SRD_EN(idx) PROP(idx, srd_en)

/*
 *G0 MCLK SRC
 * 0: G0
 * 1: DAC
 * 2: ext
 */
#define MCLK_SRC(idx) PROP(idx, gxmclk_src)

/*
 *TX CLK SRC
 * 0: G0
 * 1: G1
 * 2: G2
 * 3: G3
 * 4: G4
 */
#define TX_CLK_SRC(idx) PROP(idx, i2sclk_src)

/**
 * I2STX LRCLK process selection.
 *   - 0: 50% duty for I2S
 *   - 1: 1 BCLK for I2S
 *   - 2: 16 BCLK for I2S
 *   - 3: 32 BCLK for I2S
 */
#define CONFIG_AUDIO_I2STX_0_Gx_LRCLK_PROC (0)

/**
 * I2STX transfer format selection.
 *   - 0: left-justified format
 *   - 1: 2 bclk cycle offset (I2S format)
 *   - 2: 2 bclk cycle offset
 *   - 3: right-justified format
 */
#define FORMAT(idx) PROP(idx, format)

/**
 *   i2stx data line
 *   0: line 1
 *   1: line 2
 *   2: line 3
 *   3: line 4
 *   4: line 5
 *   5: line 6
 *   6: line 7
 *   7: line 8
 */
#define LINE(idx) PROP(idx, line)

/**
 * I2STX channel number selection.
 * Only valid for single line
 * Multi line fixation is 2,channel number is invalid
 *   - 1: 1 channels
 *   - 2: 2 channels
 *   - 4: 4 channels
 *   - 8: 8 channels
 * *  -16: 16 channels
 */
#define CHANNEL_NUM(idx) PROP(idx, chanel_number)

/**
 *   I2S RT0 DATA SRC
 *   0: I2STX0 FIFO
 *   1: ASRC0
 *   2: ASRC1
 *   3: ASRC2
 *   4: ASRC3
 */
#define DATA_SRC(idx) PROP(idx, data_src)

/**
 * I2STX BCLK data width.
 *   - 0: 32bits
 *   - 1: 16bits
 */
#define BCLK_WIDTH(idx) PROP(idx, bclk_width)

/**
 * I2STX data output delay selection.
 *   - 0: 2 mclk cycles after the bclk rising edge.
 *   - 1: 3 mclk cycles after the bclk rising edge.
 *   - 2: 4 mclk cycles after the bclk rising edge.
 *   - 3: 5 mclk cycles after the bclk rising edge.
 */
#define DELAY(idx) PROP(idx, delay)

/*
 * i2s loopback test enable
 *  0 : defualt disable
 *  1 : enable
 */
#define LOOPBACK_EN(idx) PROP(idx, loopback_en)

/**
 * I2STX data0 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D0_MAP(idx) PROP_OR(idx, d0_mapping)
/**
 * I2STX data1 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D1_MAP(idx) PROP_OR(idx, d1_mapping)
/**
 * I2STX data2 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D2_MAP(idx) PROP_OR(idx, d2_mapping)
/**
 * I2STX data3 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D3_MAP(idx) PROP_OR(idx, d3_mapping)
/*
 * I2STX data4 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D4_MAP(idx) PROP_OR(idx, d4_mapping)
/*
 * I2STX data5 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D5_MAP(idx) PROP_OR(idx, d5_mapping)
/*
 * I2STX data6 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D6_MAP(idx) PROP_OR(idx, d6_mapping)
/*
 * I2STX data7 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D7_MAP(idx) PROP_OR(idx, d7_mapping)

/*
 * I2STX CLK ALWAYS OPNE.
 *   - 0: disable
 *   - 1: enable
 *    default is 0
 */
#define ALWAYS_OPEN(idx) PROP_OR_N(idx, always_open)

/*
 * I2STX_CTL
 */
#define I2STX01234_CTL_SENDDSP_INTEN    BIT(31)
#define I2STX01234_CTL_SENDCPU_INTEN    BIT(30)
#define I2STX012345_CTL_DLINE_SHIFT     27
#define I2STX012345_CTL_DLINE_MASK      (0x7 << I2STX012345_CTL_DLINE_SHIFT)
#define I2STX012345_CTL_DLINE(x)        (x << I2STX012345_CTL_DLINE_SHIFT)
#define I2STX012345_CTL_SLOT_SHIFT      24
#define I2STX012345_CTL_SLOT_MASK       (0x7 << I2STX012345_CTL_SLOT_SHIFT)
#define I2STX012345_CTL_SLOT(x)         (x << I2STX012345_CTL_SLOT_SHIFT)
#define I2ST01234_CTL_TXD_DELAY_SHIFT   (21)
/* tx data output delay 0: 2 mclk after bclk rising edge; 1: 3 mclk; 2: 4 mclk; 3" 5 mclk */
#define I2ST01234_CTL_TXD_DELAY_MASK    (0x3 << I2ST01234_CTL_TXD_DELAY_SHIFT)
#define I2ST01234_CTL_TXD_DELAY(x)      ((x) << I2ST01234_CTL_TXD_DELAY_SHIFT)
#define I2ST012345_CTL_TDMTX_SYNC       BIT(18)
#define I2STX01234_CTL_DSOURCE_SHIFT    15
#define I2STX01234_CTL_DSOURCE_MASK     (0x7 << I2STX01234_CTL_DSOURCE_SHIFT)
#define I2STX01234_CTL_DSOURCE(x)       (x << I2STX01234_CTL_DSOURCE_SHIFT)
#define I2STX01234_CTL_MUTSOURCE_SHIFT  12
#define I2STX01234_CTL_MUTSOURCE_MASK   (0x7 << I2STX01234_CTL_MUTSOURCE_SHIFT)
#define I2STX01234_CTL_MUTSOURCE(x)     (x << I2STX01234_CTL_MUTSOURCE_SHIFT)
#define I2STX012345_CTL_ORDER           BIT(9)
#define I2STX012345_CTL_MODE            BIT(8)
#define I2STX01234_CTL_TXWIDTH_SHIFT    (4) /* effective data width */
#define I2STX01234_CTL_TXWIDTH_MASK     (0x3 << I2STX01234_CTL_TXWIDTH_SHIFT)
#define I2STX01234_CTL_TXWIDTH(x)       ((x) << I2STX01234_CTL_TXWIDTH_SHIFT)
#define I2STX01234_CTL_TXBCLKSET        BIT(3) /* bits of BCLK with LRCLK */
#define I2STX01234_CTL_TXMODELSEL_SHIFT (1)    /* I2S transfer format select */
#define I2STX01234_CTL_TXMODELSEL_MASK  (0x3 << I2STX01234_CTL_TXMODELSEL_SHIFT)
#define I2STX01234_CTL_TXMODELSEL(x)    ((x) << I2STX01234_CTL_TXMODELSEL_SHIFT)

/*
 * I2STX_FIFOCTL
 */
#define I2STX01234_FIFOCTL_FIFO_RQ_LEVEL_SHIFT (12) /* I2STX IRQ DRQ LEVEL select */
#define I2STX01234_FIFOCTL_FIFO_RQ_LEVEL_MASK  (0x1F << I2STX01234_FIFOCTL_FIFO_RQ_LEVEL_SHIFT)
#define I2STX01234_FIFOCTL_FIFO_RQ_LEVEL(x)    ((x) << I2STX01234_FIFOCTL_FIFO_RQ_LEVEL_SHIFT)
#define I2STX01234_FIFOCTL_TX_ER_IE            BIT(11)
#define I2ST01234_FIFOCTL_TXFIFO_DMAWIDTH      BIT(7) /* dma transfer width */
#define I2STX01234_FIFOCTL_FIFO_IN_SEL_SHIFT   (4)    /* I2STX FIFO input select */
#define I2STX01234_FIFOCTL_FIFO_IN_SEL_MASK    (0x7 << I2STX01234_FIFOCTL_FIFO_IN_SEL_SHIFT)
#define I2STX01234_FIFOCTL_FIFO_IN_SEL(x)      ((x) << I2STX01234_FIFOCTL_FIFO_IN_SEL_SHIFT)
#define I2STX01234_FIFOCTL_FIFO_DSPDMA_DEN     BIT(3) /* I2STX FIFO dspdma drq enable */
#define I2ST01234_FIFOCTL_FIFO_IEN             BIT(2) /* I2STX FIFO irq enable */
#define I2ST01234_FIFOCTL_FIFO_DEN             BIT(1) /* I2STX FIFO drq enable */
#define I2ST01234_FIFOCTL_FIFO_RST             BIT(0) /* I2STX FIFO reset */

/*
 * I2STX_FIFOSTAT
 */
#define I2ST01234_FIFOSTA_FIFO_ER   BIT(9) /* FIFO error */
#define I2ST01234_FIFOSTA_TFFU      BIT(8) /* fifo full flag */
#define I2ST01234_FIFOSTA_IP        BIT(7) /* LEVEL irq pending bit */
#define I2ST01234_FIFOSTA_STA_SHIFT (0)    /* fifo status */
#define I2ST01234_FIFOSTA_STA_MASK  (0x7F << I2ST01234_FIFOSTA_STA_SHIFT)

/*
 * I2STX_DAT
 */
#define I2ST0_DAT_DAT_SHIFT (0) /* I2STX FIFO is 24bits x 32 levels */
#define I2ST0_DAT_DAT_MASK  (0xFFFFFFFF << I2ST0_DAT_DAT_SHIFT)

/*
 * I2STX_FIFO_CNT
 */
#define I2ST01234_FIFO_CNT_IP BIT(18) /* I2STX FIFO counter overflow irq pending */
#define I2ST01234_FIFO_CNT_IE BIT(17) /* I2STX FIFO counter overflow irq enable */
#define I2ST01234_FIFO_CNT_EN BIT(16) /* I2STX FIFO counter enable */

#define I2ST01234_FIFO_CNT_CNT_SHIFT (0) /* I2STX FIFO counter */
#define I2ST01234_FIFO_CNT_CNT_MASK  (0xFFFF << I2ST01234_FIFO_CNT_CNT_SHIFT)

/*
 * HW_TRIG_I2STX01234
 */
#define HW_TRIG_I2STX01234_INT_TO_TXEN           BIT(6)
#define HW_TRIG_I2STX01234_INT_TO_FIFODMA_EN     BIT(5)
#define HW_TRIG_I2STX01234_INT_TO_FIFO_DSPDMA_EN BIT(4)
#define HW_TRIG_I2STX01234_CTL_INT_TO_I2STX_MASK (0x7 << 4)
#define HW_TRIG_I2STX01234_TRIGGER_SRC_SEL_MASK  (0xF << 0)
#define HW_TRIG_I2STX01234_TRIGGER_SRC_SEL(x)    ((x) << 0)

/******************************
 * i2STX FEATURES CONGIURATION
 */

/* The sensitivity of the SRD */
#define I2STX_SRD_TH_DEFAULT (7)

#define I2STX_BCLK_DIV_DEFAULT (0) /* MCLK = 4BCLK */

#define I2STX_FIFO_LEVEL (32)

#define I2STX_SRD_CONFIG_TIMEOUT_US (500000)

#define I2STX_FIFO_MAX_VOL_LEVEL     (0xF)
#define I2STX_FIFO_VOL_LEVEL_DEFAULT (0x3) /* 0db */

/*
 * @struct acts_audio_i2stx0
 * @brief I2STX controller hardware register
 */
struct acts_audio_i2stx {
    volatile uint32_t tx_ctl;   /* I2STX control */
    volatile uint32_t fifoctl;  /* I2STX FIFO control */
    volatile uint32_t fifostat; /* I2STX FIFO state */
    volatile uint32_t dat;      /* I2STX FIFO data */
    volatile uint32_t fifocnt;  /* I2STX out FIFO counter */
    volatile uint32_t hw_trig_i2stx;
};

#ifdef CONFIG_CFG_DRV
/**
 * struct phy_i2stx_external_config
 * @brief The I2STX external configuration which generated by configuration tool.
 */
struct phy_i2stx_external_config {
    CFG_Type_I2S_Select_GPIO I2STX_Select_GPIO; /* I2STX PINs setting */
};
#endif

/*
 * struct phy_i2stx_drv_data
 * @brief The software related data that used by physical i2stx driver.
 */
struct phy_i2stx_drv_data {
    a_i2s_gx_mclk_clksrc_e mclksrc;
    // uint8_t mclksrc; /* MCLK clock source selection refer to #a_i2stx_mclk_clksrc_e */
    uint32_t fifo_cnt; /* I2STX FIFO hardware counter max value is 0xFFFF */
    int (*srd_callback)(void *cb_data, uint32_t cmd, void *param);
    void *cb_data;
    uint8_t srd_wl;   /* The width length detected by SRD */
    uint8_t fifo_use; /* Record the used FIFO */
#ifdef CONFIG_CFG_DRV
    struct phy_i2stx_external_config external_config; /* I2STX external configuration */
#endif
    uint8_t link_with_dac: 1;   /* The flag of linkage with dac */
    uint8_t channel_opened: 1;  /* flag of channel opened */
    uint8_t audio_pll_index: 1; /* The index of audio pll */
    phy_i2s_gclk1234_features g_clk_features;
};

/**
 * union phy_i2stx_features
 * @brief The infomation from DTS to control the I2STX features to enable or nor.
 */
typedef union {
    uint64_t raw;
    struct {
        uint64_t tx_srd_en: 1;  /* SRD function enable or not */
        uint64_t mode: 1;       /* master mode or slaver mode; 0: master 1: slaver */
        uint64_t mclk_src: 2;   // only G0 mclk = dac_clk|i2sg0_clk|ext
        uint64_t tx_clk_src: 3; // TXclk_srx =G0|1|2|3|4,txsd
        uint64_t tx_format: 2;  //
        uint64_t data_line: 3;  /* data line select */
        uint64_t slot_mode: 1;  /* 0:normal 1:dsp mode*/
        uint64_t
            channel_num: 5; /*channel_num=1-16,slot_num=2,only data_line =0,slot_num= 0|1|2|3|4*/
        uint64_t data_src: 7;
        uint64_t bclk_width: 1;  /* bclk width */
        uint64_t txd_delay: 2;   /* I2STX data delay */
        uint64_t always_open: 1; /* BCLK/LRCLK always existed */
        uint64_t loopback_en: 1;
        uint64_t d0_map: 1; /* d0 pin mapping */
        uint64_t d1_map: 1; /* d1 pin mapping */
        uint64_t d2_map: 1; /* d2 pin mapping */
        uint64_t d3_map: 1; /* d3 pin mapping */
        uint64_t d4_map: 1; /* d4 pin mapping */
        uint64_t d5_map: 1; /* d5 pin mapping */
        uint64_t d6_map: 1; /* d6 pin mapping */
        uint64_t d7_map: 1; /* d7 pin mapping */
    } v;
} phy_i2stx_features;

/**
 * struct phy_i2stx_config_data
 * @brief The hardware related data that used by physical i2stx driver.
 */
struct phy_i2stx_config_data {
    uint32_t reg_base;     /* I2STX controller register base address */
    a_i2stx_id_e i2stx_id; /* I2STX  id */
    uint8_t clk_id;        /* I2STX devclk id */
    // uint8_t srd_clk_id; /* I2S SRD clock id */
    uint8_t rst_id;                /* I2STX reset id */
    struct audio_dma_dt dma_fifo0; /* DMA resource for SPDIFRX */
    // void (*irq_config)(a_i2stx_id_e tx_id); /* IRQ configuration function */
    // void (*srd_irq_config)(a_i2stx_id_e tx_id); /* IRQ configuration function */
    phy_i2stx_features features; /* I2STX features */
    const struct pinctrl_dev_config *pcfg;
};

/* @brief  Get the I2STX controller base address */
static inline struct acts_audio_i2stx *get_i2stx_reg_base(struct device *dev)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    return (struct acts_audio_i2stx *)cfg->reg_base;
}

/* @brief Dump the I2STX relative registers */
static void i2stx_dump_register(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);

    LOG_WRN("** i2stx contoller regster **");
    LOG_WRN("          BASE: %08x", (uint32_t)i2stx_reg);
    LOG_WRN("     I2STX_CTL: %08x", i2stx_reg->tx_ctl);
    LOG_WRN(" I2STX_FIFOCTL: %08x", i2stx_reg->fifoctl);
    LOG_WRN(" I2STX_FIFOSTA: %08x", i2stx_reg->fifostat);
    LOG_WRN("     I2STX_DAT: %08x", i2stx_reg->dat);
    LOG_WRN(" I2STX_FIFOCNT: %08x", i2stx_reg->fifocnt);
    LOG_WRN("     I2STX_HW: %08x", i2stx_reg->hw_trig_i2stx);
    LOG_WRN(" AUDIOPLL0_CTL: %08x", sys_read32(AUDIO_PLL0_CTL));
    LOG_WRN("     RMU_MRCR2: %08x", sys_read32(RMU_MRCR2));
    LOG_WRN(" CMU_DEVCLKEN2: %08x", sys_read32(CMU_DEVCLKEN2));
    LOG_WRN("  CMU_I2SG0CLK: %08x", sys_read32(CMU_I2SG0CLK));
    LOG_WRN("  CMU_I2SG1CLK: %08x", sys_read32(CMU_I2SG1CLK));
    LOG_WRN("  CMU_I2SG2CLK: %08x", sys_read32(CMU_I2SG2CLK));
    LOG_WRN("  CMU_I2SG3CLK: %08x", sys_read32(CMU_I2SG3CLK));
    LOG_WRN("   CMU_I2STCLK: %08x", sys_read32(CMU_I2STXCLK));
    LOG_WRN("I2SEN_REG_BASE: %08x", sys_read32(AUDIO_I2SEN_REG_BASE));
    LOG_WRN("I2SRD0_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE));
    LOG_WRN("I2SRD1_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x80));
    LOG_WRN("I2SRD2_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x100));
    LOG_WRN("I2SRD3_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x180));
    LOG_WRN("I2SRD4_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x200));
    LOG_WRN("  GPIO6       : %08x", sys_read32(GPIO_REG_BASE + 0x18));
    LOG_WRN("  GPIO7       : %08x", sys_read32(GPIO_REG_BASE + 0x1c));
    LOG_WRN("  GPIO8       : %08x", sys_read32(GPIO_REG_BASE + 0x20));
    LOG_WRN("  GPIO9       : %08x", sys_read32(GPIO_REG_BASE + 0x24));
}

/* @brief I2STX sample rate config */
static int i2stx_sample_rate_set(struct device *dev, uint16_t sr_khz,
                                 a_i2s_gx_mclk_clksrc_e mclk_src, bool direct_set)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    struct phy_i2stx_drv_data *data = dev->data;
    int ret;
    uint8_t clk_div, series, pll_index;
    uint8_t div, fir_div, fir2x_div, cic_div;
    uint32_t reg = 0;
    uint32_t lrclk_div = 0;
    a_mclk_type_e mclk;
    pll_index = 0; // PLL only pll0
    switch (cfg->i2stx_id) {
    case I2STX_ID_0:
        sys_write32(sys_read32(CMU_I2STXCLK) | CMU_I2STXCLK_I2STX0FIFOCLKEN |
                        CMU_I2STXCLK_I2STX0CLKSRC(PHY_DEV_FEATURE(tx_clk_src)),
                    CMU_I2STXCLK);
        break;
    case I2STX_ID_1:
        sys_write32(sys_read32(CMU_I2STXCLK) | CMU_I2STXCLK_I2STX1FIFOCLKEN |
                        CMU_I2STXCLK_I2STX1CLKSRC(PHY_DEV_FEATURE(tx_clk_src)),
                    CMU_I2STXCLK);
        break;
    case I2STX_ID_2:
        sys_write32(sys_read32(CMU_I2STXCLK) | CMU_I2STXCLK_I2STX2FIFOCLKEN |
                        CMU_I2STXCLK_I2STX2CLKSRC(PHY_DEV_FEATURE(tx_clk_src)),
                    CMU_I2STXCLK);
        break;
    case I2STX_ID_3:
        sys_write32(sys_read32(CMU_I2STXCLK) | CMU_I2STXCLK_I2STX3FIFOCLKEN |
                        CMU_I2STXCLK_I2STX3CLKSRC(PHY_DEV_FEATURE(tx_clk_src)),
                    CMU_I2STXCLK);
        break;
    case I2STX_ID_4:
        sys_write32(sys_read32(CMU_I2STXCLK) | CMU_I2STXCLK_I2STX4FIFOCLKEN |
                        CMU_I2STXCLK_I2STX4CLKSRC(PHY_DEV_FEATURE(tx_clk_src)),
                    CMU_I2STXCLK);
        break;
    default:
        break;
    }

    // i2stx_clk_src(mclk_src, cfg->i2stx_id);
    // cfg i2s gx0|1|2|3|4 mclk from ex
    if (PHY_DEV_FEATURE(mode)) {
        data->g_clk_features.v.b_lr_clk_src = 1; // GX_B_LRCLK FROM EX_mclk
        i2sgx_clk_cfg(data->g_clk_features, PHY_DEV_FEATURE(tx_clk_src), true);
        return 0;
    }
    /* I2S master mode to enable MCLK output to PAD */
    data->g_clk_features.v.i2sclk_pad = 1;
    switch (I2STX_BCLK_DIV_DEFAULT) {
    case 0:
        if (!PHY_DEV_FEATURE(bclk_width)) {
            mclk = PHY_DEV_FEATURE(channel_num) * 32 * 4;
        } else {
            mclk = PHY_DEV_FEATURE(channel_num) * 16 * 4;
        }
        break;
    case 1:
        if (!PHY_DEV_FEATURE(bclk_width)) {
            mclk = PHY_DEV_FEATURE(channel_num) * 32 * 6;
        } else {
            mclk = PHY_DEV_FEATURE(channel_num) * 16 * 6;
        }
        break;
    case 2:
        if (!PHY_DEV_FEATURE(bclk_width)) {
            mclk = PHY_DEV_FEATURE(channel_num) * 32 * 8;
        } else {
            mclk = PHY_DEV_FEATURE(channel_num) * 16 * 8;
        }
        break;
    case 3:
        if (!PHY_DEV_FEATURE(bclk_width)) {
            mclk = PHY_DEV_FEATURE(channel_num) * 32 * 12;
        } else {
            mclk = PHY_DEV_FEATURE(channel_num) * 16 * 12;
        }
        break;
    default:
        if (!PHY_DEV_FEATURE(bclk_width)) {
            mclk = PHY_DEV_FEATURE(channel_num) * 32 * 4;
        } else {
            mclk = PHY_DEV_FEATURE(channel_num) * 16 * 4;
        }
        break;
    }

    if (CLK_SRC_I2SGX_EXT != mclk_src) {
        /* BCLK = FS x channel number x channel bit width */
        if (!PHY_DEV_FEATURE(bclk_width)) {
            lrclk_div = PHY_DEV_FEATURE(channel_num) * 32;
        } else {
            lrclk_div = PHY_DEV_FEATURE(channel_num) * 16;
        }

        /* LRCLK divisor 0:32; 1:64; 2: 128; 3:256 */
        if (16 == lrclk_div) {
            lrclk_div = 0;
        } else if (32 == lrclk_div) {
            lrclk_div = 1;
        } else if (64 == lrclk_div) {
            lrclk_div = 2;
        } else if (128 == lrclk_div) {
            lrclk_div = 3;
        } else if (256 == lrclk_div) {
            lrclk_div = 4;
        } else if (512 == lrclk_div) {
            lrclk_div = 5;
        } else {
            printk("invalid lrclk divisor:%d", lrclk_div);
            return -EINVAL;
        }
    }

    if (CLK_SRC_DAC_256FS == mclk_src) {
        /* Get audio dac PLL setting  */
        ret =
            audio_get_pll_setting_dac_fifo0(sr_khz, &div, &fir_div, &fir2x_div, &cic_div, &series);
        if (ret) {
            // LOG_DBG("get pll setting error:%d", ret);
            return ret;
        }

        /* Check the pll usage and then config */
        ret = audio_pll_check_config(series, &pll_index);
        if (ret) {
            // LOG_DBG("check pll config error:%d", ret);
            return ret;
        }
        data->audio_pll_index = pll_index;
        reg = sys_read32(CMU_DACCLK) & ~0x7FFF; // reset falcon fifo0 clk_config

        /*enable dac audio*/
        reg |= (CMU_DACCLK_DACSDMCLKEN | CMU_DACCLK_DACCICFIRCLKEN | CMU_DACCLK_DACFIFO0CLKEN);

        /* Select audio_clk_div*/
        // reg |= (pll_index & 0x1) << CMU_DACCLK_DACCLKSRC;
        /* set clk */
        reg &= ~CMU_DACCLK_DACFIR2XCLKDIV_MASK;
        reg &= ~CMU_DACCLK_DACCLKDIV_MASK;
        reg &= ~(1 << CMU_DACCLK_DACFIRCLKDIV);
        reg &= ~(1 << CMU_DACCLK_DACCICCLKDIV);
        reg |= (CMU_DACCLK_DACCLKDIV(div) | (fir_div << CMU_DACCLK_DACFIRCLKDIV) |
                CMU_DACCLK_DACFIR2XCLKDIV(fir2x_div) | (cic_div << CMU_DACCLK_DACCICCLKDIV));
        sys_write32(reg, CMU_DACCLK);
    }

    if (CLK_SRC_I2SGX == mclk_src) {
        /* Get audio PLL setting  */
        ret = audio_get_pll_setting_i2s(sr_khz, mclk, &clk_div, &series);
        if (ret) {
            // LOG_DBG("get pll setting error:%d", ret);
            return ret;
        }

        ret = audio_pll_check_config(series, &pll_index);
        if (ret) {
            // LOG_DBG("check pll config error:%d", ret);
            return ret;
        }
    }
    // cfg_gx0|1|2|3|4 b-clock lr-clock
    data->g_clk_features.v.i2sgx_clk_src = pll_index;
    data->g_clk_features.v.gx_clk_div = clk_div;
    data->g_clk_features.v.mclk_src = mclk_src;
    data->g_clk_features.v.b_lr_clk_src = 0; // GX_B_LRCLK FROM EX_GXMCK
    data->g_clk_features.v.bclk_div = I2STX_BCLK_DIV_DEFAULT;
    data->g_clk_features.v.lr_div = lrclk_div;
    data->g_clk_features.v.lrclk_proc = CONFIG_AUDIO_I2STX_0_Gx_LRCLK_PROC;
    i2sgx_clk_cfg(data->g_clk_features, PHY_DEV_FEATURE(tx_clk_src), true);

    return 0;
}

/* @brief Get the sample rate from the I2STX config */
static int i2stx_sample_rate_get(struct device *dev)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    uint8_t clk_div, pll_index, mclk_src;
    uint8_t div, fir_div, fir2x_div, cic_div;
    uint32_t reg;
    int ret = -1;
    a_mclk_type_e mclk;
    pll_index = 0;
    if (!PHY_DEV_FEATURE(bclk_width)) {
        mclk = MCLK_256FS;
    } else {
        mclk = MCLK_128FS;
    }

    reg = sys_read32(CMU_I2SG0CLK + 0x4 * PHY_DEV_FEATURE(tx_clk_src));
    if (PHY_DEV_FEATURE(tx_clk_src) == I2SCLK_ID_0) {
        mclk_src = (reg & CMU_I2SGXCLK_MCLKSRC_MASK) >> CMU_I2SGXCLK_MCLKSRC_SHIFT;
    } else {
        mclk_src = CLK_SRC_I2SGX;
    }
    if (CLK_SRC_DAC_256FS == mclk_src) {
        reg = sys_read32(CMU_DACCLK);
        div = (reg & CMU_DACCLK_DACCLKDIV_MASK);
        fir_div = (reg & (1 << CMU_DACCLK_DACFIRCLKDIV) >> CMU_DACCLK_DACFIRCLKDIV);
        fir2x_div = (reg & CMU_DACCLK_DACFIR2XCLKDIV_MASK) >> CMU_DACCLK_DACFIR2XCLKDIV_SHIFT;
        cic_div = (reg & (1 << CMU_DACCLK_DACCICCLKDIV) >> CMU_DACCLK_DACCICCLKDIV);
        ret = audio_get_pll_sample_rate_dac_fifo0(div, fir_div, fir2x_div, cic_div, 0);
    } else if (CLK_SRC_I2SGX == mclk_src) {
        reg = sys_read32(CMU_I2SG0CLK + 0x4 * PHY_DEV_FEATURE(tx_clk_src));
        clk_div = reg & 0xF;
        ret = audio_get_pll_sample_rate_i2s(mclk, clk_div, pll_index);
    } else if (CLK_SRC_I2SGX_EXT == mclk_src) {
        printk("I2STX is using the external clock");
        ret = -ENOENT;
    }

    return ret;
}

/* @brief  Disable the I2STX FIFO */
static void i2stx_fifo_disable(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    const struct phy_i2stx_config_data *cfg = dev->config;
    uint32_t reg;
    uint8_t i2s_id;
    i2s_id = cfg->i2stx_id;
    reg = sys_read32(AUDIO_I2SEN_REG_BASE);
    reg &= ~I2S_EN_ID(i2s_id);
    sys_write32(reg, AUDIO_I2SEN_REG_BASE);
    if (PHY_DEV_FEATURE(loopback_en)) {
        reg = sys_read32(AUDIO_I2SEN_REG_BASE);
        reg &= ~I2S_EN_ID((i2s_id + 0x10));
        sys_write32(reg, AUDIO_I2SEN_REG_BASE);
    }

    i2stx_reg->fifoctl = 0;
}

/* @brief Check the I2STX FIFO is working or not */
static bool is_i2stx_fifo_working(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    return !!(i2stx_reg->fifoctl & I2ST01234_FIFOCTL_FIFO_RST);
}

/* @brief Check the I2STX FIFO is error */
static bool check_i2stx_fifo_error(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);

    if (i2stx_reg->fifostat & I2ST01234_FIFOSTA_FIFO_ER) {
        i2stx_reg->fifostat |= I2ST01234_FIFOSTA_FIFO_ER;
        return true;
    }

    return false;
}

/* @brief Get the I2STX FIFO status which indicates how many samples not filled */
static uint32_t i2stx_fifo_status(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    return (i2stx_reg->fifostat & I2ST01234_FIFOSTA_STA_MASK) >> I2ST01234_FIFOSTA_STA_SHIFT;
}

/* @brief Get the AUDIO_PLL APS used by i2stx */
static int i2stx_get_pll_aps(struct device *dev, audio_aps_mode_e mode)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    uint32_t reg;
    uint8_t pll_index;

    ARG_UNUSED(dev);

    reg = sys_read32(CMU_I2SG0CLK + 0x4 * PHY_DEV_FEATURE(tx_clk_src));
    pll_index = (reg & CMU_I2SGXCLK_G0CLKSRC) >> 4;

    return audio_pll_get_aps((a_pll_type_e)pll_index, mode);
}

/* @brief Set the AUDIO_PLL APS used by i2stx */
static int i2stx_set_pll_aps(struct device *dev, audio_aps_mode_e mode, audio_aps_level_e level)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    uint32_t reg;
    uint8_t pll_index;

    ARG_UNUSED(dev);

    reg = sys_read32(CMU_I2SG0CLK + 0x4 * PHY_DEV_FEATURE(tx_clk_src));
    pll_index = (reg & CMU_I2SGXCLK_G0CLKSRC) >> 4;

    return audio_pll_set_aps((a_pll_type_e)pll_index, mode, level);
}

static int __i2stx_external_trigger_src(struct device *dev, uint8_t trigger_src)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);

    if (trigger_src > SRC_TWS1_IRQ1) {
        LOG_ERR("Invalid i2s trigger source %d", trigger_src);
        return -EINVAL;
    }
    i2stx_reg->hw_trig_i2stx &= ~HW_TRIG_I2STX01234_CTL_INT_TO_I2STX_MASK;
    i2stx_reg->hw_trig_i2stx &= ~HW_TRIG_I2STX01234_TRIGGER_SRC_SEL_MASK;
    i2stx_reg->hw_trig_i2stx |= HW_TRIG_I2STX01234_TRIGGER_SRC_SEL(trigger_src);

    LOG_INF("set i2stx external trigger_src:%d", trigger_src);

    return 0;
}

static int __i2stx_external_trigger_control(struct device *dev, i2s_ext_trigger_ctl_t *trigger_ctl)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    const struct phy_i2stx_config_data *cfg = dev->config;
    uint32_t reg = i2stx_reg->hw_trig_i2stx;
    bool valid = false;

    LOG_DBG("extern trigger ctl:0x%x", trigger_ctl->trigger_ctl);

    if (!trigger_ctl) {
        LOG_ERR("Invalid parameter");
        return -EINVAL;
    }

    if (trigger_ctl->t.i2s_trigger_en) {
        /* disable i2stx_en until external IRQ to trigger enable */
        i2s_en_disable(cfg->i2stx_id, I2S_TX_DIRECT);

        reg |= HW_TRIG_I2STX01234_INT_TO_TXEN;
        valid = true;
        LOG_INF("enable external trigger i2stx enable");
    }

    if (trigger_ctl->t.i2s_fifo_drq_trigger_en) {
        /* disable i2stx_fifo and drq until external IRQ to trigger enable */
        if (i2stx_reg->fifoctl & I2ST01234_FIFOCTL_FIFO_RST) {
            i2stx_reg->fifoctl &= ~(I2ST01234_FIFOCTL_FIFO_RST);
        }
        if (i2stx_reg->fifoctl & I2ST01234_FIFOCTL_FIFO_DEN) {
            i2stx_reg->fifoctl &= ~(I2ST01234_FIFOCTL_FIFO_DEN);
        }

        reg |= HW_TRIG_I2STX01234_INT_TO_FIFODMA_EN;
        valid = true;
        LOG_INF("enable external trigger i2stx drq enable");
    }

    if (trigger_ctl->t.i2s_fifo_dspdrq_trigger_en) {
        /* disable i2stx_fifo and dspdrq until external IRQ to trigger enable */
        if (i2stx_reg->fifoctl & I2ST01234_FIFOCTL_FIFO_RST) {
            i2stx_reg->fifoctl &= ~(I2ST01234_FIFOCTL_FIFO_RST);
        }
        if (i2stx_reg->fifoctl & I2STX01234_FIFOCTL_FIFO_DSPDMA_DEN) {
            i2stx_reg->fifoctl &= ~(I2STX01234_FIFOCTL_FIFO_DSPDMA_DEN);
        }

        reg |= HW_TRIG_I2STX01234_INT_TO_FIFO_DSPDMA_EN;
        valid = true;
        LOG_INF("enable external trigger i2stx dspdrq enable");
    }

    if (valid) {
        i2stx_reg->hw_trig_i2stx = reg;
    }

    return 0;
}

/* @brief  Enable the I2STX FIFO */
static void i2stx_fifo_enable(struct device *dev, audio_fifouse_sel_e sel, audio_dma_width_e width,
                              bool this_use)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    uint32_t reg = 0;

    printk("I2STX sel:%d width:%d this_use:%d", sel, width, this_use);

    /* If the I2STX FIFO is used by SPDIFTX, the FIFO_SEL shall set to DAC FIFO source, otherwise
     * will get no dma IRQ */
    // if (!this_use)
    //     reg = I2ST0_FIFOCTL_FIFO_SEL; /* 0: I2STX FIFO; 1: DAC FIFO */

    /* set I2STX FIFO default volume*/
    // reg &= ~I2ST0_FIFOCTL_FIFO0_VOL_MASK;
    // reg |= I2ST0_FIFOCTL_FIFO0_VOL(I2STX_FIFO_VOL_LEVEL_DEFAULT);

    if (DMA_WIDTH_16BITS == width) {
        reg |= I2ST01234_FIFOCTL_TXFIFO_DMAWIDTH;
    }

    if (FIFO_SEL_CPU == sel) {
        reg |= (I2ST01234_FIFOCTL_FIFO_IEN | I2STX01234_FIFOCTL_FIFO_IN_SEL(0));
    } else if (FIFO_SEL_DMA == sel) {
        reg |= (I2ST01234_FIFOCTL_FIFO_DEN | I2STX01234_FIFOCTL_FIFO_IN_SEL(1));
    } else if (FIFO_SEL_DSP == sel) {
        reg |= I2STX01234_FIFOCTL_FIFO_IN_SEL(3);
    } else if (FIFO_SEL_DSP_DMA == sel) {
        reg |= I2STX01234_FIFOCTL_FIFO_DSPDMA_DEN | I2STX01234_FIFOCTL_FIFO_IN_SEL(4);
    } else {
        printk("invalid fifo sel %d", sel);
    }
    reg |= I2ST01234_FIFOCTL_FIFO_RST;
    // reg |= I2STX01234_FIFOCTL_FIFO_RQ_LEVEL(0x7);//drq level
    i2stx_reg->fifoctl |= reg;
}

/* @brief  Enable the I2STX FIFO counter function */
static void i2stx_fifocount_enable(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    uint32_t reg = 0;

    reg = I2ST01234_FIFO_CNT_EN;

    reg |= I2ST01234_FIFO_CNT_IE;

    reg |= I2ST01234_FIFO_CNT_IP;

    i2stx_reg->fifocnt = reg;
    printk("I2STX sample counter enable");
}

/* @brief  Disable the I2STX FIFO counter function */
static void i2stx_fifocount_disable(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    i2stx_reg->fifocnt &= ~(I2ST01234_FIFO_CNT_EN | I2ST01234_FIFO_CNT_IE);
}

/* @brief  Reset the I2STX FIFO counter function and by default to enable IRQ */
static void i2stx_fifocount_reset(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    i2stx_reg->fifocnt &= ~(I2ST01234_FIFO_CNT_EN | I2ST01234_FIFO_CNT_IE);

    i2stx_reg->fifocnt |= I2ST01234_FIFO_CNT_EN;

    i2stx_reg->fifocnt |= I2ST01234_FIFO_CNT_IE;
}

/* @brief  Enable the I2STX FIFO counter function */
static uint32_t i2stx_read_fifocount(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    return i2stx_reg->fifocnt & I2ST01234_FIFO_CNT_CNT_MASK;
}

/* @brief set the I2STX FIFO volume */
static int i2stx_fifo_volume_set(struct device *dev, uint8_t vol)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    uint32_t reg = i2stx_reg->fifoctl;

    /**
     * FIFO VOLUME LEVEL <=> db
     *   - 0: 3db
     *  - 1: 2db
     *  - 2: 1db
     *  ... ...
     *  - 0xe: -11db
     *  - 0xf: -12db
     */
    if (vol > I2STX_FIFO_MAX_VOL_LEVEL) {
        vol = I2STX_FIFO_MAX_VOL_LEVEL;
    }

    // reg &= ~I2ST0_FIFOCTL_FIFO0_VOL_MASK;
    // reg |= I2ST0_FIFOCTL_FIFO0_VOL(vol);

    i2stx_reg->fifoctl = reg;

    return 0;
}

/* @brief get the I2STX FIFO volume */
static int i2stx_fifo_volume_get(struct device *dev)
{
    // struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    // uint32_t reg = i2stx_reg->fifoctl;
    // int val;

    // val = (reg & I2ST0_FIFOCTL_FIFO0_VOL_MASK) >> I2ST0_FIFOCTL_FIFO0_VOL_SHIFT;

    return 0;
}

/* @brief  I2STX digital function control enable */
static void i2stx_digital_enable(struct device *dev, audio_ch_width_e width, bool en, bool link_dac)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    uint32_t reg_map = 0;
    reg_map = sys_read32(AUDIO_I2STXMAP0_REG_BASE);
    if (cfg->i2stx_id != I2STX_ID_5) {
        uint32_t reg = i2stx_reg->tx_ctl & ~(0x3E);
        uint8_t tx_width, fmt = PHY_DEV_FEATURE(tx_format);

        /* By default TXD = 2MCLK */
        reg |= I2ST01234_CTL_TXD_DELAY(PHY_DEV_FEATURE(txd_delay));
        reg &= ~(I2STX01234_CTL_DSOURCE_MASK);
        reg |= I2STX01234_CTL_DSOURCE(PHY_DEV_FEATURE(data_src));
        if (CHANNEL_WIDTH_16BITS == width) {
            tx_width = 0;
        } else if (CHANNEL_WIDTH_20BITS == width) {
            tx_width = 1;
        } else if (CHANNEL_WIDTH_24BITS == width) {
            tx_width = 2;
        } else {
            tx_width = 3;
        }
#ifdef ORDER_LSB
        reg |= I2STX012345_CTL_ORDER;
#endif
        reg |= (I2STX01234_CTL_TXMODELSEL(fmt) | I2STX01234_CTL_TXWIDTH(tx_width));
        if (PHY_DEV_FEATURE(bclk_width)) {
            reg |= I2STX01234_CTL_TXBCLKSET;
        }
        if (PHY_DEV_FEATURE(tx_format) == 1) { // i2s格式:1，other:0
            reg |= I2ST012345_CTL_TDMTX_SYNC;
        } else {
            reg &= ~I2ST012345_CTL_TDMTX_SYNC;
        }
        reg |= I2STX012345_CTL_DLINE(PHY_DEV_FEATURE(data_line));

        if (!PHY_DEV_FEATURE(data_line)) // 1线是可以设置slot_num,否则固定为0x1,即每根线上2通道
        {
            if (PHY_DEV_FEATURE(channel_num) == 1) {
                reg |= I2STX012345_CTL_SLOT(0x0);
            } else if (PHY_DEV_FEATURE(channel_num) == 2) {
                reg |= I2STX012345_CTL_SLOT(0x1);
            } else if (PHY_DEV_FEATURE(channel_num) == 4) {
                reg |= I2STX012345_CTL_SLOT(0x2);
            } else if (PHY_DEV_FEATURE(channel_num) == 8) {
                reg |= I2STX012345_CTL_SLOT(0x3);
            } else {
                reg |= I2STX012345_CTL_SLOT(0x4);
            }
        } else {
            reg |= I2STX012345_CTL_SLOT(0x1);
        }

        i2stx_reg->tx_ctl = reg;
    } else {
        printk("I2STX_ID_5 user default config\n");
    }
    if (cfg->i2stx_id == I2STX_ID_0) {
        if ((PHY_DEV_FEATURE(d0_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 0));
        }
        if ((PHY_DEV_FEATURE(d1_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 1));
        }
        if ((PHY_DEV_FEATURE(d2_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 2));
        }
        if ((PHY_DEV_FEATURE(d3_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 3));
        }
        if ((PHY_DEV_FEATURE(d4_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 4));
        }
        if ((PHY_DEV_FEATURE(d5_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 5));
        }
        if ((PHY_DEV_FEATURE(d6_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 6));
        }
        if ((PHY_DEV_FEATURE(d7_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(0, 7));
        }
    } else {
        if ((PHY_DEV_FEATURE(d0_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 0));
        }
        if ((PHY_DEV_FEATURE(d1_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 1));
        }
        if ((PHY_DEV_FEATURE(d2_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 2));
        }
        if ((PHY_DEV_FEATURE(d3_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 3));
        }
        if ((PHY_DEV_FEATURE(d4_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 4));
        }
        if ((PHY_DEV_FEATURE(d5_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 5));
        }
        if ((PHY_DEV_FEATURE(d6_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 6));
        }
        if ((PHY_DEV_FEATURE(d7_map) == 0)) {
            reg_map &= ~(I2STX_MPE_ID(1, 7));
        }
    }
    LOG_WRN("AUDIO_I2STXMAP0_REG_DATA:0x%x", reg_map);
    sys_write32(reg_map, AUDIO_I2STXMAP0_REG_BASE);
    /* I2S TX enable */
    if (en) {
        if (!link_dac) {
            i2s_en(cfg->i2stx_id, I2S_TX_DIRECT);
            // sys_write32(sys_read32(I2S_EN) | (1 << cfg->i2stx_id), I2S_EN);
            // i2stx_reg->tx_ctl |= I2ST0_CTL_TXEN;
        }
        if (PHY_DEV_FEATURE(loopback_en)) {
            i2s_en(cfg->i2stx_id, I2S_LOOP_DIRECT);
        }
    }
}

/* @brief  I2STX digital function control disable */
static void i2stx_digital_disable(struct device *dev)
{
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    const struct phy_i2stx_config_data *cfg = dev->config;
    if (cfg->i2stx_id != I2STX_ID_5) {
        i2stx_reg->tx_ctl = 0;
    }
    return;
}

static int phy_i2stx_prepare_enable(struct device *dev, aout_param_t *out_param)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    struct phy_i2stx_drv_data *data = dev->data;
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    if ((!out_param) || (!out_param->i2stx_setting) || (!out_param->sample_rate)) {
        printk("Invalid parameters");
        return -EINVAL;
    }

    if ((!(out_param->channel_type & AUDIO_CHANNEL_I2STX)) &&
        (!(out_param->channel_type & AUDIO_CHANNEL_I2STX1)) &&
        (!(out_param->channel_type & AUDIO_CHANNEL_I2STX2)) &&
        (!(out_param->channel_type & AUDIO_CHANNEL_I2STX3)) &&
        (!(out_param->channel_type & AUDIO_CHANNEL_I2STX4)) &&
        (!(out_param->channel_type & AUDIO_CHANNEL_I2STX5))) {
        printk("Invalid channel type %d", out_param->channel_type);
        return -EINVAL;
    }

    if ((PHY_DEV_FEATURE(channel_num) != 1) && (PHY_DEV_FEATURE(channel_num) != 2) &&
        (PHY_DEV_FEATURE(channel_num) != 4) && (PHY_DEV_FEATURE(channel_num) != 8) &&
        (PHY_DEV_FEATURE(channel_num) != 16)) {
        printk("Invalid channel num %d", PHY_DEV_FEATURE(channel_num));
        return -EINVAL;
    }

    // #ifndef CONFIG_CFG_DRV
    //     {
    //         struct board_pinmux_info pinmux_info;
    //         board_get_i2stx0_pinmux_info(&pinmux_info);
    //         /* Config the i2stx pin state */
    //         acts_pinmux_setup_pins(pinmux_info.pins_config, pinmux_info.pins_num);
    //     }
    // #endif

    acts_clock_peripheral_enable(cfg->clk_id);

    if (PHY_DEV_FEATURE(tx_srd_en)) {
        // acts_clock_peripheral_enable(cfg->srd_clk_id);
        // SDCLK 保存和TX clk一样
        data->g_clk_features.v.srd_clk_en = 1;  // 使能在GX控制器里，传递给gx_feature
        data->g_clk_features.v.srd_clk_src = 0; // 使用默认的HOSC,从模式下才有效
        i2stx_reg->tx_ctl |=
            I2STX01234_CTL_MUTSOURCE(PHY_DEV_FEATURE(tx_clk_src)); // tx012345源选择保持和i2s同源
    }

    return 0;
}

/* @brief physical I2STX device enable */
static int phy_i2stx_enable(struct device *dev, void *param)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    aout_param_t *out_param = (aout_param_t *)param;
    i2stx_setting_t *i2stx_setting = out_param->i2stx_setting;
    struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
    int ret;
    int err;
    phy_srd_channel_t srd_config = {0};
    struct phy_i2stx_drv_data *data = dev->data;
    bool link_dac = false;

    ret = phy_i2stx_prepare_enable(dev, out_param);
    if (ret) {
        printk("Failed to prepare enable i2stx err=%d", ret);
        return ret;
    }
    err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_DEFAULT);
    if (err < 0) {
        return err;
    }
    if ((out_param->outfifo_type == AOUT_FIFO_DAC0) ||
        (out_param->outfifo_type == AOUT_FIFO1_DAC0) ||
        (out_param->outfifo_type == AOUT_FIFO_DAC1)) {
        if (I2STX_ID_1 == cfg->i2stx_id) {
            link_dac = true;
            data->link_with_dac = 1;
        } else {
            printk("i2stx0 can't suppord fifo user dac\n");
        }
    }
    data->mclksrc = PHY_DEV_FEATURE(mclk_src);

    /* I2STX sample rate set */
    if (i2stx_sample_rate_set(dev, out_param->sample_rate, data->mclksrc,
                              link_dac ? true : false)) {
        printk("Failed to config sample rate %d", out_param->sample_rate);
        return -ESRCH;
    }
    i2stx_digital_enable(dev, out_param->channel_width, true, link_dac);
    /* Linkage with DAC will force the I2STX use the DAC FIFO */
    if (!link_dac) {
        if (is_i2stx_fifo_working(dev)) {
            printk("I2STX FIFO now is using ...");
            return -EACCES;
        }

        i2stx_fifo_enable(dev, out_param->input_to,
                          (out_param->channel_width == CHANNEL_WIDTH_16BITS) ? DMA_WIDTH_16BITS
                                                                             : DMA_WIDTH_32BITS,
                          true);
        switch (cfg->i2stx_id) {
        case I2STX_ID_1:
            data->fifo_use = AOUT_FIFO_I2STX1;
            break;
        case I2STX_ID_2:
            data->fifo_use = AOUT_FIFO_I2STX2;
            break;
        case I2STX_ID_3:
            data->fifo_use = AOUT_FIFO_I2STX3;
            break;
        case I2STX_ID_4:
            data->fifo_use = AOUT_FIFO_I2STX4;
            break;
        default:
            data->fifo_use = AOUT_FIFO_I2STX0;
            break;
        }
    }

    if (PHY_DEV_FEATURE(tx_srd_en)) {
        if ((!link_dac) && (PHY_DEV_FEATURE(mode))) {
            printk("I2STX SRD enable\n");
            srd_config.srd_callback = i2stx_setting->srd_callback;
            srd_config.cb_data = i2stx_setting->cb_data;
            i2sgx_srd_init(&srd_config, PHY_DEV_FEATURE(tx_clk_src), true,
                           SRD_USER_TYPE_I2STX0 + cfg->i2stx_id);
        }
    }

    if (AOUT_FIFO_DAC0 != data->fifo_use) {
        /* Clear FIFO ERROR */
        if (i2stx_reg->fifostat & I2ST01234_FIFOSTA_FIFO_ER) {
            i2stx_reg->fifostat |= I2ST01234_FIFOSTA_FIFO_ER;
        }
    }

    /* set flag of channel opened */
    data->channel_opened = 1;
    printk("phy_i2stx:%d enable is ok\n", cfg->i2stx_id);
    // i2stx_dump_register(dev);
    return 0;
}

/* @brief physical I2STX device disable */
static int phy_i2stx_disable(struct device *dev, void *param)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    struct phy_i2stx_drv_data *data = dev->data;
    phy_srd_channel_t srd_config = {0};
    int err;
    if (data->fifo_use != AOUT_FIFO_DAC0) {
        i2stx_fifo_disable(dev);
    }
    i2stx_digital_disable(dev);
    acts_clock_peripheral_disable(cfg->clk_id);
    acts_reset_peripheral(cfg->rst_id);
    /* Don't disable I2STX until the user call iotcl #PHY_CMD_I2STX_DISABLE_DEVICE */
    if (!PHY_DEV_FEATURE(always_open) && !PHY_DEV_FEATURE(mode)) {
        i2sgx_clk_cfg(data->g_clk_features, cfg->features.v.tx_clk_src, false);
    }

    i2sgx_srd_init(&srd_config, PHY_DEV_FEATURE(tx_clk_src), true, SRD_USER_TYPE_CLOSE);
    if (!PHY_DEV_FEATURE(bclk_width)) {
        data->srd_wl = SRDSTA_WL_64RATE;
    } else {
        data->srd_wl = SRDSTA_WL_32RATE;
    }

    data->fifo_use = AUDIO_FIFO_INVALID_TYPE;
    data->fifo_cnt = 0;
    data->link_with_dac = 0;
    data->channel_opened = 0;
    if (!PHY_DEV_FEATURE(always_open) && !PHY_DEV_FEATURE(mode)) {
        audio_pll_unset(data->audio_pll_index);
        err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_SLEEP);
        if (err < 0) {
            return err;
        }
    }
    printk("phy_i2stx:%d disable is ok", cfg->i2stx_id);
    return 0;
}

static int phy_i2stx_ioctl(struct device *dev, uint32_t cmd, void *param)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    struct phy_i2stx_drv_data *data = dev->data;
    int ret = 0;

    switch (cmd) {
    case PHY_CMD_DUMP_REGS: {
        i2stx_dump_register(dev);
        break;
    }
    case AOUT_CMD_GET_SAMPLERATE: {
        ret = i2stx_sample_rate_get(dev);
        if (ret < 0) {
            printk("Failed to get I2STX sample rate err=%d", ret);
            return ret;
        }
        *(audio_sr_sel_e *)param = (audio_sr_sel_e)ret;
        ret = 0;
        break;
    }
    case AOUT_CMD_SET_SAMPLERATE: {
        audio_sr_sel_e val = *(audio_sr_sel_e *)param;
        ret = i2stx_sample_rate_set(dev, val, data->mclksrc, data->link_with_dac ? true : false);
        if (ret) {
            printk("Failed to set I2STX sample rate err=%d", ret);
            return ret;
        }
        break;
    }
    case AOUT_CMD_GET_SAMPLE_CNT: {
        uint32_t val;
        val = i2stx_read_fifocount(dev);
        *(uint32_t *)param = val + data->fifo_cnt;
        // LOG_DBG("I2STX FIFO counter: %d", *(uint32_t *)param);
        break;
    }
    case AOUT_CMD_RESET_SAMPLE_CNT: {
        data->fifo_cnt = 0;
        i2stx_fifocount_reset(dev);
        break;
    }
    case AOUT_CMD_ENABLE_SAMPLE_CNT: {
        i2stx_fifocount_enable(dev);
        break;
    }
    case AOUT_CMD_DISABLE_SAMPLE_CNT: {
        i2stx_fifocount_disable(dev);
        break;
    }
    case AOUT_CMD_GET_CHANNEL_STATUS: {
        uint8_t status = 0;
        if (check_i2stx_fifo_error(dev)) {
            status = AUDIO_CHANNEL_STATUS_ERROR;
            // LOG_DBG("I2STX FIFO ERROR");
        }

        if (i2stx_fifo_status(dev) < (I2STX_FIFO_LEVEL - 1)) {
            status |= AUDIO_CHANNEL_STATUS_BUSY;
        }

        *(uint8_t *)param = status;
        break;
    }
    case AOUT_CMD_GET_FIFO_LEN: {
        *(uint32_t *)param = I2STX_FIFO_LEVEL;
        break;
    }
    case AOUT_CMD_GET_FIFO_AVAILABLE_LEN: {
        *(uint32_t *)param = i2stx_fifo_status(dev);
        break;
    }
    case AOUT_CMD_GET_APS: {
        audio_aps_mode_e mode = *(audio_aps_mode_e *)param;
        ret = i2stx_get_pll_aps(dev, mode);
        if (ret < 0) {
            printk("Failed to get audio pll APS err=%d", ret);
            return ret;
        }
        *(audio_aps_level_e *)param = (audio_aps_level_e)ret;
        ret = 0;
        break;
    }
    case AOUT_CMD_SET_APS: {
        aps_seting_param aps_param = *(aps_seting_param *)param;
        audio_aps_mode_e mode = aps_param.aps_mode;
        audio_aps_level_e level = aps_param.aps_level;
        ret = i2stx_set_pll_aps(dev, mode, level);
        if (ret) {
            printk("Failed to set audio pll APS err=%d", ret);
            return ret;
        }
        printk("set new aps level %d", level);
        break;
    }
    case AOUT_CMD_SET_I2STX_TRIGGER_SRC: {
        uint8_t src = *(uint8_t *)param;
        ret = __i2stx_external_trigger_src(dev, src);
        break;
    }
    case AOUT_CMD_I2STX_TRIGGER_CONTROL: {
        i2s_ext_trigger_ctl_t *trigger_ctl = (i2s_ext_trigger_ctl_t *)param;
        ret = __i2stx_external_trigger_control(dev, trigger_ctl);
        break;
    }
    case PHY_CMD_FIFO_GET: {
        aout_param_t *out_param = (aout_param_t *)param;
        if (!out_param) {
            return -EINVAL;
        }

        /* enable i2stx clock */
        acts_clock_peripheral_enable(cfg->clk_id);

        if (is_i2stx_fifo_working(dev)) {
            printk("I2STX FIFO is using");
            return -EBUSY;
        }

        /* SPDIFTX use I2STX FIFO shall set FIFO_SET to 1 */
        // i2stx_reg->fifoctl |= I2ST0_FIFOCTL_FIFO_SEL;

        i2stx_fifo_enable(dev, FIFO_SEL_DMA,
                          (out_param->channel_width == CHANNEL_WIDTH_16BITS) ? DMA_WIDTH_16BITS
                                                                             : DMA_WIDTH_32BITS,
                          false);
        break;
    }
    case PHY_CMD_FIFO_PUT: {
        if (is_i2stx_fifo_working(dev)) {
            i2stx_fifo_disable(dev);
        }
        data->fifo_cnt = 0;
        break;
    }
    case PHY_CMD_I2STX_IS_OPENED: {
        *(uint8_t *)param = data->channel_opened;
        break;
    }
    case PHY_CMD_I2STX_DISABLE_DEVICE: {
        i2stx_digital_disable(dev);
        acts_clock_peripheral_disable(cfg->clk_id);
        break;
    }
    case PHY_CMD_I2STX_CLK_SET: {
        uint8_t sr = *(uint8_t *)param;
        // struct board_pinmux_info pinmux_info;
        acts_clock_peripheral_enable(cfg->clk_id);
        // board_get_i2stx0_pinmux_info(&pinmux_info);
        // acts_pinmux_setup_pins(pinmux_info.pins_config, pinmux_info.pins_num);

        ret = i2stx_sample_rate_set(dev, sr, CLK_SRC_I2SGX, false);
        break;
    }
    case PHY_CMD_GET_AOUT_DMA_INFO: {
        struct audio_out_dma_info *info = (struct audio_out_dma_info *)param;
        info->dma_info.dma_chan = cfg->dma_fifo0.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo0.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo0.dma_id;
        break;
    }
    case PHY_CMD_I2STX_IS_MCLK_128FS: {
        if (PHY_DEV_FEATURE(bclk_width)) {
            *(uint8_t *)param = 1;
        } else {
            *(uint8_t *)param = 0;
        }
        break;
    }
    case PHY_CMD_DAC_FIFO_VOLUME_SET: {
        uint8_t volume = *(uint8_t *)param;
        ret = i2stx_fifo_volume_set(dev, volume);
        break;
    }
    case PHY_CMD_DAC_FIFO_VOLUME_GET: {
        ret = i2stx_fifo_volume_get(dev);
        if (ret < 0) {
            printk("Get I2STX FIFO volume error=%d", ret);
            return ret;
        }
        *(uint8_t *)param = ret;
        ret = 0;
        break;
    }
    case AOUT_CMD_GET_APLL_TYPE: {
        *(uint32_t *)param = data->audio_pll_index;
        break;
    }
    default:
        printk("Unsupport command %d", cmd);
        return -ENOTSUP;
    }

    return ret;
}

const struct phy_audio_driver_api phy_i2stx_drv_api = {
    .audio_enable = phy_i2stx_enable,
    .audio_disable = phy_i2stx_disable,
    .audio_ioctl = phy_i2stx_ioctl,
};

/* dump i2stx device tree infomation */
static void __i2stx_dt_dump_info(const struct phy_i2stx_config_data *cfg)
{
#if (PHY_DEV_SHOW_DT_INFO == 1)
    printk("**     I2STX BASIC INFO     **");
    printk("     BASE: %08x", cfg->reg_base);
    printk("   CLK-ID: %08x", cfg->clk_id);
    printk("   RST-ID: %08x", cfg->rst_id);
    printk("DMA0-NAME: %s", cfg->dma_fifo0.dma_dev_name);
    printk("  DMA0-ID: %08x", cfg->dma_fifo0.dma_id);
    printk("  DMA0-CH: %08x", cfg->dma_fifo0.dma_chan);

    printk("**   I2STX FEATURES   **");
    printk("     mode: %d", PHY_DEV_FEATURE(mode));
    printk("        tx_srd_en: %d", PHY_DEV_FEATURE(tx_srd_en));
    printk("  tx_clk_src: %d", PHY_DEV_FEATURE(tx_clk_src));
    printk("     tx_format: %d", PHY_DEV_FEATURE(tx_format));
    printk("data_line: %d", PHY_DEV_FEATURE(data_line));
    printk("  channel_num: %d", PHY_DEV_FEATURE(channel_num));
    printk("data_src: %d", PHY_DEV_FEATURE(data_src));
    printk(" bclk_width: %d", PHY_DEV_FEATURE(bclk_width));
    printk("   txd_delay: %d", PHY_DEV_FEATURE(txd_delay));
    printk("   loopback_en: %d", PHY_DEV_FEATURE(loopback_en));
#endif
}

// #if DT_NODE_HAS_STATUS(I2STX0NODE, okay)
// static void phy_i2stx_isr(const void *arg)
// {
//     struct device *dev = (struct device *)arg;
//     struct acts_audio_i2stx *i2stx_reg = get_i2stx_reg_base(dev);
//     struct phy_i2stx_drv_data *data = dev->data;

//     if (i2stx_reg->fifocnt & I2ST01234_FIFO_CNT_IP) {
//         data->fifo_cnt += (AOUT_FIFO_CNT_MAX + 1);
//         /* Here we need to wait 100us for the synchronization of audio clock fields */
//         k_busy_wait(100);
//         i2stx_reg->fifocnt |= I2ST01234_FIFO_CNT_IP;
//     }
//     return;
// }
// #endif

#ifdef CONFIG_CFG_DRV
/* @brief initialize I2STX external configuration */
static int phy_i2stx_config_init(const struct device *dev)
{
    struct phy_i2stx_drv_data *data = dev->data;
    struct acts_pin_config i2stx_pins_state[4] = {0};
    int ret;

    ret = cfg_get_by_key(ITEM_AUDIO_I2STX_SELECT_GPIO, &data->external_config.I2STX_Select_GPIO,
                         sizeof(data->external_config.I2STX_Select_GPIO));
    if (ret) {
        printk("** I2STX PINMUX **");
        printk("I2S_MCLK:%d", data->external_config.I2STX_Select_GPIO.I2S_MCLK);
        printk("I2S_LRCLK:%d", data->external_config.I2STX_Select_GPIO.I2S_LRCLK);
        printk("I2S_BCLK:%d", data->external_config.I2STX_Select_GPIO.I2S_BCLK);
        printk("I2S_DOUT:%d", data->external_config.I2STX_Select_GPIO.I2S_DOUT);
    }

    if ((data->external_config.I2STX_Select_GPIO.I2S_MCLK != GPIO_NONE) &&
        (data->external_config.I2STX_Select_GPIO.I2S_LRCLK != GPIO_NONE) &&
        (data->external_config.I2STX_Select_GPIO.I2S_BCLK != GPIO_NONE) &&
        (data->external_config.I2STX_Select_GPIO.I2S_DOUT != GPIO_NONE)) {
        i2stx_pins_state[0].pin_num = data->external_config.I2STX_Select_GPIO.I2S_MCLK;
        i2stx_pins_state[0].mode = 12;
        i2stx_pins_state[1].pin_num = data->external_config.I2STX_Select_GPIO.I2S_LRCLK;
        i2stx_pins_state[1].mode = 12;
        i2stx_pins_state[2].pin_num = data->external_config.I2STX_Select_GPIO.I2S_BCLK;
        i2stx_pins_state[2].mode = 12;
        i2stx_pins_state[3].pin_num = data->external_config.I2STX_Select_GPIO.I2S_DOUT;
        i2stx_pins_state[3].mode = 12;
        acts_pinmux_setup_pins(i2stx_pins_state, ARRAY_SIZE(i2stx_pins_state));
    }

    return 0;
}
#endif

// #if DT_NODE_HAS_STATUS(I2STX0NODE, okay)
// static void phy_i2stx_irq_config();
// bool irq_config = true;
// #endif

static int phy_i2stx_init(const struct device *dev)
{
    const struct phy_i2stx_config_data *cfg = dev->config;
    struct phy_i2stx_drv_data *data = dev->data;
    /* clear driver data */
    memset(data, 0, sizeof(struct phy_i2stx_drv_data));

    __i2stx_dt_dump_info(cfg);

#ifdef CONFIG_CFG_DRV
    phy_i2stx_config_init(dev);
#endif

    /* reset I2STX controller */
    acts_reset_peripheral(cfg->rst_id);
    // #if DT_NODE_HAS_STATUS(I2STX0NODE, okay)
    //   if (irq_config == true){
    //       irq_config = false;
    //       phy_i2stx_irq_config();
    //   }
    // #endif
    data->fifo_use = AUDIO_FIFO_INVALID_TYPE;
    printk("I2STX:%X,init successfully\n", cfg->i2stx_id);

    return 0;
}

/* physical i2stx config data */
#define PHY_I2STX_DEFINE(idx)                                                                      \
    static const struct phy_i2stx_config_data phy_i2stx_config_data##idx = {                       \
        .reg_base = REG_BASE(idx),                                                                 \
        .i2stx_id = idx,                                                                           \
        .clk_id = CLK_ID(idx),                                                                     \
        .rst_id = RST_ID(idx),                                                                     \
        .pcfg = PINCTRL_DT_DEV_CONFIG_GET(I2STXNODE(idx)),                                         \
        AUDIO_DMA_ID_DEF(I2STX, idx),                                                              \
        PHY_DEV_FEATURE_DEF(mode) = MODE(idx),                                                     \
        PHY_DEV_FEATURE_DEF(tx_srd_en) = SRD_EN(idx),                                              \
        PHY_DEV_FEATURE_DEF(mclk_src) = MCLK_SRC(idx),                                             \
        PHY_DEV_FEATURE_DEF(tx_clk_src) = TX_CLK_SRC(idx),                                         \
        PHY_DEV_FEATURE_DEF(tx_format) = FORMAT(idx),                                              \
        PHY_DEV_FEATURE_DEF(data_line) = LINE(idx),                                                \
        PHY_DEV_FEATURE_DEF(channel_num) = CHANNEL_NUM(idx),                                       \
        PHY_DEV_FEATURE_DEF(data_src) = DATA_SRC(idx),                                             \
        PHY_DEV_FEATURE_DEF(bclk_width) = BCLK_WIDTH(idx),                                         \
        PHY_DEV_FEATURE_DEF(txd_delay) = DELAY(idx),                                               \
        PHY_DEV_FEATURE_DEF(loopback_en) = LOOPBACK_EN(idx),                                       \
        PHY_DEV_FEATURE_DEF(d0_map) = D0_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d1_map) = D1_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d2_map) = D2_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d3_map) = D3_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d4_map) = D4_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d5_map) = D5_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d6_map) = D6_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(d7_map) = D7_MAP(idx),                                                 \
        PHY_DEV_FEATURE_DEF(always_open) = ALWAYS_OPEN(idx),                                       \
    };

/* i2stx acts device init */
#define I2STX_ACTS_DEVICE_INIT(idx)                                                                \
    PINCTRL_DT_DEFINE(I2STXNODE(idx));                                                             \
    PHY_I2STX_DEFINE(idx);                                                                         \
    static struct phy_i2stx_drv_data phy_i2stx_drv_data##idx;                                      \
    DEVICE_DT_DEFINE(I2STXNODE(idx), &phy_i2stx_init, NULL, &phy_i2stx_drv_data##idx,              \
                     &phy_i2stx_config_data##idx, POST_KERNEL,                                     \
                     CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &phy_i2stx_drv_api);

#if DT_NODE_HAS_STATUS(I2STX0NODE, okay)
I2STX_ACTS_DEVICE_INIT(0)
#endif
#if DT_NODE_HAS_STATUS(I2STX1NODE, okay)
I2STX_ACTS_DEVICE_INIT(1)
#endif
/*
 * @brief Enable I2STX IRQ
 * @note I2STX IRQ source as shown below:
 *  - I2STX FIFO Half Empty IRQ
 *  - I2STX FIFO CNT IRQ
 */
// #if DT_NODE_HAS_STATUS(I2STX0NODE, okay)
// static void phy_i2stx_irq_config()
// {

//     IRQ_CONNECT(IRQ_ID_I2S, CONFIG_AUDIO_I2STX_0_IRQ_PRI,
//             phy_i2stx_isr,DEVICE_DT_GET(I2STX0NODE), 0);

//     irq_enable(IRQ_ID_I2S);
//     return;
// }
// #endif
