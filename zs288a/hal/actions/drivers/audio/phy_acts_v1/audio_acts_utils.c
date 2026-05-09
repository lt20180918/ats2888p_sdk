/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Common utils for in/out audio drivers
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <ksched.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include "audio_acts_utils.h"
#include "../phy_audio_common.h"

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(autils, CONFIG_LOG_DEFAULT_LEVEL);
/****************************************************************************/
/*
 * @brief AUDIO PLL clock selection
 */

/* CMU AUDIOPLL0 CTL bits */
#define CMU_AUDIOPLL0_BCLKSRC_SHIFT     (13)
#define CMU_AUDIOPLL0_BCLKSRC(x)        ((x) << CMU_AUDIOPLL0_BCLKSRC_SHIFT)
#define CMU_AUDIOPLL0_BCLKSRC_MASK      CMU_AUDIOPLL0_BCLKSRC(0x7)
#define CMU_AUDIOPLL0_CTL_PMD           (8)
#define CMU_AUDIOPLL0_CTL_EN            (7)
#define CMU_AUDIOPLL0_CTL_AUDPLL_MODE   BIT(6)
#define CMU_AUDIOPLL0_CTL_APS0_SHIFT    (0)
#define CMU_AUDIOPLL0_CTL_APS0(x)       ((x) << CMU_AUDIOPLL0_CTL_APS0_SHIFT)
#define CMU_AUDIOPLL0_CTL_APS0_MASK      CMU_AUDIOPLL0_CTL_APS0(0x3F)

/* CMU AUDIOPLL1 CTL bits */
#define CMU_AUDIOPLL1_CTL_PMD           (8)
#define CMU_AUDIOPLL1_CTL_EN            (7)
#define CUM_AUDIOPLL1_CTL_AUDPLL_MODE   BIT(6)
#define CMU_AUDIOPLL1_CTL_APS1_SHIFT    (0)
#define CMU_AUDIOPLL1_CTL_APS1(x)       ((x) << CMU_AUDIOPLL1_CTL_APS1_SHIFT)
#define CMU_AUDIOPLL1_CTL_APS1_MASK      CMU_AUDIOPLL1_CTL_APS1(0x3F)

/* AUDIOPLLx configuration used the ext clock */
#define AUDIOPLL0_FROM_EXTCLK_EN   0 /*1 pll0 user mode external clock*/

/* AUDIOPLLx_EXTCLK_SRC is used to select the external clock source.
  *  - 0: The external clock source is reserced.
  *  - 1: The external clock source is I2SG0BCLK.
  *  - 2: The external clock source is I2SG1BCLK.
  *  - 3: The external clock source is I2SG2BCLK.
  *  - 4: The external clock source is I2SG3BCLK.
  *  - 5: The external clock source is reserced.
  *  - 6: The external clock source is reserced.
  *  - 7: The external clock source is reserced.
*/
#define AUDIOPLL0_EXTCLK_SRC       1

/* The AUDIOPLLx_EXTCLK_APS is used to adapt the external clock frequency.
 *  - 0: The external clock frequency is reserced.
 *  - 1: The external clock frequency is reserced.
 *  - 2: The external clock frequency is reserced.
 *  - 3: The external clock frequency is reserced.
 *  - 4: The external clock frequency is 512k.
 *  - 5: The external clock frequency is 768k.
 *  - 6: The external clock frequency is 1024k.
 *  - 7: The external clock frequency is 1536k.
 *  - 8: The external clock frequency is 2048k.
 *  - 9: The external clock frequency is 3072k.
 *  - 10: The external clock frequency is 4096k.
 *  - 11: The external clock frequency is 6144k.
 *  - 12: The external clock frequency is 8192k.
 *  - 13: The external clock frequency is 12288k.
 *  - 14: The external clock frequency is 16384k.
 *  - 15: The external clock frequency is 24576k.
 */
#define AUDIOPLL0_EXTCLK_APS        9

#define AUDIOPLLx_APS_FRACTIONAL_EN     /*user mode fractional*/
#ifdef AUDIOPLLx_APS_FRACTIONAL_EN
#define AUDIOPLLx_APS_LEVEL_FRACTIONAL  32
#define ASDUDPLLx_APS_44K_INIT  0X10
#define ASDUDPLLx_APS_48K_INIT  0X30
#else
#define AUDIOPLLx_APS_LEVEL_FRACTIONAL  8
#define ASDUDPLLx_APS_44K_INIT  0X04
#define ASDUDPLLx_APS_48K_INIT  0X0C
#endif
#define AUDIOPLLx_DEBUG_INTEGER         0X2a8a4
#define AUDIOPLLx_DEBUG_FRACTIONAL      0x2be24

/* The sensitivity of the SRD */
#define I2SRX_SRD_TH_DEFAULT                                  (7)
#define I2SRX_CHW_TH_DEFAULT                                  (3)

/* 48ksr serials */
#define PLL_98304                       (98304000)
#define PLL_49152                       (49152000)
#define PLL_32768                       (32768000)
#define PLL_24576                       (24576000)
#define PLL_16384                       (16384000)
#define PLL_12288                       (12288000)
#define PLL_8192                        (8192000)
#define PLL_6144                        (6144000)
#define PLL_4096                        (4096000)
#define PLL_3072                        (3072000)
#define PLL_2048                        (2048000)

/* 44.1ksr serials */
#define PLL_903168                       (90316800)
#define PLL_451584                       (45158400)
#define PLL_225792                       (22579200)
#define PLL_112896                       (11289600)
#define PLL_56448                        (5644800)
#define PLL_28224                        (2822400)

/*
 * struct audio_dac_fifo0_pll_t
 * @brief The structure includes the dac pll clock and its setting parameters
 */
typedef struct {
  audio_sr_sel_e sr_khz; /* audio sr_khz clock */
  uint8_t div;
  uint8_t fir_div;
  uint8_t fir2x_div;
  uint8_t cic_div;
} audio_dac_fifo0_pll_t;

static const audio_dac_fifo0_pll_t audio_dac_fifo0_pll_selections[] = {
  {SAMPLE_RATE_96KHZ, 0, 0, 0, 1},   /* 48ksr series */
  {SAMPLE_RATE_48KHZ, 0, 0, 1, 1},   /* 48ksr series */
  {SAMPLE_RATE_32KHZ, 0, 0, 2, 1},   /* 48ksr series */
  {SAMPLE_RATE_24KHZ, 1, 0, 1, 0},   /* 48ksr series */
  {SAMPLE_RATE_16KHZ, 1, 0, 2, 0},   /* 48ksr series */
  {SAMPLE_RATE_12KHZ, 1, 1, 1, 0},   /* 48ksr series */
  {SAMPLE_RATE_8KHZ,  1, 1, 2, 0},   /* 48ksr series */
  {SAMPLE_RATE_88KHZ, 0, 0, 0, 1},   /* 44.1ksr series */
  {SAMPLE_RATE_44KHZ, 0, 0, 1, 1},   /* 44.1ksr series */
  {SAMPLE_RATE_22KHZ, 1, 0, 1, 0},   /* 44.1ksr series */
  {SAMPLE_RATE_11KHZ, 1, 1, 1, 0},   /* 44.1ksr series */
};

/*
 * struct audio_dac_fifo1_pll_t
 * @brief The structure includes the dac pll clock and its setting parameters
 */
typedef struct {
  audio_sr_sel_e sr_khz; /* audio sr_khz clock */
  uint8_t tts_root_div;
  uint8_t fir_div;
  uint8_t fir2x_div;
} audio_dac_fifo1_pll_t;

static const audio_dac_fifo1_pll_t audio_dac_fifo1_pll_selections[] = {
  {SAMPLE_RATE_96KHZ, 0, 0, 0},   /* 48ksr series */
  {SAMPLE_RATE_48KHZ, 0, 0, 1},   /* 48ksr series */
  {SAMPLE_RATE_32KHZ, 0, 0, 2},   /* 48ksr series */
  {SAMPLE_RATE_24KHZ, 1, 0, 1},   /* 48ksr series */
  {SAMPLE_RATE_16KHZ, 1, 0, 2},   /* 48ksr series */
  {SAMPLE_RATE_12KHZ, 1, 1, 1},   /* 48ksr series */
  {SAMPLE_RATE_8KHZ,  1, 1, 2},   /* 48ksr series */
  {SAMPLE_RATE_88KHZ, 0, 0, 0},   /* 44.1ksr series */
  {SAMPLE_RATE_44KHZ, 0, 0, 1},   /* 44.1ksr series */
  {SAMPLE_RATE_22KHZ, 1, 0, 1},   /* 44.1ksr series */
  {SAMPLE_RATE_11KHZ, 1, 1, 1},   /* 44.1ksr series */
};

/*
 * struct audio_adc_pll_t
 * @brief The structure includes the pll clock and its setting parameters
 */
typedef struct {
    uint32_t pll_clk; /* audio pll clock */
    uint8_t div;
    uint8_t fir_div;
    uint8_t dmic_div;
    uint8_t amic_ovfs;
    uint8_t dmic_ovfs;
} audio_adc_pll_t;

static const audio_adc_pll_t audio_pll_selections[] = {
    {PLL_24576, 0, 0, 0, 0, 0},  /* 96k 48ksr series */
    {PLL_16384,  0, 0, 0, 1, 0},  /* 64 48ksr series */
    {PLL_12288, 1, 0, 1, 2, 0},  /* 48k 48ksr series */
    {PLL_8192, 0, 2, 3, 3, 1},   /* 32k 48ksr series */
    {PLL_6144, 0, 3, 3, 4, 2},   /* 24k 48ksr series */
    {PLL_4096, 1, 2, 1, 5, 3},   /* 16k 48ksr series */
    {PLL_3072, 1, 3, 1, 6, 4},   /* 12k 48ksr series */
    {PLL_2048, 3, 2, 0, 7, 5},   /* 8k 48ksr series */
    {PLL_225792, 0, 0, 0, 0, 0}, /* 88.2k 44.1ksr series */
    {PLL_112896, 1, 0, 1, 2, 0}, /* 44.1k 44.1ksr series */
    {PLL_56448, 0, 3, 3, 4, 2},  /* 22.05k 44.1ksr series */
    {PLL_28224, 1, 3, 1, 6, 4}   /* 11.025k 44.1ksr series */
};

/*
 * struct audio_i2s_pll_t
 * @brief The structure includes the pll clock and its setting parameters version2 for i2s
 */
typedef struct {
    uint32_t pll_clk; /* audio pll clock */
    uint8_t clk_div; /* divison */
} audio_i2s_pll_t;

static const audio_i2s_pll_t audio_i2s_pll_selections[] = {
    {PLL_98304, 0}, /* 48ksr series */
    {PLL_49152, 1}, /* 48ksr series */
    {PLL_32768, 2}, /* 48ksr series */
    {PLL_24576, 3}, /* 48ksr series */
    {PLL_16384, 4}, /* 48ksr series */
    {PLL_12288, 5}, /* 48ksr series */
    {PLL_8192, 6}, /* 48ksr series */
    {PLL_6144, 7}, /* 48ksr series */
    {PLL_4096, 8}, /* 48ksr series */
    {PLL_3072, 9}, /* 48ksr series */
    {PLL_2048, 10}, /* 48ksr series */
    {PLL_903168, 0}, /* 44.1ksr series */
    {PLL_451584, 1}, /* 44.1ksr series */
    {PLL_225792, 3}, /* 44.1ksr series */
    {PLL_112896, 5}, /* 44.1ksr series */
    {PLL_56448, 7}, /* 44.1ksr series */
    {PLL_28224, 9} /* 44.1ksr series */
};

/*
 * struct audio_spdiftx_pll_t
 * @brief The structure includes the dac pll clock and its setting parameters
 */
typedef struct {
  audio_sr_sel_e sr_khz; /* audio sr_khz clock */
  uint8_t clk_div;
  uint8_t main_clk_div;
} audio_spdiftx_pll_t;

static const audio_spdiftx_pll_t audio_spdiftx_pll_selections[] = {
  {SAMPLE_RATE_192KHZ, 0, 0},   /* 48ksr series */
  {SAMPLE_RATE_96KHZ,  0, 1},   /* 48ksr series */
  {SAMPLE_RATE_48KHZ,  0, 3},   /* 48ksr series */
  {SAMPLE_RATE_32KHZ,  1, 2},   /* 48ksr series */
  {SAMPLE_RATE_24KHZ,  1, 3},   /* 48ksr series */
  {SAMPLE_RATE_16KHZ,  2, 2},   /* 48ksr series */
  {SAMPLE_RATE_12KHZ,  2, 3},   /* 48ksr series */
  {SAMPLE_RATE_8KHZ,   3, 2},   /* 48ksr series */
  {SAMPLE_RATE_176KHZ, 0, 0},   /* 44ksr series */
  {SAMPLE_RATE_88KHZ,  0, 1},   /* 44ksr series */
  {SAMPLE_RATE_44KHZ,  0, 3},   /* 44ksr series */
  {SAMPLE_RATE_22KHZ,  1, 3},   /* 44ksr series */
  {SAMPLE_RATE_11KHZ,  2, 3},   /* 44ksr series */
};

#ifdef CONFIG_AUDIO_DEBUG_TRACE
/* audio debug trace global object */
struct audio_debug_trace_t audio_debug_trace;
#endif

static uint8_t audiopll0_refcount;

int8_t enable_count = 0;
void adc_dac_power_regulator(int enable)
{
  uint32_t reg = sys_read32(AUDIO_REF_LDO_CTL);
  uint32_t key = irq_lock();
  if (enable == 1) enable_count++;
  else enable_count--;

  if (enable_count > 1) {
      enable_count = 0;
  }
  irq_unlock(key);
  LOG_WRN("adc_dac_power_regulator enable_count:==%d\n", enable_count);
  if (enable_count > 0) {
    reg |= ADC_REF_LDO_CTL_VREF_FU | ADC_REF_LDO_CTL_VREF_EN;
    sys_write32(reg, AUDIO_REF_LDO_CTL);

    /* Wait for AULDO stable */
    k_busy_wait(5000);
    /* reduce AULDO static power consume */
    uint32_t reg1 = sys_read32(AUDIO_REF_LDO_CTL);
    reg1 &= ~ADC_REF_LDO_CTL_VREF_FU;
    sys_write32(reg1, AUDIO_REF_LDO_CTL);
  }
  return;
}

void i2s_en(uint8_t id, a_i2s_direct_e direct)
{
  if(I2S_RX_DIRECT == direct)
    id +=8;//
  if(I2S_LOOP_DIRECT == direct)
    id +=16;//
  printk("direct:%d,I2S ENABLE id:%d,0x%0x\n", direct,id,sys_read32(AUDIO_I2SEN_REG_BASE));
  sys_write32(sys_read32(AUDIO_I2SEN_REG_BASE) | (1 << id), AUDIO_I2SEN_REG_BASE);
  printk("AUDIO_I2SEN_REG_BASE:0x%0x\n",sys_read32(AUDIO_I2SEN_REG_BASE));
  return;
}

void i2s_en_disable(uint8_t id, a_i2s_direct_e direct)
{
  if(I2S_RX_DIRECT == direct)
    id +=8;//
  if(I2S_LOOP_DIRECT == direct)
    id +=16;//
  printk("direct:%d,I2S ENABLE id:%d,0x%0x\n", direct,id,sys_read32(AUDIO_I2SEN_REG_BASE));
  sys_write32(sys_read32(AUDIO_I2SEN_REG_BASE) & (~(1 << id)), AUDIO_I2SEN_REG_BASE);
  printk("AUDIO_I2SEN_REG_BASE:0x%0x\n",sys_read32(AUDIO_I2SEN_REG_BASE));
  return;
}

void i2sgx_clk_cfg(phy_i2s_gclk1234_features i2s_gx_features, a_i2sclk_id_e id, bool en)
{
    uint32_t reg = 0;
    if(!en)
    {
      reg &= ~CMU_I2SGXCLK_G0CLKEN;
      sys_write32(reg, CMU_I2SG0CLK + 0x4 * id);
      printk("  disable:G%d_CLK\n", id);
      return;
    }
    printk("enable G:%d_clk_src pll:%0x\n", id, i2s_gx_features.v.i2sgx_clk_src);
    printk("   gx_clk_div:%0x\n", i2s_gx_features.v.gx_clk_div);
    printk("     mclk_src:%0x\n", i2s_gx_features.v.mclk_src);
    printk(" b_lr_clk_src:%0x\n", i2s_gx_features.v.b_lr_clk_src);
    printk("     bclk_div:%0x\n", i2s_gx_features.v.bclk_div);
    printk("       lr_div:%0x\n", i2s_gx_features.v.lr_div);
    printk("   lrclk_proc:%0x\n", i2s_gx_features.v.lrclk_proc);
    printk("   i2sclk_pad:%0x\n", i2s_gx_features.v.i2sclk_pad);
    printk("  srd_clk_src:%0x\n", i2s_gx_features.v.srd_clk_src);
    printk("   srd_clk_en:%0x\n", i2s_gx_features.v.srd_clk_en);

    /*i2s gx_clk src*/
    if(i2s_gx_features.v.i2sgx_clk_src)
        reg |= CMU_I2SGXCLK_G0CLKSRC;

    /*I2SGX CLK enable and div*/
    reg |= CMU_I2SGXCLK_G0CLKEN;
    reg &= ~CMU_I2SGXCLK_G0CLKDIV_MASK;
    reg |= CMU_I2SGXCLK_G0CLKDIV(i2s_gx_features.v.gx_clk_div);

    /*I2S_GX0 MCLK SRC*/
    reg &= ~CMU_I2SGXCLK_MCLKSRC_MASK;
    reg |= CMU_I2SGXCLK_MCLKSRC(i2s_gx_features.v.mclk_src);

    /*I2S_GX bclk and  lrclk src*/
    if(i2s_gx_features.v.b_lr_clk_src)
        reg |= CMU_I2SGXCLK_BLRCLKSRC;

    /*bclk  div*/
    reg &= ~CMU_I2SGXCLK_BCLKDIV_MASK;
    reg |= CMU_I2SGXCLK_BCLKDIV(i2s_gx_features.v.bclk_div);

     /*lrclk  div*/
    reg &= ~CMU_I2SGXCLK_LRCLKDIV_MASK;
    reg |= CMU_I2SGXCLK_LRCLKDIV(i2s_gx_features.v.lr_div);

    /*i2s farmat proc*/
    reg &= ~CMU_I2SGXCLK_LRCLKPROC_MASK;
    reg |= CMU_I2SGXCLK_LRCLKPROC(i2s_gx_features.v.lrclk_proc);

    /*I2S_GX MCLK|BCLK|LRCLK OUT TO PIN*/
    if(i2s_gx_features.v.i2sclk_pad)
        reg |= CMU_I2SGXCLK_LRCLKOEN | CMU_I2SGXCLK_BCLKOEN | CMU_I2SGXCLK_MCLKOEN;

    /*I2S_GX SRD CLK SRC*/
    reg &= ~CMU_I2SGXCLK_SRDCLKSRC_MASK;
    reg |= CMU_I2SGXCLK_SRDCLKSRC(i2s_gx_features.v.srd_clk_src);
    /*I2S_GX SRD CLK EN*/
    if(i2s_gx_features.v.srd_clk_en)
    {
      reg |= CMU_I2SGXCLK_SRDCLKEN;
      acts_reset_peripheral(RESET_ID_I2SRX0SRD + id);
    }
    //ref shaohuan demo
    // reg |=  CMU_I2SGXCLK_LRCLKDEBEN | CMU_I2SGXCLK_LRCLKDEBTHRD(0x1) |
    //         CMU_I2SGXCLK_BCLKDEBEN | CMU_I2SGXCLK_BCLKDEBTHRD(0x1);
    sys_write32(reg, CMU_I2SG0CLK + 0x4 * id);
    return;
}

/* @brief Translate the sample rate from KHz to Hz */
uint32_t audio_sr_khz_to_hz(audio_sr_sel_e sr_khz)
{
  uint32_t ret_sample_hz;

    if (!(sr_khz % SAMPLE_RATE_11KHZ)) {
        /* 44.1KHz serials */
    ret_sample_hz = (sr_khz / SAMPLE_RATE_11KHZ) * 11025;
  } else {
      /* 48KHz serials */
    ret_sample_hz = sr_khz * 1000;
  }

  return ret_sample_hz;
}

/* @brief Translate the sample rate from Hz to KHz */
audio_sr_sel_e audio_sr_hz_to_Khz(uint32_t sr_hz)
{
  uint32_t sr_khz;
  if (!(sr_hz % 11025)) {
    sr_khz = (sr_hz / 11025) * SAMPLE_RATE_11KHZ;
  } else {
    sr_khz = sr_hz / 1000;
  }
  return (audio_sr_sel_e)sr_khz;
}

/* @brief Get the audio pll usage info by the pll index */
static int audio_pll_get_usage(a_pll_type_e index, uint8_t *series)
{
  /* AUDIO_PLL0 */
  if (AUDIOPLL_TYPE_0 == index) {
    /* check AUDIO_PLL0 enable or not */
    if ((sys_read32(AUDIO_PLL0_CTL) & (1 << CMU_AUDIOPLL0_CTL_EN)) == 0) {
      /* AUDIO_PLL0 disable */
      *series = 0xFF;
    } else if((sys_read32(AUDIO_PLL0_CTL) & CMU_AUDIOPLL0_CTL_APS0_MASK) >= AUDIOPLLx_APS_LEVEL_FRACTIONAL) {
      /* AUDIO_PLL0 is 48k series */
      *series = AUDIOPLL_48KSR;
    } else {
      /* AUDIO_PLL0 is 44.1k series */
      *series = AUDIOPLL_44KSR;
    }
  } else {
    printk("Invalid AUDIO_PLL type %d", index);
    return -EINVAL;
  }

  //LOG_DBG("use AUDIO_PLL@%d => series:0x%x", index, *series);

  return 0;
}

/* @brief Get the src clock in HZ for the sample rate translation */
int audio_get_pll_sample_rate_dac_fifo0(uint8_t div, uint8_t fir_div,
  uint8_t fir2x_div, uint8_t cic_div, a_pll_type_e index)
{
  uint8_t series, start, end;
  int ret, i;

  ret = audio_pll_get_usage(index, &series);
  if (ret)
    return ret;

  if (AUDIOPLL_48KSR == series) {
    start = 0;
    end = 7;
  } else if (AUDIOPLL_44KSR == series) {
    start = 7;
    end = ARRAY_SIZE(audio_dac_fifo0_pll_selections);
  } else {
    printk("Error series %d", series);
    return -EPERM;
  }

  for (i = start; i < end; i++) {
    if ((audio_dac_fifo0_pll_selections[i].div == div)
      && ((audio_dac_fifo0_pll_selections[i].fir_div) == fir_div)
      && ((audio_dac_fifo0_pll_selections[i].fir2x_div) == fir2x_div)
      && ((audio_dac_fifo0_pll_selections[i].cic_div) == cic_div))  {
      ret = audio_dac_fifo0_pll_selections[i].sr_khz;
      ret = (int)audio_sr_khz_to_hz(ret);
      break;
    }
  }

  if (i == end) {
    printk("Failed to translate sr div:%d fir_div%d fir2x_div:%d cic_div:%d index %d"
      ,div, fir_div, fir2x_div, cic_div, index);
    ret = -EFAULT;
  }

  return ret;
}

/* @brief Get the dac pll setting by specified sample rate */
int audio_get_pll_setting_dac_fifo0(audio_sr_sel_e sr_khz,uint8_t *div,
  uint8_t *fir_div,uint8_t *fir2x_div, uint8_t *cic_div,uint8_t *series)
{
    int i;

  /* FPGA audio_pll main clock is 24Mhz, but the formal chipset is 98.304Mhz */
// #ifdef CONFIG_SOC_SERIES_FALCON_FPGA
//   sr_khz *= 4;
// #endif

    for (i = 0; i < ARRAY_SIZE(audio_dac_fifo0_pll_selections); i++) {
        if (sr_khz == audio_dac_fifo0_pll_selections[i].sr_khz) {
            *div = audio_dac_fifo0_pll_selections[i].div;
            *fir_div = audio_dac_fifo0_pll_selections[i].fir_div;
            *fir2x_div = audio_dac_fifo0_pll_selections[i].fir2x_div;
            *cic_div = audio_dac_fifo0_pll_selections[i].cic_div;
            if (i > 6)
        *series = AUDIOPLL_44KSR;
            else
        *series = AUDIOPLL_48KSR;
            break;
        }
    }

    /* Can not find the corresponding PLL setting */
    if (i == ARRAY_SIZE(audio_dac_fifo0_pll_selections)) {
        printk("Failed to find audio pll setting sr:%d", sr_khz);
        *series = 0xFF;
        return -ENOEXEC;
    }

  //LOG_DBG("sr_khz:%d div:%d, fir_div:%d, fir2x_div:%d, cic_div:%d, series:%d",
    // sr_khz, *div,*fir_div, *fir2x_div, *cic_div, *series);

    return 0;
}

/* @brief Get the src clock in HZ for the sample rate translation */
int audio_get_pll_sample_rate_dac_fifo1(uint8_t tts_root_div, uint8_t fir_div,
  uint8_t fir2x_div, a_pll_type_e index)
{
  uint8_t series, start, end;
  int ret, i;

  ret = audio_pll_get_usage(index, &series);
  if (ret)
    return ret;

  if (AUDIOPLL_48KSR == series) {
    start = 0;
    end = 7;
  } else if (AUDIOPLL_44KSR == series) {
    start = 7;
    end = ARRAY_SIZE(audio_dac_fifo1_pll_selections);
  } else {
    printk("Error series %d", series);
    return -EPERM;
  }

  for (i = start; i < end; i++) {
    if ((audio_dac_fifo1_pll_selections[i].tts_root_div == tts_root_div)
      && ((audio_dac_fifo1_pll_selections[i].fir_div) == fir_div)
      && ((audio_dac_fifo1_pll_selections[i].fir2x_div) == fir2x_div))  {
      ret = audio_dac_fifo1_pll_selections[i].sr_khz;
      ret = (int)audio_sr_khz_to_hz(ret);
      break;
    }
  }

  if (i == end) {
    printk("Failed to translate sr tts_root_div:%d fir_div%d fir2x_div:%d index %d"
      ,tts_root_div, fir_div, fir2x_div, index);
    ret = -EFAULT;
  }

  return ret;
}

/* @brief Get the dac pll setting by specified sample rate */
int audio_get_pll_setting_dac_fifo1(audio_sr_sel_e sr_khz,uint8_t *tts_root_div,
  uint8_t *fir_div,uint8_t *fir2x_div, uint8_t *series)
{
    int i;

  /* FPGA audio_pll main clock is 24Mhz, but the formal chipset is 98.304Mhz */
// #ifdef CONFIG_SOC_SERIES_FALCON_FPGA
//   sr_khz *= 4;
// #endif

    for (i = 0; i < ARRAY_SIZE(audio_dac_fifo1_pll_selections); i++) {
        if (sr_khz == audio_dac_fifo1_pll_selections[i].sr_khz) {
            *tts_root_div = audio_dac_fifo1_pll_selections[i].tts_root_div;
            *fir_div = audio_dac_fifo1_pll_selections[i].fir_div;
            *fir2x_div = audio_dac_fifo1_pll_selections[i].fir2x_div;
            if (i > 6)
              *series = AUDIOPLL_44KSR;
            else
              *series = AUDIOPLL_48KSR;
            break;
        }
    }
  //if main path is 24kfs and below, dac root clk is 12.288M
  if((sys_read32(CMU_DACCLK) & CMU_DACCLK_DACCLKDIV_MASK) == 0x1)
  {
    if (sr_khz > SAMPLE_RATE_24KHZ)//forbidden
      printk("main is 24kfs or below,tts fs can't over 24k\n");
    else//tts path clk is 24kfs and below
      tts_root_div = 0;
  }
    /* Can not find the corresponding PLL setting */
    if (i == ARRAY_SIZE(audio_dac_fifo1_pll_selections)) {
        printk("Failed to find audio pll setting sr:%d", sr_khz);
        *series = 0xFF;
        return -ENOEXEC;
    }

  //LOG_DBG("sr_khz:%d tts_root_div:%d, fir_div:%d, fir2x_div:%d, series:%d",
    // sr_khz, *tts_root_div,*fir_div, *fir2x_div, *series);

    return 0;
}

/* @brief Get the audio pll setting by specified sample rate and mclk*/
int audio_get_pll_setting(audio_sr_sel_e sr_khz, a_mclk_type_e mclk,
  uint8_t *div, uint8_t *fir_div, uint8_t *dmic_div,
  uint8_t *amic_ovfs, uint8_t *dmic_ovfs, uint8_t *series)
{
    uint32_t sr_hz;
    int i;

  /* FPGA audio_pll main clock is 24Mhz, but the formal chipset is 98.304Mhz */
#ifdef CONFIG_SOC_SERIES_FALCON_FPGA
  sr_khz *= 4;
#endif

    sr_hz = audio_sr_khz_to_hz(sr_khz);
    /* calculate the constant clock */
    sr_hz *= mclk;

    for (i = 0; i < ARRAY_SIZE(audio_pll_selections); i++) {
        if (sr_hz == audio_pll_selections[i].pll_clk) {
            *div = audio_pll_selections[i].div;
            *fir_div = audio_pll_selections[i].fir_div;
            *dmic_div = audio_pll_selections[i].dmic_div;
            *amic_ovfs = audio_pll_selections[i].amic_ovfs;
            *dmic_ovfs = audio_pll_selections[i].dmic_ovfs;
            if (i > 7)
              *series = AUDIOPLL_44KSR;
            else
              *series = AUDIOPLL_48KSR;
            break;
        }
    }

    /* Can not find the corresponding PLL setting */
    if (i == ARRAY_SIZE(audio_pll_selections)) {
        printk("Failed to find audio pll setting sr:%d mclk:%d", sr_khz, mclk);
        *div = 0xFF;
        *div = 0xFF;
        *series = 0xFF;
        return -ENOEXEC;
    }

  printk("sr_khz %d sr_hz %d, div %d, fir_div %d, dmic_div %d, amic_ovfs %d ,dmic_ovfs %d\n",
    sr_khz, sr_hz, *div, *fir_div, *dmic_div, *amic_ovfs, *dmic_ovfs);

    return 0;
}

/* @brief Get the audio pll setting by specified sample rate and mclk for i2s*/
int audio_get_pll_setting_i2s(uint16_t sr_khz, a_mclk_type_e mclk,
  uint8_t *div, uint8_t *series)
{
    uint32_t sr_hz = 0;
    int i;
  /* FPGA audio_pll main clock is 24Mhz, but the formal chipset is 98.304Mhz */
#ifdef CONFIG_SOC_SERIES_FALCON_FPGA
  sr_khz *= 4;
#endif

  /* in case of MCLK from internal in slave mode */
  sr_hz = audio_sr_khz_to_hz(sr_khz);

  /* calculate the constant clock */
  sr_hz *= mclk;

  for (i = 0; i < ARRAY_SIZE(audio_i2s_pll_selections); i++) {
      if (sr_hz == audio_i2s_pll_selections[i].pll_clk) {
          *div = audio_i2s_pll_selections[i].clk_div;
          if (i > 10)
            *series = AUDIOPLL_44KSR;
          else
            *series = AUDIOPLL_48KSR;
          break;
      }

  /* Can not find the corresponding PLL setting */
  if (i == ARRAY_SIZE(audio_i2s_pll_selections)) {
      printk("Failed to find audio pll setting sr:%d mclk:%d", sr_khz, mclk);
      *div = 0xFF;
      *series = 0xFF;
      return -ENOEXEC;
    }
  }

  printk("sr_khz %d sr_hz %d, div %d", sr_khz, sr_hz, *div);

    return 0;
}
/* @brief Get the src clock in HZ for the sample rate translation */
int audio_get_pll_sample_rate_spdiftx(uint8_t clk_div, uint8_t main_clk_div,
  uint8_t fir2x_div, a_pll_type_e index)
{
  uint8_t series, start, end;
  int ret, i;

  ret = audio_pll_get_usage(index, &series);
  if (ret)
    return ret;

  if (AUDIOPLL_48KSR == series) {
    start = 0;
    end = 8;
  } else if (AUDIOPLL_44KSR == series) {
    start = 8;
    end = ARRAY_SIZE(audio_spdiftx_pll_selections);
  } else {
    printk("Error series %d", series);
    return -EPERM;
  }

  for (i = start; i < end; i++) {
    if ((audio_spdiftx_pll_selections[i].clk_div == clk_div)
      && ((audio_spdiftx_pll_selections[i].main_clk_div) == main_clk_div))  {
      ret = audio_spdiftx_pll_selections[i].sr_khz;
      ret = (int)audio_sr_khz_to_hz(ret);
      break;
    }
  }

  if (i == end) {
    printk("Failed to translate sr clk_div:%d main_clk_div%d index %d"
      ,clk_div, main_clk_div, index);
    ret = -EFAULT;
  }

  return ret;
}

/* @brief Get the audio pll setting by specified sample rate and mclk for spdif_tx*/
int audio_get_pll_setting_spdiftx(uint16_t sr_khz,
  uint8_t *clk_div, uint8_t *main_clk_div, uint8_t *series)
{
    int i;

  /* FPGA audio_pll main clock is 24Mhz, but the formal chipset is 98.304Mhz */
#ifdef CONFIG_SOC_SERIES_FALCON_FPGA
  sr_khz *= 4;
#endif

    for (i = 0; i < ARRAY_SIZE(audio_spdiftx_pll_selections); i++) {
        if (sr_khz == audio_spdiftx_pll_selections[i].sr_khz) {
            *clk_div = audio_spdiftx_pll_selections[i].clk_div;
            *main_clk_div = audio_spdiftx_pll_selections[i].main_clk_div;
            if (i > 7)
              *series = AUDIOPLL_44KSR;
            else
              *series = AUDIOPLL_48KSR;
            break;
        }
    }

    /* Can not find the corresponding PLL setting */
    if (i == ARRAY_SIZE(audio_spdiftx_pll_selections)) {
        printk("Failed to find audio pll setting sr:%d", sr_khz);
        *series = 0xFF;
        return -ENOEXEC;
    }

  printk("sr_khz:%d clk_div:%d, main_clk_div:%d, series:%d\n",
    sr_khz, *clk_div, *main_clk_div, *series);

    return 0;
}

/* @brief Get the audio pll aps by specified pll index */
int audio_pll_get_aps(a_pll_type_e index, audio_aps_mode_e aps_mode)
{
  uint32_t reg = -1;

  if (AUDIOPLL_TYPE_0 == index) {
    if ((sys_read32(AUDIO_PLL0_CTL) & (1 << CMU_AUDIOPLL0_CTL_EN)) == 0) {
      printk("AUDIO_PLL0 is not enable yet");
      return -EPERM;
    }
    reg = sys_read32(AUDIO_PLL0_CTL) & CMU_AUDIOPLL0_CTL_APS0_MASK;
    if (reg >= AUDIOPLLx_APS_LEVEL_FRACTIONAL) {
      /* 48KHz sample rate seires */
      reg -= AUDIOPLLx_APS_LEVEL_FRACTIONAL;
    }
  } else {
    printk("Invalid AUDIO_PLL type %d", index);
    return -EINVAL;
  }

  return reg;
}

/* @brief Set the audio pll aps by specified pll index */
int audio_pll_set_aps(a_pll_type_e index, audio_aps_mode_e aps_mode,
                        audio_aps_level_e level)
{
  uint32_t reg;
  if(aps_mode == APS_INTEGER){
      if (level > APS_LEVEL_8) {
      printk("Invalid APS level setting %d", level);
      return -EINVAL;
    }
  }else{
    if (level > APS_LEVEL_32) {
      printk("Invalid APS level setting %d", level);
      return -EINVAL;
    }
  }
  if (AUDIOPLL_TYPE_0 == index) {
    #if AUDIOPLL0_FROM_EXTCLK_EN
      LOG_ERR("EXCLK can't seting pll0 APS\n");
      return -EINVAL;
    #endif
    if ((sys_read32(AUDIO_PLL0_CTL) & (1 << CMU_AUDIOPLL0_CTL_EN)) == 0) {
      printk("AUDIO_PLL0 is not enable");
      return -EPERM;
    }
    reg = sys_read32(AUDIO_PLL0_CTL);
    #ifdef AUDIOPLLx_APS_FRACTIONAL_EN
    reg |= CMU_AUDIOPLL0_CTL_AUDPLL_MODE;
    #endif
    if ((reg  & CMU_AUDIOPLL0_CTL_APS0_MASK) >= AUDIOPLLx_APS_LEVEL_FRACTIONAL) /* 48KHz sample rate seires */
      level += AUDIOPLLx_APS_LEVEL_FRACTIONAL;
    reg &= ~CMU_AUDIOPLL0_CTL_APS0_MASK;
    sys_write32(reg | CMU_AUDIOPLL0_CTL_APS0(level), AUDIO_PLL0_CTL);
  } else {
    printk("Invalid AUDIO_PLL type %d", index);
    return -EINVAL;
  }
  return 0;
}

/* @brief Get the pll clock in HZ for the sample rate translation */
int audio_get_pll_sample_rate(a_mclk_type_e mclk, uint8_t div, uint8_t fir_div,
             uint8_t dmic_div, uint8_t amic_ovfs, uint8_t dmic_ovfs, a_pll_type_e index)
{
  uint8_t series, start, end;
  int ret, i;

  ret = audio_pll_get_usage(index, &series);
  if (ret)
    return ret;

  if (AUDIOPLL_48KSR == series) {
    start = 0;
    end = 8;
  } else if (AUDIOPLL_44KSR == series) {
    start = 8;
    end = ARRAY_SIZE(audio_pll_selections);
  } else {
    printk("Error series %d", series);
    return -EPERM;
  }

  for (i = start; i < end; i++) {
    if ((audio_pll_selections[i].div == div)
      && (audio_pll_selections[i].fir_div) == fir_div
      && (audio_pll_selections[i].dmic_div) == dmic_div
      && (audio_pll_selections[i].amic_ovfs) == amic_ovfs
      && (audio_pll_selections[i].dmic_ovfs) == dmic_ovfs){
      ret = audio_pll_selections[i].pll_clk / mclk;
      ret = (int)audio_sr_hz_to_Khz(ret);
      break;
    }
  }

  if (i == end) {
    printk("div %d, fir_div %d, dmic_div %d, amic_ovfs %d ,dmic_ovfs %d\n",
            div, fir_div, dmic_div, amic_ovfs, dmic_ovfs);

    ret = -EFAULT;
  }

  return ret;
}

/* @brief Get the pll clock in HZ for the sample rate translation for i2s */
int audio_get_pll_sample_rate_i2s(a_mclk_type_e mclk, uint8_t clk_div, a_pll_type_e index)
{
  uint8_t series, start, end;
  int ret, i;

  ret = audio_pll_get_usage(index, &series);
  if (ret)
    return ret;

  if (AUDIOPLL_48KSR == series) {
    start = 0;
    end = 11;
  } else if (AUDIOPLL_44KSR == series) {
    start = 11;
    end = ARRAY_SIZE(audio_i2s_pll_selections);
  } else {
    printk("Error series %d", series);
    return -EPERM;
  }

  for (i = start; i < end; i++) {
    if (audio_i2s_pll_selections[i].clk_div == clk_div) {
      ret = audio_i2s_pll_selections[i].pll_clk / mclk;
      /* 235.2kfs is not divisible by 11025 */
      if (235200 == ret)
        ret = 235;
      else
        ret = (int)audio_sr_hz_to_Khz(ret);
      break;
    }
  }

  if (i == end) {
    LOG_ERR("Failed to translate sr clk_div%d pll_index:%d",
          clk_div, index);
    ret = -EFAULT;
  }

  return ret;
}

/* @brief audio pll set */
void audio_pll_set(a_pll_type_e index, a_pll_series_e series)
{
  uint32_t reg;
  if (AUDIOPLL_TYPE_0 == index) {
    #ifdef  AUDIOPLLx_APS_FRACTIONAL_EN
      sys_write32(AUDIOPLLx_DEBUG_FRACTIONAL, AUDIOPLL0_DEBUG);
    #endif
    /* Enable AUDIO_PLL0 */
    reg = sys_read32(AUDIO_PLL0_CTL) & (~CMU_AUDIOPLL0_CTL_APS0_MASK);
    reg |= (1 << CMU_AUDIOPLL0_CTL_EN);
    #ifdef  AUDIOPLLx_APS_FRACTIONAL_EN
    reg |= CMU_AUDIOPLL0_CTL_AUDPLL_MODE;
    #endif
    #if AUDIOPLL0_FROM_EXTCLK_EN
      reg |= CMU_AUDIOPLL0_CTL_APS0(AUDIOPLL0_EXTCLK_APS);
    #else
      if (AUDIOPLL_44KSR == series)
        reg |= (ASDUDPLLx_APS_44K_INIT << CMU_AUDIOPLL0_CTL_APS0_SHIFT);
      else
        reg |= (ASDUDPLLx_APS_48K_INIT << CMU_AUDIOPLL0_CTL_APS0_SHIFT);
    #endif
    sys_write32(reg, AUDIO_PLL0_CTL);
    ++audiopll0_refcount;

    //LOG_DBG("AUDIO_PLL0_CTL - 0x%x", sys_read32(AUDIO_PLL0_CTL));
  } 
}

/* @brief unset audio pll */
void audio_pll_unset(a_pll_type_e index)
{
  if (AUDIOPLL_TYPE_0 == index) {
    --audiopll0_refcount;
    if (!audiopll0_refcount)
      sys_write32(0, AUDIO_PLL0_CTL);
  }
}

/* @brief Check and config the audio pll */
int audio_pll_check_config(a_pll_series_e series, uint8_t *index)
{
  int ret;
  uint8_t get_series, pll_index = 0xFF;
  ret = audio_pll_get_usage(AUDIOPLL_TYPE_0, &get_series);
  if (ret) {
    LOG_ERR("Get AUDIO_PLL0 error %d\n", ret);
    return ret;
  }
  pll_index = AUDIOPLL_TYPE_0;

  *index = pll_index;
  printk("pll_index:%d, series:%d\n",pll_index, series);
  audio_pll_set(pll_index, series);

  return 0;
}


/**
 * struct phy_srd_drv_data
 * @brief The software related data that used by physical srd driver.
 */
struct phy_srd_drv_data {
    phy_srd_channel_t srd_ch[SRD_CH_NUM_MAX]; /* dac channels infomation */
    srd_user_type_e user_type; /* The sample rate setting refer to enum audio_sr_sel_e */
};

/**
 * struct phy_dac_config_data
 * @brief The hardware related data that used by physical srd driver.
 */
struct phy_srd_config_data {
    uint32_t srdx_ctl_reg_base;
    uint32_t srdx_sta_reg_base;
    void (*irq_config)(void); /* IRQ configuration function */
};

/* @brief  Reset the I2S FIFO */
static void i2s_fifo_reset(srd_user_type_e srd_user_type)
{
    uint32_t fifo_ctl_reg;
    switch (srd_user_type)
    {
    case SRD_USER_TYPE_I2STX0:
      fifo_ctl_reg = sys_read32(AUDIO_I2STX0_FIFO_REG_BASE);
      fifo_ctl_reg &= ~I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2STX0_FIFO_REG_BASE);
      fifo_ctl_reg |= I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2STX0_FIFO_REG_BASE);
      break;
    case SRD_USER_TYPE_I2STX1:
      fifo_ctl_reg = sys_read32(AUDIO_I2STX1_FIFO_REG_BASE);
      fifo_ctl_reg &= ~I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2STX1_FIFO_REG_BASE);
      fifo_ctl_reg |= I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2STX1_FIFO_REG_BASE);
      break;
    case SRD_USER_TYPE_I2SRX0:
      fifo_ctl_reg = sys_read32(AUDIO_I2SRX0_FIFO_REG_BASE);
      fifo_ctl_reg &= ~I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2SRX0_FIFO_REG_BASE);
      fifo_ctl_reg |= I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2SRX0_FIFO_REG_BASE);
      break;
    case SRD_USER_TYPE_I2SRX1:
      fifo_ctl_reg = sys_read32(AUDIO_I2SRX1_FIFO_REG_BASE);
      fifo_ctl_reg &= ~I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2SRX1_FIFO_REG_BASE);
      fifo_ctl_reg |= I2S_CTL_RXEN;
      sys_write32(fifo_ctl_reg, AUDIO_I2SRX1_FIFO_REG_BASE);
      break;
    default:
      printk("No reset required\n");
      break;
    }
    return;
}

static int i2sgx_srd_cfg(a_i2sclk_id_e id , uint8_t srd_th,
          audio_i2s_srd_period_e period, bool irq_en, bool mute)
{
    uint32_t reg = 0;

    reg |= I2SRDX_CTL_SENDCPU_INTEN;
    reg |= (I2SRDX_CTL_SRD_TH(srd_th & 0x7)
            | I2SRDX_CTL_CHW_TH(I2SRX_CHW_TH_DEFAULT & 0x3)
            | I2SRDX_CTL_CNT_TIM(period));

    if (irq_en)
        reg |= I2SRDX_CTL_TO_IE | I2SRDX_CTL_SRC_IE | I2SRDX_CTL_CHW_IE;

    if (mute)
        reg |= I2SRDX_CTL_TO_MUTE | I2SRDX_CTL_SRC_MUTE | I2SRDX_CTL_CHW_MUTE;

    /* enable slave mode sample rate detect */
    reg |= I2SRDX_CTL_SRD_EN;
    sys_write32(reg, AUDIO_I2SRDx_CTL_REG_BASE + 0x80 *id);

    return 0;
}

void i2sgx_srd_init(phy_srd_channel_t *srd_config, a_i2sclk_id_e id,
                  bool en, srd_user_type_e srd_user_type)
{
  struct device *srd_dev = (struct device *)device_get_binding("I2S_SRD");
  if(srd_dev == NULL)
  {
    printk("I2S_SRD device not found\n");
    return;
  }

  struct phy_srd_drv_data *data = srd_dev->data;
  printk("user srd id:%d,dev_name:%s,srd_user_type:%d\n", id,
                                srd_dev->name, srd_user_type);
  data->srd_ch[id].srd_callback = srd_config->srd_callback;
  data->srd_ch[id].cb_data = srd_config->cb_data;
  data->user_type = srd_user_type;
  i2sgx_srd_cfg(id, I2SRX_SRD_TH_DEFAULT, I2S_SRD_4LRCLK, en, false);
  return;
}

/* @brief I2SRX in slave mode handle sample rate detect change */
static void i2sgx_srd_fs_change(phy_srd_channel_t *config,
            uint32_t srd_sta_reg, srd_user_type_e srd_user_type)
{
    uint16_t cnt =0;
    uint32_t fs = 0;
    audio_sr_sel_e sr = 0;
    LOG_WRN("srd_sta_reg:0x%x", srd_sta_reg);
    cnt = ((srd_sta_reg) & I2SRDX_STA_SRC_CNT_MASK) >>I2SRDX_STA_SRC_CNT_SHIFT;

    /* CNT = SRD_CLK / LRCLK and SRD_CLK uses HOSC which is a 32MHz clock source*/
    if(cnt != 0)
      fs = MHZ(CONFIG_HOSC_CLK_MHZ) / cnt;

    /* Allow a 1% deviation */
    if ((fs > 7920) && (fs < 8080)) { /* 8kfs */
        sr = SAMPLE_RATE_8KHZ;
    } else if ((fs > 10915) && (fs < 11135)) { /* 11.025kfs */
        sr = SAMPLE_RATE_11KHZ;
    } else if ((fs > 11880) && (fs < 12120)) { /* 12kfs */
        sr = SAMPLE_RATE_12KHZ;
    } else if ((fs > 15840) && (fs < 16160)) { /* 16kfs */
        sr = SAMPLE_RATE_16KHZ;
    } else if ((fs > 21830) && (fs < 22270)) { /* 22.05kfs */
        sr = SAMPLE_RATE_22KHZ;
    } else if ((fs > 23760) && (fs < 24240)) { /* 24kfs */
        sr = SAMPLE_RATE_24KHZ;
    } else if ((fs > 31680) && (fs < 32320)) { /* 32kfs */
        sr = SAMPLE_RATE_32KHZ;
    } else if ((fs > 43659) && (fs < 44541)) { /* 44.1kfs */
        sr = SAMPLE_RATE_44KHZ;
    } else if ((fs > 47520) && (fs < 48480)) { /* 48kfs */
        sr = SAMPLE_RATE_48KHZ;
    } else if ((fs > 63360) && (fs < 64640)) { /* 64kfs */
        sr = SAMPLE_RATE_64KHZ;
    } else if ((fs > 87318) && (fs < 89082)) { /* 88.2kfs */
        sr = SAMPLE_RATE_88KHZ;
    } else if ((fs > 95040) && (fs < 96960)) { /* 96kfs */
        sr = SAMPLE_RATE_96KHZ;
    } else if ((fs > 174636) && (fs < 178164)) { /* 176.4kfs */
        sr = SAMPLE_RATE_176KHZ;
    } else if((fs > 190080) && (fs < 193920)) { /* 192kfs */
        sr = SAMPLE_RATE_192KHZ;
    } else if((fs > 390000) && (fs < 393000)) { /* 384 fs*/
        sr = SAMPLE_RATE_384KHZ;
    } else {
      LOG_WRN("Invalid sample rate %d", fs);
        return ;
    }

    LOG_WRN("Detect new sample rate %d -> %d", fs, sr);
    i2s_fifo_reset(srd_user_type);
    /* FIXME: If not do the fifo reset, the left and right channel will exchange probably. */
    if (config->srd_callback)
        config->srd_callback(config->cb_data, I2SGX_SRD_FS_CHANGE, (void *)&sr);
    return;
}

// /* @brief I2SRX SRD width length change operation */
static void i2sgx_srd_wl_change(phy_srd_channel_t *config, uint32_t srd_sta_reg)
{
  uint16_t srd_wl;
  printk("srd_sta_reg:0x%x", srd_sta_reg);
  srd_wl = (srd_sta_reg) & I2SRDX_STA_CHW_CNT_MASK;
  if (config->srd_callback)
    config->srd_callback(config->cb_data, I2SGX_SRD_WL_CHANGE, (void *)&srd_wl);
  return;
}

static void phy_i2sgx_srd_isr(const void *arg)
{
    struct device *dev = (struct device *)arg;
    struct phy_srd_drv_data *data = dev->data;
    const struct phy_srd_config_data *config = dev->config;
    uint32_t reg_sta[4],reg_ctl[4];
    uint8_t i;
    /* CNT of LRCLK which sampling by SRC_CLK */
    for (i = 0; i < 4; i++)
    {
      reg_ctl[i] = sys_read32(config->srdx_ctl_reg_base + 0x80 *i);
      reg_sta[i] = sys_read32(config->srdx_sta_reg_base + 0x80 *i);
      LOG_WRN("srd reg_sta ctl 0x%x ,reg_sta 0x%x", reg_ctl[i], reg_sta[i]);

      /* Sample rate detection timeout irq pending */
      if (reg_sta[i] & I2SRDX_STA_TO_PD) {
          sys_write32(sys_read32(AUDIO_I2SRDx_STA_REG_BASE + 0x80 * i) |
                  I2SRDX_STA_TO_PD, (AUDIO_I2SRDx_STA_REG_BASE + 0x80 *i));
              // printk("SRD_TIMEOUT id==%d\n",i);
          if (data->srd_ch[i].srd_callback)
              data->srd_ch[i].srd_callback(data->srd_ch[i].cb_data, I2SGX_SRD_TIMEOUT, NULL);
      }

      /* Sample rate changed detection irq pending */
      if (reg_sta[i] & I2SRDX_STA_SRC_PD) {
          sys_write32(sys_read32(AUDIO_I2SRDx_STA_REG_BASE + 0x80 * i) |
                  I2SRDX_STA_SRC_PD, (AUDIO_I2SRDx_STA_REG_BASE + 0x80 * i));

          i2sgx_srd_fs_change(&(data->srd_ch[i]), reg_sta[i], data->user_type);
          LOG_WRN("fs_change id=====%d\n",i);
      }

      /* Channel width change irq pending */
      if (reg_sta[i] & I2SRDX_STA_CHW_PD) {
          sys_write32(sys_read32(AUDIO_I2SRDx_STA_REG_BASE + 0x80 * i) |
                  I2SRDX_STA_CHW_PD, (AUDIO_I2SRDx_STA_REG_BASE + 0x80 * i));
          i2sgx_srd_wl_change(&(data->srd_ch[i]), reg_sta[i]);
          LOG_WRN("wl_change id==%d\n",i);
      }
    }
    return;
}

static void phy_i2sgx_srd_irq_config(void);
/* physical srd driver data */
static struct phy_srd_drv_data phy_srd_drv_data0;

/* physical dac config data */
static const struct phy_srd_config_data phy_srd_config_data0 = {
    .srdx_ctl_reg_base = AUDIO_I2SRDx_CTL_REG_BASE,
    .srdx_sta_reg_base = AUDIO_I2SRDx_STA_REG_BASE,
    .irq_config = phy_i2sgx_srd_irq_config,
};

/* physical dac initialization */
static int phy_srd_init(const struct device *dev)
{
    const struct phy_srd_config_data *cfg = dev->config;
    struct phy_srd_drv_data *data = dev->data;

    #if AUDIOPLL0_FROM_EXTCLK_EN
    sys_write32(sys_read32(AUDIO_PLL0_CTL) | CMU_AUDIOPLL0_SRC_EN |
              CMU_AUDIOPLL0_BCLKSRC(AUDIOPLL0_EXTCLK_SRC),
              AUDIO_PLL0_CTL);
    /* Set the I2S0 clock source to external clock */
    sys_write32(sys_read32(CMU_I2SG0CLK + 0x4 * (AUDIOPLL0_EXTCLK_SRC -1)) |
      CMU_I2SGXCLK_BLRCLKSRC, CMU_I2SG0CLK + 0x4 * (AUDIOPLL0_EXTCLK_SRC -1));
    #endif
    memset(data, 0, sizeof(struct phy_srd_drv_data));

    if (cfg->irq_config)
        cfg->irq_config();

    printk("i2s srd init successfully\n");
    return 0;
}

DEVICE_DEFINE(i2s_srd, "I2S_SRD", phy_srd_init, NULL,
      &phy_srd_drv_data0, &phy_srd_config_data0,
      POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, NULL);

static void phy_i2sgx_srd_irq_config(void)
{

  IRQ_CONNECT(IRQ_ID_I2S, CONFIG_AUDIO_I2STX_0_IRQ_PRI,
          phy_i2sgx_srd_isr,
          DEVICE_GET(i2s_srd), 0);
  irq_enable(IRQ_ID_I2S);
  return;
}
