/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Audio I2SRX physical implementation
 */

/*
 * Features
 *    - Support master and slave mode
 *    - Support I2S 2ch format
 *  - I2SRXFIFO(32 x 24bits level)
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
#include <drivers/audio/audio_in.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(i2srx, CONFIG_LOG_DEFAULT_LEVEL);

/********************************** I2SRX CONFIGURATION **********************************/
#define I2SRXNODE(idx)       DT_NODELABEL(i2srx##idx)
#define PROP(idx, prop)      DT_PROP(I2SRXNODE(idx), prop)
#define PROP_OR(idx, prop)   DT_PROP_OR(I2SRXNODE(idx), prop, 1)
#define PROP_OR_N(idx, prop) DT_PROP_OR(I2SRXNODE(idx), prop, 0)
#define HAS_PROP(idx, prop)  DT_NODE_HAS_PROP(I2SRXNODE(idx), prop)

#define CLK_ID(idx)   PROP(idx, clock_id)
#define RST_ID(idx)   PROP(idx, reset_id)
#define REG_BASE(idx) DT_REG_ADDR(I2SRXNODE(idx))

/**
 * I2SRX master or slaver mode selection.
 *   - 0: master
 *   - 1: slaver
 */
#define MODE(idx) PROP(idx, mode)

/* Enable the SRD(sample rate detect) function. */
#define SRD_EN(idx) PROP(idx, srd_en)

/*
 *GX MCLK SRC
 * 0: G0
 * 1: DAC
 * 2: ext
 */
#define MCLK_SRC(idx) PROP(idx, gxmclk_src)

/*
 *RX CLK SRC
 * 0: G0
 * 1: G1
 * 2: G2
 * 3: G3
 * 4: G4
 */
#define RX_CLK_SRC(idx) PROP(idx, i2sclk_src)

/**
 * I2SRX LRCLK process selection.
 *   - 0: 50% duty for I2S
 *   - 1: 1 BCLK for I2S
 *   - 2: 16 BCLK for I2S
 *   - 3: 32 BCLK for I2S
 */
#define CONFIG_AUDIO_I2SRX_0_Gx_LRCLK_PROC (0)

/**
 * I2SRX transfer format selection.
 *   - 0: left-justified format
 *   - 1: 2 bclk cycle offset (I2S format)
 *   - 2: 2 bclk cycle offset
 *   - 3: right-justified format
 */
#define FORMAT(idx) PROP(idx, format)

/**
 *   i2srx0 data line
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
 * I2SRX channel number selection.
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
 *   I2S RX0 DATA SRC
 *   0: I2SRX0 FIFO
 *   1: ASRC0
 *   2: ASRC1
 *   3: ASRC2
 *   4: ASRC3
 */
#define DATA_SRC(idx) PROP(idx, data_src)

/**
 * I2SRX BCLK data width.
 *   - 0: 32bits
 *   - 1: 16bits
 */
#define BCLK_WIDTH(idx) PROP(idx, bclk_width)

/**
 * I2SRX data0 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D0_MAP(idx) PROP_OR(idx, d0_mapping)
/**
 * I2SRX data1 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D1_MAP(idx) PROP_OR(idx, d1_mapping)
/**
 * I2SRX data2 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D2_MAP(idx) PROP_OR(idx, d2_mapping)
/**
 * I2SRX data3 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D3_MAP(idx) PROP_OR(idx, d3_mapping)
/*
 * I2SRX data4 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D4_MAP(idx) PROP_OR(idx, d4_mapping)
/*
 * I2SRX data5 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D5_MAP(idx) PROP_OR(idx, d5_mapping)
/*
 * I2SRX data6 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D6_MAP(idx) PROP_OR(idx, d6_mapping)
/*
 * I2SRX data7 pinmap.
 *   - 0: disable
 *   - 1: enable
 *    default is 1
 */
#define D7_MAP(idx) PROP_OR(idx, d7_mapping)

/*
 * I2SRX CLK ALWAYS OPNE.
 *   - 0: disable
 *   - 1: enable
 *    default is 0
 */
#define ALWAYS_OPEN(idx)               PROP_OR_N(idx, always_open)
/*
 * I2SRX_CTL
 */
#define I2SRX01234_CTL_SENDDSP_INTEN   BIT(31)
#define I2SRX01234_CTL_SENDCPU_INTEN   BIT(30)
#define I2SRX01234_CTL_DLINE_SHIFT     27
#define I2SRX01234_CTL_DLINE_MASK      (0x7 << I2SRX01234_CTL_DLINE_SHIFT)
#define I2SRX01234_CTL_DLINE(x)        (x << I2SRX01234_CTL_DLINE_SHIFT)
#define I2SRX01234_CTL_SLOT_SHIFT      24
#define I2SRX01234_CTL_SLOT_MASK       (0x7 << I2SRX01234_CTL_SLOT_SHIFT)
#define I2SRX01234_CTL_SLOT(x)         (x << I2SRX01234_CTL_SLOT_SHIFT)
#define I2SR01234_CTL_TDMRX_SYNC       BIT(18)
#define I2SRX01234_CTL_DSOURCE_SHIFT   15
#define I2SRX01234_CTL_DSOURCE_MASK    (0x7 << I2SRX01234_CTL_DSOURCE_SHIFT)
#define I2SRX01234_CTL_DSOURCE(x)      (x << I2SRX01234_CTL_DSOURCE_SHIFT)
#define I2SRX01234_CTL_MUTSOURCE_SHIFT 12
#define I2SRX01234_CTL_MUTSOURCE_MASK  (0x7 << I2SRX01234_CTL_MUTSOURCE_SHIFT)
#define I2SRX01234_CTL_MUTSOURCE(x)    (x << I2SRX01234_CTL_MUTSOURCE_SHIFT)
#define I2SRX01234_CTL_ORDER           BIT(9)
#define I2SRX01234_CTL_MODE            BIT(8)
#define I2SR01234_CTL_RXWIDTH_SHIFT    (4) /* effective width */
#define I2SR01234_CTL_RXWIDTH_MASK     (0x3 << I2SR01234_CTL_RXWIDTH_SHIFT)
#define I2SR01234_CTL_RXWIDTH(x)       ((x) << I2SR01234_CTL_RXWIDTH_SHIFT)
#define I2SR01234_CTL_RXBCLKSET        BIT(3) /* rate of BCLK with LRCLK */
#define I2SR01234_CTL_RXMODELSEL_SHIFT (1)    /* I2S transfer format select */
#define I2SR01234_CTL_RXMODELSEL_MASK  (0x3 << I2SR01234_CTL_RXMODELSEL_SHIFT)
#define I2SR01234_CTL_RXMODELSEL(x)    ((x) << I2SR01234_CTL_RXMODELSEL_SHIFT)

/*
 * I2SRX_FIFOCTL
 */
#define I2SRX01234_FIFOCTL_FIFO_RQ_LEVEL_SHIFT (12) /* I2SRX IRQ DRQ LEVEL select */
#define I2SRX01234_FIFOCTL_FIFO_RQ_LEVEL_MASK  (0x1F << I2SRX01234_FIFOCTL_FIFO_RQ_LEVEL_SHIFT)
#define I2SRX01234_FIFOCTL_FIFO_RQ_LEVEL(x)    ((x) << I2SRX01234_FIFOCTL_FIFO_RQ_LEVEL_SHIFT)
#define I2SRX01234_FIFOCTL_RX_ER_IE            BIT(11)
#define I2SR01234_FIFOCTL_RXFIFO_DMAWIDTH      BIT(7) /* DMA transfer width */
#define I2SR01234_FIFOCTL_RXFOS_SHIFT          (4)    /* RX FIFO output select */
#define I2SR01234_FIFOCTL_RXFOS_MASK           (0x7 << I2SR01234_FIFOCTL_RXFOS_SHIFT)
#define I2SR01234_FIFOCTL_RXFOS(x)             ((x) << I2SR01234_FIFOCTL_RXFOS_SHIFT)
#define I2SR01234_FIFOCTL_RXFF_DSPDMA_DEN      BIT(3) /* RX FIFO half filed dspdma drq enable */
#define I2SR01234_FIFOCTL_RXFFIE               BIT(2) /* RX FIFO half filled irq enable */
#define I2SR01234_FIFOCTL_RXFFDE               BIT(1) /* RX FIFO half filed drq enable */
#define I2SR01234_FIFOCTL_RXFRT                BIT(0) /* RX FIFO resNet */

/*
 * I2SRX_STAT
 */
#define I2SR01234_FIFOSTA_FIFO_ER    BIT(9) /* FIFO error */
#define I2SR01234_FIFOSTA_RXFEF      BIT(8) /* RX FIFO empty flag */
#define I2SR01234_FIFOSTA_RXFIP      BIT(7) /* RX FIFO half filled irq pending */
#define I2SR01234_FIFOSTA_RXFS_SHIFT (0)    /* RX FIFO status */
#define I2SR01234_FIFOSTA_RXFS_MASK  (0x7F << I2SR01234_FIFOSTA_RXFS_SHIFT)

/*
 * I2SRX_DAT
 */
#define I2SR0_DAT_RXDAT_SHIFT (8) /* I2S RX FIFO data */
#define I2SR0_DAT_RXDAT_MASK  (0xFFFFFF << I2SR0_DAT_RXDAT_SHIFT)

/*
 * HW_TRIG_I2SRX01234
 */
#define HW_TRIG_I2SRX0_INT_TO_RXEN               BIT(6)
#define HW_TRIG_I2SRX0_INT_TO_FIFODMA_EN         BIT(5)
#define HW_TRIG_I2SRX0_INT_TO_FIFO_DSPDMA_EN     BIT(4)
#define HW_TRIG_I2SRX01234_CTL_INT_TO_I2STX_MASK (0x7 << 4)
#define HW_TRIG_I2SRX01234_TRIGGER_SRC_SEL_MASK  (0xF << 0)
#define HW_TRIG_I2SRX0_TRIGGER_SRC_SEL(x)        ((x) << 0)

/***************************************************************************************************
 * i2SRX FEATURES CONGIURATION
 */

#define I2SRX_BCLK_DIV_DEFAULT (0) /* BCLK divisor */

/*
 * @struct acts_audio_i2srx
 * @brief I2SRX controller hardware register
 */
struct acts_audio_i2srx {
    volatile uint32_t rx_ctl;   /* I2SRX control */
    volatile uint32_t fifoctl;  /* I2SRX FIFO control */
    volatile uint32_t fifostat; /* I2SRX FIFO state */
    volatile uint32_t dat;      /* I2SRX FIFO data */
    volatile uint32_t fifocnt;  /* I2SRX IN FIFO counter */
    volatile uint32_t hw_trig_i2srx;
};

/*
 * struct phy_i2srx_drv_data
 * @brief The software related data that used by physical i2srx driver.
 */
struct phy_i2srx_drv_data {
    uint8_t mclksrc; /* MCLK clock source selection refer to #a_i2srx_mclk_clksrc_e */
    int (*srd_callback)(void *cb_data, uint32_t cmd, void *param);
    void *cb_data;
    uint8_t srd_wl;             /* The width length detected by SRD */
    uint8_t sample_rate;        /* sample rate */
    uint8_t channel_opened: 1;  /* flag of channel opened */
    uint8_t audio_pll_index: 1; /* The index of audio pll */
    phy_i2s_gclk1234_features g_clk_features;
};

/**
 * union phy_i2srx_features
 * @brief The infomation from DTS to control the I2SRX features to enable or nor.
 */
typedef union {
    uint32_t raw;
    struct {
        uint64_t rx_srd_en: 1;   /* SRD function enable or not */
        uint64_t mode: 1;        /* master mode or slaver mode; 0: master 1: slaver */
        uint64_t mclk_src: 2;    // only G0 mclk = dac_clk|i2sg0_clk|ext
        uint64_t rx_clk_src: 3;  // RXclk_srx =G0|1|2|3|4,rxsd
        uint64_t rx_format: 2;   //
        uint64_t data_line: 3;   /* data line select */
        uint64_t slot_mode: 1;   /* 0:normal 1:dsp mode*/
        uint64_t channel_num: 5; /* channel number and only support 2/4/8/16 channels */
        uint64_t data_src: 7;
        uint64_t bclk_width: 1;  /* bclk width */
        uint64_t d0_map: 1;      /* d0 pin mapping */
        uint64_t d1_map: 1;      /* d1 pin mapping */
        uint64_t d2_map: 1;      /* d2 pin mapping */
        uint64_t d3_map: 1;      /* d3 pin mapping */
        uint64_t d4_map: 1;      /* d4 pin mapping */
        uint64_t d5_map: 1;      /* d5 pin mapping */
        uint64_t d6_map: 1;      /* d6 pin mapping */
        uint64_t d7_map: 1;      /* d7 pin mapping */
        uint64_t always_open: 1; /* always open the channel */
    } v;
} phy_i2srx_features;

/**
 * struct phy_i2srx_config_data
 * @brief The hardware related data that used by physical i2srx driver.
 */
struct phy_i2srx_config_data {
    uint32_t reg_base;             /* I2SRX controller register base address */
    a_i2srx_id_e i2srx_id;         /* I2SRX  id */
    uint8_t clk_id;                /* I2SRX devclk id */
    uint8_t rst_id;                /* I2SRX reset id */
    struct audio_dma_dt dma_fifo0; /* DMA resource for SPDIFRX */
    phy_i2srx_features features;   /* I2SRX features */
    const struct pinctrl_dev_config *pcfg;
};

/* @brief  Get the I2SRX controller base address */
static inline struct acts_audio_i2srx *get_i2srx_reg_base(struct device *dev)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    return (struct acts_audio_i2srx *)cfg->reg_base;
}

/* @brief Dump the I2SRX relative registers */
static void i2srx_dump_register(struct device *dev)
{
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);

    LOG_WRN("** i2srx contoller regster **");
    LOG_WRN("          BASE: %08x", (uint32_t)i2srx_reg);
    LOG_WRN("     I2SRX_CTL: %08x", i2srx_reg->rx_ctl);
    LOG_WRN(" I2SRX_FIFOCTL: %08x", i2srx_reg->fifoctl);
    LOG_WRN(" I2SRX_FIFOSTA: %08x", i2srx_reg->fifostat);
    LOG_WRN("     I2SRX_DAT: %08x", i2srx_reg->dat);
    LOG_WRN("      I2SRX_HW: %08x", i2srx_reg->hw_trig_i2srx);
    LOG_WRN(" AUDIOPLL0_CTL: %08x", sys_read32(AUDIO_PLL0_CTL));
    LOG_WRN("     RMU_MRCR2: %08x", sys_read32(RMU_MRCR2));
    LOG_WRN(" CMU_DEVCLKEN2: %08x", sys_read32(CMU_DEVCLKEN2));
    LOG_WRN("  CMU_I2SG0CLK: %08x", sys_read32(CMU_I2SG0CLK));
    LOG_WRN("  CMU_I2SG1CLK: %08x", sys_read32(CMU_I2SG1CLK));
    LOG_WRN("  CMU_I2SG2CLK: %08x", sys_read32(CMU_I2SG2CLK));
    LOG_WRN("  CMU_I2SG3CLK: %08x", sys_read32(CMU_I2SG3CLK));
    LOG_WRN("   CMU_I2SRCLK: %08x", sys_read32(CMU_I2SRXCLK));
    LOG_WRN("I2SEN_REG_BASE: %08x", sys_read32(AUDIO_I2SEN_REG_BASE));
    LOG_WRN("I2SRD0_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE));
    LOG_WRN("I2SRD1_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x80));
    LOG_WRN("I2SRD2_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x100));
    LOG_WRN("I2SRD3_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x180));
    LOG_WRN("I2SRD4_CTL_REG: %08x", sys_read32(AUDIO_I2SRDx_CTL_REG_BASE + 0x200));
    LOG_WRN("  GPI17       : %08x", sys_read32(GPIO_REG_BASE + 0x44));
    LOG_WRN("  GPI19       : %08x", sys_read32(GPIO_REG_BASE + 0x4C));
    LOG_WRN("  GPI20       : %08x", sys_read32(GPIO_REG_BASE + 0x50));
    // printk("  GPI13_data  : %08x", sys_read32(GPIO_REG_BASE + 0x34));
    LOG_WRN("  GPI24_data  : %08x", sys_read32(GPIO_REG_BASE + 0x60));
}

/* @brief I2SRX sample rate config */
static int i2srx_sample_rate_set(struct device *dev, uint16_t sr_khz,
                                 a_i2s_gx_mclk_clksrc_e mclk_src)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct phy_i2srx_drv_data *data = dev->data;
    int ret;
    uint8_t clk_div, series, pll_index;
    uint8_t div, fir_div, fir2x_div, cic_div;
    uint32_t reg = 0;
    uint32_t lrclk_div = 0;
    a_mclk_type_e mclk;
    pll_index = 0;
    // i2srx_clk_src(mclk_src, cfg->i2srx_id);
    // cfg i2s gx0|1|2|3|4 mclk

    switch (cfg->i2srx_id) {
    case I2SRX_ID_0:
        sys_write32(sys_read32(CMU_I2SRXCLK) | CMU_I2SRXCLK_I2SRX0FIFOCLKEN |
                        CMU_I2STXCLK_I2STX0CLKSRC(PHY_DEV_FEATURE(rx_clk_src)),
                    CMU_I2SRXCLK);
        break;
    case I2SRX_ID_1:
        sys_write32(sys_read32(CMU_I2SRXCLK) | CMU_I2SRXCLK_I2SRX1FIFOCLKEN |
                        CMU_I2SRXCLK_I2SRX1CLKSRC(PHY_DEV_FEATURE(rx_clk_src)),
                    CMU_I2SRXCLK);
        break;
    case I2SRX_ID_2:
        sys_write32(sys_read32(CMU_I2SRXCLK) | CMU_I2SRXCLK_I2SRX2FIFOCLKEN |
                        CMU_I2STXCLK_I2STX2CLKSRC(PHY_DEV_FEATURE(rx_clk_src)),
                    CMU_I2SRXCLK);
        break;
    case I2SRX_ID_3:
        sys_write32(sys_read32(CMU_I2SRXCLK) | CMU_I2SRXCLK_I2SRX3FIFOCLKEN |
                        CMU_I2STXCLK_I2STX3CLKSRC(PHY_DEV_FEATURE(rx_clk_src)),
                    CMU_I2SRXCLK);
        break;
    case I2SRX_ID_4:
        sys_write32(sys_read32(CMU_I2SRXCLK) | CMU_I2SRXCLK_I2SRX4FIFOCLKEN |
                        CMU_I2STXCLK_I2STX4CLKSRC(PHY_DEV_FEATURE(rx_clk_src)),
                    CMU_I2SRXCLK);
        break;
    default:
        break;
    }
    if (PHY_DEV_FEATURE(mode)) {
        data->g_clk_features.v.b_lr_clk_src = 1;                        // GX_B_LRCLK FROM EX_mclk
        data->g_clk_features.v.srd_clk_en = PHY_DEV_FEATURE(rx_srd_en); // 是否使能在GX控制器里
        data->g_clk_features.v.srd_clk_src = 0; // 使用默认的HOSC,从模式下才有效
        i2sgx_clk_cfg(data->g_clk_features, PHY_DEV_FEATURE(rx_clk_src), true);
        return 0;
    }

    /* I2S master mode to enable MCLK output to PAD */
    data->g_clk_features.v.i2sclk_pad = 1;
    switch (I2SRX_BCLK_DIV_DEFAULT) {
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
    data->audio_pll_index = pll_index;
    // cfg_gx0|1|2|3|4 b-clock lr-clock
    data->g_clk_features.v.i2sgx_clk_src = pll_index;
    data->g_clk_features.v.gx_clk_div = clk_div;
    data->g_clk_features.v.mclk_src = mclk_src;
    data->g_clk_features.v.b_lr_clk_src = 0;
    ; // GX_B_LRCLK FROM EX_GXMCK
    data->g_clk_features.v.bclk_div = I2SRX_BCLK_DIV_DEFAULT;
    data->g_clk_features.v.lr_div = lrclk_div;
    data->g_clk_features.v.lrclk_proc = CONFIG_AUDIO_I2SRX_0_Gx_LRCLK_PROC;
    i2sgx_clk_cfg(data->g_clk_features, PHY_DEV_FEATURE(rx_clk_src), true);

    return 0;
}

static int __i2srx_external_trigger_src(struct device *dev, uint8_t trigger_src)
{
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);

    if (trigger_src > SRC_TWS1_IRQ1) {
        LOG_ERR("Invalid i2srx trigger source %d", trigger_src);
        return -EINVAL;
    }
    i2srx_reg->hw_trig_i2srx &= ~HW_TRIG_I2SRX01234_CTL_INT_TO_I2STX_MASK;
    i2srx_reg->hw_trig_i2srx &= ~HW_TRIG_I2SRX01234_TRIGGER_SRC_SEL_MASK;
    i2srx_reg->hw_trig_i2srx |= HW_TRIG_I2SRX0_TRIGGER_SRC_SEL(trigger_src);

    LOG_INF("set i2srx external trigger_src:%d", trigger_src);

    return 0;
}

static int __i2srx_external_trigger_control(struct device *dev, i2s_ext_trigger_ctl_t *trigger_ctl)
{
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);
    const struct phy_i2srx_config_data *cfg = dev->config;
    uint32_t reg = i2srx_reg->hw_trig_i2srx;
    bool valid = false;

    LOG_DBG("extern trigger ctl:0x%x", trigger_ctl->trigger_ctl);

    if (!trigger_ctl) {
        LOG_ERR("Invalid parameter");
        return -EINVAL;
    }

    if (trigger_ctl->t.i2s_trigger_en) {
        /* disable i2srx_en until external IRQ to trigger enable */
        i2s_en_disable(cfg->i2srx_id, I2S_RX_DIRECT);

        reg |= HW_TRIG_I2SRX0_INT_TO_RXEN;
        valid = true;
        LOG_INF("enable external trigger i2srx enable");
    }

    if (trigger_ctl->t.i2s_fifo_drq_trigger_en) {
        /* disable i2srx_fifo and drq until external IRQ to trigger enable */
        if (i2srx_reg->fifoctl & I2SR01234_FIFOCTL_RXFRT) {
            i2srx_reg->fifoctl &= ~(I2SR01234_FIFOCTL_RXFRT);
        }
        if (i2srx_reg->fifoctl & I2SR01234_FIFOCTL_RXFFDE) {
            i2srx_reg->fifoctl &= ~(I2SR01234_FIFOCTL_RXFFDE);
        }

        reg |= HW_TRIG_I2SRX0_INT_TO_FIFODMA_EN;
        valid = true;
        LOG_INF("enable external trigger i2srx drq enable");
    }

    if (trigger_ctl->t.i2s_fifo_dspdrq_trigger_en) {
        /* disable i2srx_fifo and dspdrq until external IRQ to trigger enable */
        if (i2srx_reg->fifoctl & I2SR01234_FIFOCTL_RXFRT) {
            i2srx_reg->fifoctl &= ~(I2SR01234_FIFOCTL_RXFRT);
        }
        if (i2srx_reg->fifoctl & I2SR01234_FIFOCTL_RXFF_DSPDMA_DEN) {
            i2srx_reg->fifoctl &= ~(I2SR01234_FIFOCTL_RXFF_DSPDMA_DEN);
        }

        reg |= HW_TRIG_I2SRX0_INT_TO_FIFO_DSPDMA_EN;
        valid = true;
        LOG_INF("enable external trigger i2srx dspdrq enable");
    }

    if (valid) {
        i2srx_reg->hw_trig_i2srx = reg;
    }

    return 0;
}

/* @brief Get the sample rate from the I2SRX config */
static int i2srx_sample_rate_get(struct device *dev)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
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

    reg = sys_read32(CMU_I2SG0CLK + 0x4 * PHY_DEV_FEATURE(rx_clk_src));
    if (PHY_DEV_FEATURE(rx_clk_src) == I2SCLK_ID_0) {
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
        reg = sys_read32(CMU_I2SG0CLK + 0x4 * PHY_DEV_FEATURE(rx_clk_src));
        clk_div = reg & 0xF;
        ret = audio_get_pll_sample_rate_i2s(mclk, clk_div, pll_index);
    } else if (CLK_SRC_I2SGX_EXT == mclk_src) {
        printk("I2SRX is using the external clock");
        ret = -ENOENT;
    }
    return ret;
}

/* @brief  Disable the I2SRX FIFO */
static void i2srx_fifo_disable(struct device *dev)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);
    uint32_t reg;
    uint8_t i2s_id;
    i2s_id = cfg->i2srx_id + 0x08;
    reg = sys_read32(AUDIO_I2SEN_REG_BASE);
    reg &= ~I2S_EN_ID(i2s_id);
    sys_write32(reg, AUDIO_I2SEN_REG_BASE);
    i2srx_reg->fifoctl = 0;
    return;
}

/* @brief  Enable the I2SRX FIFO */
static void i2srx_fifo_enable(struct device *dev, audio_fifouse_sel_e sel, audio_dma_width_e width)
{
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);
    const struct phy_i2srx_config_data *cfg = dev->config;
    uint32_t reg = 0;

    if (DMA_WIDTH_16BITS == width) {
        reg |= I2SR01234_FIFOCTL_RXFIFO_DMAWIDTH;
    }

    if (FIFO_SEL_CPU == sel) {
        reg |= (I2SR01234_FIFOCTL_RXFFIE | I2SR01234_FIFOCTL_RXFRT);
    } else if (FIFO_SEL_DMA == sel) {
        reg |= (I2SR01234_FIFOCTL_RXFFDE | I2SR01234_FIFOCTL_RXFRT | I2SR01234_FIFOCTL_RXFOS(1));
    } else if (FIFO_SEL_DSP == sel) {
        reg |= (I2SR01234_FIFOCTL_RXFRT | I2SR01234_FIFOCTL_RXFOS(3));
    } else if (FIFO_SEL_DSP_DMA == sel) {
        reg |= (I2SR01234_FIFOCTL_RXFF_DSPDMA_DEN | I2SR01234_FIFOCTL_RXFRT |
                I2SR01234_FIFOCTL_RXFOS(4));
    } else {
        printk("invalid fifo sel %d", sel);
    }
    reg |= I2SRX01234_FIFOCTL_FIFO_RQ_LEVEL(0x7);               // drq level, 7 is 16levels
    reg |= I2SRX01234_CTL_MUTSOURCE(PHY_DEV_FEATURE(data_src)); // rx data src
    i2srx_reg->fifoctl |= reg;

    i2srx_reg->fifoctl = reg;
}

/* @brief  I2SRX digital function control */
static void i2srx_digital_enable(struct device *dev, audio_ch_width_e width)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);
    uint32_t reg = i2srx_reg->rx_ctl & ~(0x3E);
    ;
    uint8_t rx_width, fmt = PHY_DEV_FEATURE(rx_format);
    uint32_t reg_map = 0;
    reg_map = sys_read32(AUDIO_I2SRXMAP0_REG_BASE);
    if (CHANNEL_WIDTH_16BITS == width) {
        rx_width = 0;
    } else if (CHANNEL_WIDTH_20BITS == width) {
        rx_width = 1;
    } else if (CHANNEL_WIDTH_24BITS == width) {
        rx_width = 2;
    } else {
        rx_width = 3;
    }
#ifdef ORDER_LSB
    reg |= I2SRX01234_CTL_ORDER;
#endif
    reg &= ~(I2SRX01234_CTL_DSOURCE_MASK);
    reg |= I2SRX01234_CTL_DSOURCE(PHY_DEV_FEATURE(data_src));
    reg |= (I2SR01234_CTL_RXMODELSEL(fmt) | I2SR01234_CTL_RXWIDTH(rx_width));
    if (PHY_DEV_FEATURE(bclk_width)) {
        reg |= I2SR01234_CTL_RXBCLKSET;
    }
    if (PHY_DEV_FEATURE(rx_format) == 1) { // i2s格式:1，other:0
        reg |= I2SR01234_CTL_TDMRX_SYNC;
    } else {
        reg &= ~I2SR01234_CTL_TDMRX_SYNC;
    }
    reg |= I2SRX01234_CTL_DLINE(PHY_DEV_FEATURE(data_line));

    if (!PHY_DEV_FEATURE(data_line)) // 1线是可以设置slot_num,否则固定为0x1,即每根线上2通道
    {
        if (PHY_DEV_FEATURE(channel_num) == 1) {
            reg |= I2SRX01234_CTL_SLOT(0x0);
        } else if (PHY_DEV_FEATURE(channel_num) == 2) {
            reg |= I2SRX01234_CTL_SLOT(0x1);
        } else if (PHY_DEV_FEATURE(channel_num) == 4) {
            reg |= I2SRX01234_CTL_SLOT(0x2);
        } else if (PHY_DEV_FEATURE(channel_num) == 8) {
            reg |= I2SRX01234_CTL_SLOT(0x3);
        } else {
            reg |= I2SRX01234_CTL_SLOT(0x4);
        }

    } else {
        reg |= I2SRX01234_CTL_SLOT(0x1);
    }

    i2srx_reg->rx_ctl = reg;
    if (cfg->i2srx_id == I2SRX_ID_0) {
        if ((PHY_DEV_FEATURE(d0_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 0));
        }
        if ((PHY_DEV_FEATURE(d1_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 1));
        }
        if ((PHY_DEV_FEATURE(d2_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 2));
        }
        if ((PHY_DEV_FEATURE(d3_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 3));
        }
        if ((PHY_DEV_FEATURE(d4_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 4));
        }
        if ((PHY_DEV_FEATURE(d5_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 5));
        }
        if ((PHY_DEV_FEATURE(d6_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 6));
        }
        if ((PHY_DEV_FEATURE(d7_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(0, 7));
        }
    } else {
        if ((PHY_DEV_FEATURE(d0_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 0));
        }
        if ((PHY_DEV_FEATURE(d1_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 1));
        }
        if ((PHY_DEV_FEATURE(d2_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 2));
        }
        if ((PHY_DEV_FEATURE(d3_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 3));
        }
        if ((PHY_DEV_FEATURE(d4_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 4));
        }
        if ((PHY_DEV_FEATURE(d5_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 5));
        }
        if ((PHY_DEV_FEATURE(d6_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 6));
        }
        if ((PHY_DEV_FEATURE(d7_map) == 0)) {
            reg_map &= ~(I2SRX_MPE_ID(1, 7));
        }
    }
    LOG_WRN("AUDIO_I2SRXMAP0_REG_DATA:0x%x", reg_map);
    sys_write32(reg_map, AUDIO_I2SRXMAP0_REG_BASE);
    /* I2S RX enable */
    i2s_en(cfg->i2srx_id, I2S_RX_DIRECT);
    return;
}

/* @brief  Disable I2SRX digital function */
static void i2srx_digital_disable(struct device *dev)
{
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);
    i2srx_reg->rx_ctl = 0;
}

/* @brief physical I2SRX device enable */
static int phy_i2srx_enable(struct device *dev, void *param)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct phy_i2srx_drv_data *data = dev->data;
    struct acts_audio_i2srx *i2srx_reg = get_i2srx_reg_base(dev);
    ain_param_t *in_param = (ain_param_t *)param;
    i2srx_setting_t *i2srx_setting = in_param->i2srx_setting;
    audio_fifouse_sel_e sel = in_param->output_to;
    phy_srd_channel_t srd_config = {0};
    int err;
    if ((!in_param) || (!i2srx_setting) || (!in_param->sample_rate)) {
        printk("Invalid parameters");
        return -EINVAL;
    }

    if ((in_param->channel_type != AUDIO_CHANNEL_I2SRX) &&
        (in_param->channel_type != AUDIO_CHANNEL_I2SRX1) &&
        (in_param->channel_type != AUDIO_CHANNEL_I2SRX2) &&
        (in_param->channel_type != AUDIO_CHANNEL_I2SRX3) &&
        (in_param->channel_type != AUDIO_CHANNEL_I2SRX4)) {
        printk("Invalid channel type %d", in_param->channel_type);
        return -EINVAL;
    }
    err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_DEFAULT);
    if (err < 0) {
        return err;
    }
    /* enable i2srx clock */
    acts_clock_peripheral_enable(cfg->clk_id);
    // acts_clock_peripheral_enable(cfg->hclk_clk_id);

    if (PHY_DEV_FEATURE(rx_srd_en)) {
        i2srx_reg->rx_ctl |= I2SRX01234_CTL_MUTSOURCE(
            PHY_DEV_FEATURE(rx_clk_src)); // rx012345 srd源选择保持和使用的i2sgx同源
    }

    data->mclksrc = PHY_DEV_FEATURE(mclk_src);

    /* I2SRX sample rate set */
    if (i2srx_sample_rate_set(dev, in_param->sample_rate, data->mclksrc)) {
        printk("Failed to config sample rate %d", in_param->sample_rate);
        return -ESRCH;
    }

    i2srx_digital_enable(dev, in_param->channel_width);
    i2srx_fifo_enable(dev, sel,
                      (in_param->channel_width == CHANNEL_WIDTH_16BITS) ? DMA_WIDTH_16BITS
                                                                        : DMA_WIDTH_32BITS);

    if (PHY_DEV_FEATURE(mode) && PHY_DEV_FEATURE(rx_srd_en)) {
        printk("I2SRX SRD enable\n");
        srd_config.srd_callback = i2srx_setting->srd_callback;
        srd_config.cb_data = i2srx_setting->cb_data;
        i2sgx_srd_init(&srd_config, PHY_DEV_FEATURE(rx_clk_src), true,
                       SRD_USER_TYPE_I2SRX0 + cfg->i2srx_id);
    }

    data->channel_opened = 1;
    printk("phy_i2sRx:%d enable is ok,fifo sel:%d\n", cfg->i2srx_id, sel);
    // i2srx_dump_register(dev);
    return 0;
}

/* @brief physical I2SRX device disable */
static int phy_i2srx_disable(struct device *dev, void *param)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct phy_i2srx_drv_data *data = dev->data;
    phy_srd_channel_t srd_config = {0};
    int err;
    i2srx_fifo_disable(dev);

    i2srx_digital_disable(dev);

    if (PHY_DEV_FEATURE(rx_srd_en)) {
        i2sgx_srd_init(&srd_config, PHY_DEV_FEATURE(rx_clk_src), false, SRD_USER_TYPE_CLOSE);
    }
    if (!PHY_DEV_FEATURE(always_open) && !PHY_DEV_FEATURE(mode)) {
        i2sgx_clk_cfg(data->g_clk_features, cfg->features.v.rx_clk_src, false);
    }

    if (!PHY_DEV_FEATURE(bclk_width)) {
        data->srd_wl = SRDSTA_WL_64RATE;
    } else {
        data->srd_wl = SRDSTA_WL_32RATE;
    }

    data->sample_rate = 0;
    data->channel_opened = 0;
    if (!PHY_DEV_FEATURE(always_open) && !PHY_DEV_FEATURE(mode)) {
        audio_pll_unset(data->audio_pll_index);
        err = pinctrl_apply_state(cfg->pcfg, PINCTRL_STATE_SLEEP);
        if (err < 0) {
            return err;
        }
    }
    acts_clock_peripheral_disable(cfg->clk_id);
    acts_reset_peripheral(cfg->rst_id);
    printk("phy_i2sRx:%d disable is ok", cfg->i2srx_id);
    return 0;
}

/* @brief physical I2SRX IO commands */
static int phy_i2srx_ioctl(struct device *dev, uint32_t cmd, void *param)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct phy_i2srx_drv_data *data = dev->data;
    int ret = 0;

    switch (cmd) {
    case PHY_CMD_DUMP_REGS: {
        i2srx_dump_register(dev);
        break;
    }
    case AIN_CMD_I2SRX_QUERY_SAMPLE_RATE: {
        *(audio_sr_sel_e *)param = data->sample_rate;
        break;
    }
    case PHY_CMD_I2SRX_IS_OPENED: {
        *(uint8_t *)param = data->channel_opened;
        break;
    }
    case AIN_CMD_GET_SAMPLERATE: {
        ret = i2srx_sample_rate_get(dev);
        if (ret < 0) {
            printk("Failed to get I2SRX sample rate err=%d", ret);
            return ret;
        }
        *(audio_sr_sel_e *)param = (audio_sr_sel_e)ret;
        ret = 0;
        break;
    }
    case AIN_CMD_SET_SAMPLERATE: {
        audio_sr_sel_e val = *(audio_sr_sel_e *)param;
        ret = i2srx_sample_rate_set(dev, val, data->mclksrc);
        if (ret) {
            printk("Failed to set I2SRX sample rate err=%d", ret);
            return ret;
        }
        break;
    }
    case AIN_CMD_SET_I2SRX_TRIGGER_SRC: {
        uint8_t src = *(uint8_t *)param;
        ret = __i2srx_external_trigger_src(dev, src);
        break;
    }
    case AIN_CMD_I2SRX_TRIGGER_CONTROL: {
        i2s_ext_trigger_ctl_t *trigger_ctl = (i2s_ext_trigger_ctl_t *)param;
        ret = __i2srx_external_trigger_control(dev, trigger_ctl);
        break;
    }
    case PHY_CMD_GET_AIN_DMA_INFO: {
        struct audio_out_dma_info *info = (struct audio_out_dma_info *)param;
        info->dma_info.dma_chan = cfg->dma_fifo0.dma_chan;
        info->dma_info.dma_dev_name = cfg->dma_fifo0.dma_dev_name;
        info->dma_info.dma_id = cfg->dma_fifo0.dma_id;
        break;
    }
    case AIN_CMD_GET_APLL_TYPE: {
        *(uint32_t *)param = data->audio_pll_index;
        break;
    }
    default:
        printk("Unsupport command %d", cmd);
        return -ENOTSUP;
    }

    return ret;
}

const struct phy_audio_driver_api phy_i2srx_drv_api = {
    .audio_enable = phy_i2srx_enable,
    .audio_disable = phy_i2srx_disable,
    .audio_ioctl = phy_i2srx_ioctl,
};

/* dump i2srx device tree infomation */
static void __i2srx_dt_dump_info(const struct phy_i2srx_config_data *cfg)
{
#if (PHY_DEV_SHOW_DT_INFO == 1)
    printk("**     I2SRX BASIC INFO     **");
    printk("     BASE: %08x", cfg->reg_base);
    printk("   CLK-ID: %08x", cfg->clk_id);
    printk("   RST-ID: %08x", cfg->rst_id);
    printk("  DMA0-NAME: %s", cfg->dma_fifo0.dma_dev_name);
    printk("  DMA0-ID: %08x", cfg->dma_fifo0.dma_id);
    printk("  DMA0-CH: %08x", cfg->dma_fifo0.dma_chan);

    printk("**   I2SRX FEATURES   **");
    printk("          MODE: %d", PHY_DEV_FEATURE(mode));
    printk("        SRD-EN: %d", PHY_DEV_FEATURE(rx_srd_en));
    printk("    RX-CLK-SRC: %d", PHY_DEV_FEATURE(rx_clk_src));
    printk("     RX-FORMAT: %d", PHY_DEV_FEATURE(rx_format));
    printk("     DATA-LINE: %d", PHY_DEV_FEATURE(data_line));
    printk("        CH-NUM: %d", PHY_DEV_FEATURE(channel_num));
    printk("      DATA-SRC: %d", PHY_DEV_FEATURE(data_src));
    printk("    BCLK-WIDTH: %d", PHY_DEV_FEATURE(bclk_width));
#endif
}

static int phy_i2srx_init(const struct device *dev)
{
    const struct phy_i2srx_config_data *cfg = dev->config;
    struct phy_i2srx_drv_data *data = dev->data;
    /* clear driver data */
    memset(data, 0, sizeof(struct phy_i2srx_drv_data));

    __i2srx_dt_dump_info(cfg);

    /* reset I2SRX controller */
    acts_reset_peripheral(cfg->rst_id);

    printk("I2SRX:%X init successfully\n", cfg->i2srx_id);

    return 0;
}

/* physical i2srx config data */
#define PHY_I2SRX_DEFINE(idx)                                                                      \
    static const struct phy_i2srx_config_data phy_i2srx_config_data##idx = {                       \
        .reg_base = REG_BASE(idx),                                                                 \
        .i2srx_id = idx,                                                                           \
        .clk_id = CLK_ID(idx),                                                                     \
        .rst_id = RST_ID(idx),                                                                     \
        .pcfg = PINCTRL_DT_DEV_CONFIG_GET(I2SRXNODE(idx)),                                         \
        AUDIO_DMA_ID_DEF(I2SRX, idx),                                                              \
        PHY_DEV_FEATURE_DEF(mode) = MODE(idx),                                                     \
        PHY_DEV_FEATURE_DEF(rx_srd_en) = SRD_EN(idx),                                              \
        PHY_DEV_FEATURE_DEF(mclk_src) = MCLK_SRC(idx),                                             \
        PHY_DEV_FEATURE_DEF(rx_clk_src) = RX_CLK_SRC(idx),                                         \
        PHY_DEV_FEATURE_DEF(rx_format) = FORMAT(idx),                                              \
        PHY_DEV_FEATURE_DEF(data_line) = LINE(idx),                                                \
        PHY_DEV_FEATURE_DEF(channel_num) = CHANNEL_NUM(idx),                                       \
        PHY_DEV_FEATURE_DEF(data_src) = DATA_SRC(idx),                                             \
        PHY_DEV_FEATURE_DEF(bclk_width) = BCLK_WIDTH(idx),                                         \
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

/* i2srx acts device init */
#define I2SRX_ACTS_DEVICE_INIT(idx)                                                                \
    PINCTRL_DT_DEFINE(I2SRXNODE(idx));                                                             \
    PHY_I2SRX_DEFINE(idx);                                                                         \
    static struct phy_i2srx_drv_data phy_i2srx_drv_data##idx;                                      \
    DEVICE_DT_DEFINE(I2SRXNODE(idx), &phy_i2srx_init, NULL, &phy_i2srx_drv_data##idx,              \
                     &phy_i2srx_config_data##idx, POST_KERNEL,                                     \
                     CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, &phy_i2srx_drv_api);

#if DT_NODE_HAS_STATUS(I2SRX0NODE, okay)
I2SRX_ACTS_DEVICE_INIT(0)
#endif
#if DT_NODE_HAS_STATUS(I2SRX1NODE, okay)
I2SRX_ACTS_DEVICE_INIT(1)
#endif
