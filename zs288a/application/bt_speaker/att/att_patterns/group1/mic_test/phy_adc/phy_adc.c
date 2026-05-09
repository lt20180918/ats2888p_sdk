#include "soc_common.h"
#include "phy_adc.h"
#define ADC_CHx_DIGCTL_REG(base, x)        ((uint32_t)&((base)->ch0_digctl)+ ((x) << 2))
#define ADC_CHx_GAIN_REG(base, x)          ((uint32_t)&((base)->ch0_gain) + ((x) << 2))
#define ADCx_CTL_REG(base, x)              ((uint32_t)&((base)->adc0_ctl) + ((x) << 3))
#define ADCx_BIAS_REG(base, x)             ((uint32_t)&((base)->adc0_bias) + ((x) << 3))
#define ADCx_ANA_GAIN_CTL_REG(base, x)     ((uint32_t)&((base)->adc0_ana_gain_ctl) + ((x) << 2))
/***************************************************************************************************
 * ADC FEATURES CONGIURATION
 */
#define ADC_FIFO_MAX_NUMBER                                    (1)

#define ADC_FIFO_MAX_DRQ_LEVEL                                 (32)
#define ADC_FIFO_DRQ_LEVEL_DEFAULT                             (8) /* 8 level */

#define ADC_OSR_DEFAULT                                        (2) /* ADC_OVFS 128fs */

#define ADC_DIGITAL_CH_GAIN_MAX                                (0x28f)
#define ADC_DIGITAL_DMIC_GAIN_MAX                              (0x7)

#define ADC_FEEDBACK_RES_INVALID                               (0xFF) /* invalid ADC feedback resistor */

#define ADC_MAX_CHANNELS_NUMBER                                (2) /* max ADC channels number */

#define ADC_HPF_HIGH_FREQ_HZ                                   (500) /* 500Hz for high frequency */

#define ADC_HPF_FAST_STABLE_MS                                 (10) /* 10 milliseconds for HFP fast stable */

#define ADC_FAST_CAP_CHARGE_TIME_MS                            (80) /* 80 milliseconds for CAP charging */

#define ADC_LDO_CAPACITOR_CHARGE_TIME_MS                       (5) /* Wait time for ADC input capacitor charge full */

#define CONFIG_AUDIO_ADC_0_DRSET                               (0)

#define ADC_BIAS_CONFIG                         0x3B7A76DB
#define ADC_COMx_MASK                           0x00000ffc
#define ADC_COMx_CONFIG                         0x00000c20

#define VOL_DB_TO_INDEX(x)                      ((x+374)/ 375)

/**
 * Audio ADC0 VMIC0_VOL output voltage selection.
 *   - 0x0: 1.1v
 *   - 0x1: 1.2v
 *   - 0x2: 1.3v
 *   - 0x3: 1.4v
 *   - 0x4: 1.5v
 *   - 0x5: 1.6v
 *   - 0x6: 1.7v
 *   - 0x7: 1.8v
 */
#define CONFIG_AUDIO_ADC_0_VMIC0_VOLTAGE          (0x7)

/**
 * enum a_att_adc_ch_e
 * @beief ADC channels selection
 */
typedef enum {
    ADC_CHANNEL_0 = 0,
    ADC_CHANNEL_1,
    ADC_CHANNEL_2,
    ADC_CHANNEL_3,
} a_att_adc_ch_e;

typedef enum {
    ADC_AMIC = 0, /* analog mic */
    ADC_DMIC /* digital mic */
} a_att_adc_ch_type_e;

/**
 * enum a_adc_fir_e
 * @brief ADC frequency response (FIR) mode selection
 */
typedef enum {
    ADC_FIR_MODE_A = 0,
    ADC_FIR_MODE_B,
    ADC_FIR_MODE_C,
    ADC_FIR_MODE_D
} a_adc_fir_e;

/**
 * enum a_adc_ovfs_e
 * @brief ADC CIC over sample rate selection
 */
typedef enum {
    ADC_OVFS_64FS = 0,
    ADC_OVFS_96FS,
    ADC_OVFS_128FS,
    ADC_OVFS_192FS,
    ADC_OVFS_256FS,
    ADC_OVFS_384FS,
    ADC_OVFS_512FS,
    ADC_OVFS_768FS
} a_adc_ovfs_e;

struct adc_amic_aux_gain_setting {
    int16_t gain;
    uint8_t darsel;
    uint8_t input_ics;
};

struct adc_dmic_gain_setting {
    int16_t gain;
    uint8_t dmic_pre_gain;
    uint8_t digital_gain;
};

struct adc_mic_dgain_setting {
    int16_t gain;
    uint8_t sgain:4;
    uint8_t fgain:4;
};

struct adc_clk_setting {
    uint8_t sample_rate;
    uint8_t div;
    uint8_t fir_div;
    uint8_t dmic_div;
    uint8_t amic_ovfs;
    uint8_t dmic_ovfs;
};

/**
 * @struct acts_audio_adc
 * @brief ADC controller hardware register
 */
struct att_audio_adc {
  volatile uint32_t adc_digctl;    /* ADC digital control */
    volatile uint32_t ch0_digctl;    /* channel0 digital control */
    volatile uint32_t ch1_digctl;    /* channel1 digital control */
    volatile uint32_t ch2_digctl;    /* channel2 digital control */
    volatile uint32_t ch3_digctl;    /* channel3 digital control */
    volatile uint32_t ch0_gain;        /* channel0 gain control */
    volatile uint32_t ch1_gain;        /* channel1 gain control */
    volatile uint32_t ch2_gain;        /* channel2 gain control */
    volatile uint32_t ch3_gain;        /* channel3 gain control */
    volatile uint32_t fifoctl;      /* ADC fifo control */
    volatile uint32_t stat;        /* ADC stat */
    volatile uint32_t fifo0_dat;    /* ADC FIFO0 data */
    volatile uint32_t hw_trigger_ctl;  /* ADC HW trigger ADC control */
    volatile uint32_t adc0_ctl;      /* ADC0 control */
    volatile uint32_t adc0_bias;    /* ADC0 bias */
    volatile uint32_t adc1_ctl;      /* ADC1 control */
    volatile uint32_t adc1_bias;    /* ADC1 bias */
    volatile uint32_t adc2_ctl;      /* ADC2 control */
    volatile uint32_t adc2_bias;    /* ADC2 bias */
    volatile uint32_t adc3_ctl;      /* ADC3 control */
    volatile uint32_t adc3_bias;    /* ADC3 bias */
    volatile uint32_t adc_com0_ctl;    /* ADC com0 */
    volatile uint32_t adc_com1_ctl;    /* ADC com1 */
    volatile uint32_t vmic_ctl;        /* VMIC control */
    volatile uint32_t ref_ldo_ctl;    /* ADC reference LDO control */
};

static const struct adc_clk_setting adc_clk_mapping[] = {
    {SAMPLE_RATE_96KHZ, 0, 0, 0, 0, 0},
    {SAMPLE_RATE_48KHZ, 1, 0, 1, 2, 0},
    {SAMPLE_RATE_44KHZ, 1, 0, 1, 2, 0},
    {SAMPLE_RATE_32KHZ, 0, 2, 3, 3, 1},
    {SAMPLE_RATE_24KHZ, 0, 3, 3, 4, 2},
    {SAMPLE_RATE_16KHZ, 1, 2, 1, 5, 3},
    {SAMPLE_RATE_12KHZ, 1, 3, 1, 6, 4},
    {SAMPLE_RATE_8KHZ,  3, 2, 0, 7, 5},
};


/* @brief  Get the ADC controller base address */
static inline struct att_audio_adc *_att_get_adc_reg_base(void)
{
    return (struct att_audio_adc *)AUDIO_ADC_REG_BASE;
}


/* @brief AUDIO LDO initialization */
static void _att_adc_ldo_enable(void)
{
  uint32_t reg = sys_read32(ADC_REF_LDO_CTL);
    /* set the AUDIO LDO output voltage */
  sys_write32(0x002d2973, ADC_REF_LDO_CTL);
  mdelay(1);//1ms
  sys_write32(0x002d2971, ADC_REF_LDO_CTL);
  return;
}

static void _att_adc_ldo_disable(void)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->ref_ldo_ctl;

    reg &= ~ADC_REF_LDO_CTL_AULDO_EN_MASK;
    adc_reg->ref_ldo_ctl = reg;
}

static void _att_adc_vmic_ctl_enable(void)
{
  struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
  uint32_t reg;

  reg &= ~ADC_VMIC_CTL_VMIC0_EN_MASK;
  reg |= ADC_VMIC_CTL_VMIC0_EN(0x3);
  reg &= ~ADC_VMIC_CTL_VMIC0_VOL_MASK;
  reg |= ADC_VMIC_CTL_VMIC0_VOL(CONFIG_AUDIO_ADC_0_VMIC0_VOLTAGE);

  adc_reg->vmic_ctl = reg;
  return;
}

/* @brief audio pll set */
static void _att_audio_pll_set(a_pll_type_e index, a_pll_series_e series, a_pll_mode_e pll_mode)
{
  uint32_t reg;

    /* Enable AUDIO_PLL0 */
    reg = sys_read32(AUDIO_PLL0_CTL) & (~CMU_AUDIOPLL0_CTL_APS0_MASK);
    reg |= (1 << CMU_AUDIOPLL0_CTL_EN);

    if(AUDIOPLL_INTEGER_N == pll_mode){
        sys_write32(AUDIOPLLx_DEBUG_INTEGER, AUDIO_PLL0_DEBUG);
        reg &= ~CMU_AUDIOPLL0_CTL_MODE_F;
        if (AUDIOPLL_44KSR == series){
            reg |= (ASDUDPLLx_APS_44K_INIT << CMU_AUDIOPLL0_CTL_APS0_SHIFT);
        }else{
            reg |= (ASDUDPLLx_APS_48K_INIT << CMU_AUDIOPLL0_CTL_APS0_SHIFT);
        }
    }else{
        sys_write32(AUDIOPLLx_DEBUG_FRACTIONAL, AUDIO_PLL0_DEBUG);
        reg |= CMU_AUDIOPLL0_CTL_MODE_F;
        if (AUDIOPLL_44KSR == series){
            reg |= (ASDUDPLLx_APS_44K_INIT << CMU_AUDIOPLL0_CTL_APS0_SHIFT);
        }else{
            reg |= (ASDUDPLLx_APS_48K_INIT << CMU_AUDIOPLL0_CTL_APS0_SHIFT);
        }
        
    }
    sys_write32(reg, AUDIO_PLL0_CTL);

    //att_buf_printf("AUDIO_PLL0_CTL - 0x%x\n", sys_read32(AUDIO_PLL0_CTL));
    //att_buf_printf("AUDIOPLL_DEBUG - 0x%x\n", sys_read32(AUDIOPLL_DEBUG));
}

/* @brief ADC sample rate config */
static int _att_adc_sample_rate_set(audio_sr_sel_e sr_khz)
{
  struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
  uint8_t div, fir_div, dmic_div, amic_ovfs, dmic_ovfs;
  uint32_t reg;
  uint8_t i;

  for (i = 0; i < ARRAY_SIZE(adc_clk_mapping); i++) {
    if (sr_khz == adc_clk_mapping[i].sample_rate) {
      div = adc_clk_mapping[i].div;
      fir_div = adc_clk_mapping[i].fir_div;
      dmic_div = adc_clk_mapping[i].dmic_div;
      amic_ovfs = adc_clk_mapping[i].amic_ovfs;
      dmic_ovfs = adc_clk_mapping[i].dmic_ovfs;
    }
  }

     /* set audiopll */
    _att_audio_pll_set(AUDIOPLL_TYPE_0, AUDIOPLL_48KSR, AUDIOPLL_FRACTIONAL_N);

    reg = sys_read32(CMU_ADCCLK) & ~(CMU_ADCCLK_FIRCLKDIV_MASK |
            CMU_ADCCLK_ADCCLKDIV_MASK);
    /* Select pll0 or pll1 */
    reg &= ~(0x1 << CMU_ADCCLK_ADCCLKSRC);
    reg |= (0 & 0x1) << CMU_ADCCLK_ADCCLKSRC;
    /*设置adc和adc fir分屏*/
    reg |= (CMU_ADCCLK_ADCCLKDIV(div)) | (CMU_ADCCLK_FIRCLKDIV(fir_div));
    /*dmic div,amic div由内部实现*/
    sys_write32(sys_read32(CMU_DMICCLK) | CMU_DMICCLK_DMICOVFS(dmic_div), CMU_DMICCLK);

    /* AMIC CIC OVER SAMPLE  RATE SELECT */
    adc_reg->adc_digctl &= ~ADC_DIGCTL_AMIC_OVFS_MASK;
    adc_reg->adc_digctl |= ADC_DIGCTL_AMIC_OVFS(amic_ovfs);
    /* DMIC CIC OVER SAMPLE  RATE SELECT */
    adc_reg->adc_digctl &= ~ADC_DIGCTL_DMIC_OVFS_MASK;
    adc_reg->adc_digctl |= ADC_DIGCTL_DMIC_OVFS(dmic_ovfs);

    sys_write32(reg, CMU_ADCCLK);

    return 0;
}

/* @brief Translate the AMIC/AUX gain from dB fromat to hardware register value */
static int _att_adc_aux_amic_gain_translate(int16_t ch_gain,
              uint8_t *a_gain, int16_t *dig_gain)
{
  int16_t d_val;
  uint8_t a_val = 0;
  d_val = *dig_gain;
  switch (CONFIG_AUDIO_ADC_0_DRSET) {
    case 1:
      if (ch_gain >= 240){
        d_val = ch_gain-240;
        a_val = 3;
      }else if (ch_gain >= 180){
        d_val = ch_gain-180;
        a_val = 4;
      }else if (ch_gain >= 120){
        d_val = ch_gain-120;
        a_val = 5;
      }else if (ch_gain >= 60){
        d_val = ch_gain-60;
        a_val = 6;
      }else{
        d_val = ch_gain;
        a_val =7;
      }
        break;
    case 0:
      if (ch_gain >= 180){
        d_val = ch_gain-180;
        a_val = 3;
      }else if (ch_gain >= 120){
        d_val = ch_gain-120;
        a_val = 4;
      }else if (ch_gain >= 60){
        d_val = ch_gain-60;
        a_val = 5;
      }else if (ch_gain >= 0){
        d_val = ch_gain;
        a_val = 6;
      }else{
        d_val = ch_gain + 60;
        a_val =7;
      }
      break;
    default:
        att_buf_printf("DARSEL config err");
        break;
  }
  d_val = VOL_DB_TO_INDEX(d_val * 100);
  if (d_val > 0)
    d_val = d_val + 0x200;
  else{
    d_val = -d_val;
    d_val = 0x200 - d_val;
  }
  *a_gain = a_val;
  *dig_gain = d_val;
  att_buf_printf("a_gain:%d,dig_gain:0x%0x\n", *a_gain, *dig_gain);
    return 0;
}

/* @brief ADC input analog gain setting */
static int _att_adc_input_gain_set(a_att_adc_ch_e ch,
            uint8_t a_gain)
{
  struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
  uint32_t reg, adc_ctl = ADCx_CTL_REG(adc_reg, ch);
  reg = sys_read32(adc_ctl);
  adc_reg->adc_com0_ctl |= ADC_COM0_CTL_DARSEL(CONFIG_AUDIO_ADC_0_DRSET);
  adc_reg->adc_com1_ctl |= ADC_COM1_CTL_DARSEL(CONFIG_AUDIO_ADC_0_DRSET);
  reg &= ~ADCx_CTL_ADC_INRSEL_MASK;
  reg |= ADCx_CTL_ADC_INRSEL(a_gain);
  sys_write32(reg, adc_ctl);
  return 0;
}

/* @brief ADC channel digital gain setting */
static void _att_adc_digital_gain_set(a_att_adc_ch_e ch, uint16_t gain)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg, chx_gain = ADC_CHx_GAIN_REG(adc_reg, ch);

    if (gain > ADC_DIGITAL_CH_GAIN_MAX)
        gain = ADC_DIGITAL_CH_GAIN_MAX;

    reg = sys_read32(chx_gain) & ~CH0_GAIN_GAIN_MASK;
    reg |= CH0_GAIN_GAIN(gain);
    sys_write32(reg, chx_gain);
    return;
}


static int _att_adc_gain_config(att_adc_gain_t *gain)
{
    int16_t ch_gain[8];
    uint8_t a_gain;
    int16_t dig_gain;
    for (size_t i = 0; i < 8; i++)
    {
      ch_gain[i] = gain->ch_again[i] +  gain->ch_dgain[i];
    }

    if (_att_adc_aux_amic_gain_translate(ch_gain[0], &a_gain, &dig_gain)) {
        att_buf_printf("failed to translate mic ch0 dgain %d\n", ch_gain[0]);
    }
    _att_adc_input_gain_set(ADC_CHANNEL_0, a_gain);
    _att_adc_digital_gain_set(ADC_CHANNEL_0, dig_gain);

    if (_att_adc_aux_amic_gain_translate(ch_gain[1], &a_gain, &dig_gain)) {
        att_buf_printf("failed to translate mic ch1 dgain %d\n", ch_gain[1]);
    }
    _att_adc_input_gain_set(ADC_CHANNEL_1, a_gain);
    _att_adc_digital_gain_set(ADC_CHANNEL_1, dig_gain);

    if (_att_adc_aux_amic_gain_translate(ch_gain[2], &a_gain, &dig_gain)) {
        att_buf_printf("failed to translate mic ch2 dgain %d\n", ch_gain[2]);
    }
    _att_adc_input_gain_set(ADC_CHANNEL_2, a_gain);
    _att_adc_digital_gain_set(ADC_CHANNEL_2, dig_gain);

    if (_att_adc_aux_amic_gain_translate(ch_gain[3], &a_gain, &dig_gain)) {
        att_buf_printf("failed to translate mic ch3 dgain %d\n", ch_gain[3]);
    }
    _att_adc_input_gain_set(ADC_CHANNEL_3, a_gain);
    _att_adc_digital_gain_set(ADC_CHANNEL_3, dig_gain);
    #ifdef CONFIG_ADC_DMIC
      ATT_ADC_DMIC_GAIN_CFG(0);
      ATT_ADC_DMIC_GAIN_CFG(1);
      ATT_ADC_DMIC_GAIN_CFG(2);
      ATT_ADC_DMIC_GAIN_CFG(3);
    #endif


    return 0;
}


/* @brief disable ADC FIFO by specified FIFO index */
static void _att_adc_fifo_disable(void)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();

    adc_reg->fifoctl &= (~ADC_FIFOCTL_ADF0RT);
    adc_reg->fifoctl &= (~ADC_FIFOCTL_ADF0FDE);
    adc_reg->fifoctl &= (~ADC_FIFOCTL_ADF0FIE);

    /* disable ADC FIFO0 access clock */
    sys_write32(sys_read32(CMU_ADCCLK) & ~CMU_ADCCLK_ADCFIFO0CLKEN, CMU_ADCCLK);
}

/* @brief enable ADC FIFO by specified FIFO index */
static int _att_adc_fifo_enable(void)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->fifoctl;

    reg &= ~0x3FFF; /* clear FIFO0 fields */

    /* enable DRQ */
    reg |= (ADC_FIFOCTL_ADF0FDE);

    /*ADC FIFO0 output Select: 0:CPU; 1:DMA*/
    reg |= ADC_FIFOCTL_ADF0OS(0x1) | ADC_FIFOCTL_ADF0RT;
    /* width 0:32bits; 1:16bits */
    reg |= ADC_FIFOCTL_ADCFIFO0_DMAWIDTH;
    reg |= ADC_FIFOCTL_DRQ_LEVEL(16);
    adc_reg->fifoctl = reg;

    /* enable ADC FIFO to access ADC CLOCK */
    sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_ADCFIFO0CLKEN, CMU_ADCCLK);

    return 0;
}


/* @brief ADC FIFO enable on the basic of the input audio device usage */
int att_adc_fifo_enable(void)
{
    _att_adc_fifo_disable();
    return _att_adc_fifo_enable();
}

/* @brief ADC digital CIC over sample rate and FIR mode setting */
static void _att_adc_digital_ovfs_fir_cfg(audio_sr_sel_e sr)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg;
    a_adc_fir_e fir;

    /* Configure the Programmable frequency response curve according with the sample rate */
    /* Configure the Programmable frequency response curve according with the sample rate */
    if ((sr <= SAMPLE_RATE_16KHZ) || (sr == SAMPLE_RATE_48KHZ)) {
        fir = ADC_FIR_MODE_B;
    } else if (sr <= SAMPLE_RATE_32KHZ) {
        /* LE Audio Speech 24KHz or 32KHz, low latency first */
        fir = ADC_FIR_MODE_D;
    } else if (sr < SAMPLE_RATE_96KHZ) {
        fir = ADC_FIR_MODE_A;
    } else {
        fir = ADC_FIR_MODE_C;
    }
    
    reg = adc_reg->adc_digctl;
    reg &= ~ADC_DIGCTL_FILTER_MD_SEL_MASK;
    reg |= ADC_DIGCTL_FILTER_MD_SEL(fir);

    adc_reg->adc_digctl = reg;
    return;
}

/* @brief ADC HPF configuration for fast stable */
static void _att_adc_hpf_fast_stable(uint16_t input_dev)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint8_t i;
    uint32_t reg, ch_digctl, en_flag = 0;

    uint16_t fc = (ADC_HPF_HIGH_FREQ_HZ + 29) / 30; /* under 48kfs */

    en_flag |= BIT(0);
    en_flag |= BIT(1);
    en_flag |= BIT(3);
    en_flag |= BIT(4);
    fc *= 3;

    for (i = 0; i < 4; i++) {
        if (en_flag & BIT(i)) {
            ch_digctl = ADC_CHx_DIGCTL_REG(adc_reg, i);
            reg = sys_read32(ch_digctl) & ~(0x7f << CH0_DIGCTL_HPF_N_SHIFT);

            reg |= CH0_DIGCTL_HPF_N(fc);

            /* enable high frequency range and HPF function */
            //reg |= (CH0_DIGCTL_HPF_S | CH0_DIGCTL_HPFEN);
            reg |= (CH0_DIGCTL_HPF_S | CH0_DIGCTL_HPFEN  | CH0_DIGCTL_HPF_N_MASK);

            sys_write32(reg, ch_digctl);
        }
    }

    if (en_flag)
        mdelay(30);
    return;
}

/* @brief ADC channel digital configuration */
static void _att_adc_digital_channel_cfg(a_att_adc_ch_e ch, a_att_adc_ch_type_e type, bool out_en)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg0, reg1;
    uint32_t ch_digital = ADC_CHx_DIGCTL_REG(adc_reg, ch);

    reg0 = adc_reg->adc_digctl;
    reg1 = sys_read32(ch_digital);

    att_buf_printf("channel:%d type:%d enable:%d\n", ch, type, out_en);

    if (out_en) {
        /* enable FIR/CIC clock */
        sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_FIRCLKEN, CMU_ADCCLK);
        adc_reg->stat |= (1 << 9);  //solve two adc data convert bug

        if (ADC_AMIC == type) {
            /* enable ANA clock */
            sys_write32(sys_read32(CMU_ADCCLK) | CMU_ADCCLK_AMICCLKEN, CMU_ADCCLK);
            reg1 &= ~CH0_DIGCTL_MIC_SEL; /* enable ADC analog part */
        } else if (ADC_DMIC == type) {
            /* enable DMIC clock */
            sys_write32(sys_read32(CMU_DMICCLK) | CMU_DMICCLK_DMICCLKEN, CMU_DMICCLK);
            sys_write32(sys_read32(CMU_DMICCLK) | CMU_DMICCLK_DMIC01CLKEN |
                CMU_DMICCLK_DMIC23CLKEN, CMU_DMICCLK);
            reg1 |= CH0_DIGCTL_MIC_SEL; /* enable ADC  digital MIC part */
        }
        reg1 |= CH0_DIGCTL_DAT_OUT_EN; /* channel FIFO timing slot enable */
   } else {
        reg1 &= ~CH0_DIGCTL_DAT_OUT_EN;
        switch (ch)
        {
        case ADC_CHANNEL_0:
            reg0 &= ~ADC_DIGCTL_ADC0_DIG_EN; /* channel0 disable */
            break;
        case ADC_CHANNEL_1:
            reg0 &= ~ADC_DIGCTL_ADC1_DIG_EN; /* channel1 disable */
            break;
        case ADC_CHANNEL_2:
            reg0 &= ~ADC_DIGCTL_ADC2_DIG_EN; /* channel2 disable */
            break;
        case ADC_CHANNEL_3:
            reg0 &= ~ADC_DIGCTL_ADC3_DIG_EN; /* channel3 disable */
            break;
        default:
            break;
        }
        adc_reg->adc_digctl = reg0;
        /* check all channels disable */
        if ((!(reg0 & ADC_DIGCTL_ADC_DIG_MASK))) {
            sys_write32(sys_read32(CMU_ADCCLK) & ~(CMU_ADCCLK_FIRCLKEN
                | CMU_ADCCLK_AMICCLKEN ), CMU_ADCCLK);
            sys_write32(sys_read32(CMU_DMICCLK) & ~CMU_DMICCLK_DMICCLKEN, CMU_DMICCLK);
            sys_write32(sys_read32(CMU_DMICCLK) & ~(CMU_DMICCLK_DMIC01CLKEN |
                CMU_DMICCLK_DMIC23CLKEN), CMU_DMICCLK);
        }
    }

    sys_write32(reg1, ch_digital);
    return;
}


/* @brief ADC channels enable according to the input audio device */
static int _att_adc_channels_enable(uint16_t input_dev)
{

    if(input_dev & (1 << 0)){
        // _att_adc_hpf_control(ADC_CHANNEL_0, true);
        _att_adc_digital_channel_cfg(ADC_CHANNEL_0, ADC_AMIC, true); \
    }
    
    if(input_dev & (1 << 1)){
        // _att_adc_hpf_control(ADC_CHANNEL_1, true);
        _att_adc_digital_channel_cfg(ADC_CHANNEL_1, ADC_AMIC, true); \
    }

    if(input_dev & (1 << 2)){
        // _att_adc_hpf_control(ADC_CHANNEL_0, true);
        _att_adc_digital_channel_cfg(ADC_CHANNEL_2, ADC_AMIC, true); \
    }
    
    if(input_dev & (1 << 3)){
        // _att_adc_hpf_control(ADC_CHANNEL_1, true);
        _att_adc_digital_channel_cfg(ADC_CHANNEL_3, ADC_AMIC, true); \
    }

    return 0;
}


/* @brief  Enable the ADC digital function */
static int _att_adc_digital_enable(uint16_t input_dev, audio_sr_sel_e sr)
{
    /* configure OVFS and FIR */
    _att_adc_digital_ovfs_fir_cfg(sr);

    /* set HPF high frequency range for fast stable */
    _att_adc_hpf_fast_stable(input_dev);

    return _att_adc_channels_enable(input_dev);
}


/* @brief ADC channel0 analog control */
static int _att_adc_ch0_analog_control(uint8_t inputx)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->adc0_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT0P) && (inputx != ADC_CH_INPUT0NP_DIFF)) {
        printk("invalid input:0x%x for ADC0", inputx);
        return -EINVAL;
    }
    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);

    reg &= ~ADCx_CTL_ADC_PREAMPEN;
    // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
    /* input differential mode */
    if (ADC_CH_INPUT0NP_DIFF == inputx) {
      reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
      reg &= ~ADCx_CTL_ADC_PREINR_MASK;
    }
    else{
     adc_reg->adc0_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
                    | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
     reg |= ADCx_CTL_ADC_INMODE;
     reg |= ADCx_CTL_ADC_PREINR(0x6);
     reg |= ADCx_CTL_ADC_PREAMPEN;
    }

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc0_ctl = reg;
    mdelay(50);
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc0_ctl = reg;
    return 0;
}

/* @brief ADC channel1 analog control */
static int _att_adc_ch1_analog_control(uint8_t inputx)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->adc1_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT1P) && (inputx != ADC_CH_INPUT1NP_DIFF)) {
        printk("invalid input:0x%x for ADC1", inputx);
        return -EINVAL;
    }

    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    reg &= ~ADCx_CTL_ADC_PREAMPEN;
    // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
    /* input differential mode */
    if (ADC_CH_INPUT1NP_DIFF == inputx) {
      reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
      reg &= ~ADCx_CTL_ADC_PREINR_MASK;
    }
    else{
     adc_reg->adc1_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
           | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
     reg |= ADCx_CTL_ADC_INMODE;
     reg |= ADCx_CTL_ADC_PREINR(0x6);
    reg |= ADCx_CTL_ADC_PREAMPEN;
    }

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc1_ctl = reg;
    mdelay(50);
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc1_ctl = reg;
    return 0;
}

/* @brief ADC channel2 analog control */
static int _att_adc_ch2_analog_control(uint8_t inputx)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->adc2_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT2P) && (inputx != ADC_CH_INPUT2NP_DIFF)) {
        printk("invalid input:0x%x for ADC2", inputx);
        return -EINVAL;
    }
    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    reg &= ~ADCx_CTL_ADC_PREAMPEN;
    // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
    /* input differential mode */
    if (ADC_CH_INPUT2NP_DIFF == inputx) {
      reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
      reg &= ~ADCx_CTL_ADC_PREINR_MASK;
    }
    else{
     adc_reg->adc2_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
           | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
     reg |= ADCx_CTL_ADC_INMODE;
     reg |= ADCx_CTL_ADC_PREINR(0x6);
     reg |= ADCx_CTL_ADC_PREAMPEN;
    }
    
    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc2_ctl = reg;
    mdelay(50);
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc2_ctl = reg;
    return 0;
}

/* @brief ADC channel3 analog control */
static int _att_adc_ch3_analog_control(uint8_t inputx)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->adc3_ctl;

    /* ADC channel disable or DMIC does not need to set ADCx_ctl */
    if ((inputx == ADC_CH_DISABLE) || (inputx == ADC_CH_DMIC))
        return 0;

    if ((inputx != ADC_CH_INPUT3P) && (inputx != ADC_CH_INPUT3NP_DIFF)) {
        printk("invalid input:0x%x for ADC3", inputx);
        return -EINVAL;
    }
    reg |= ADCx_CTL_ADC_QUAN_DLY(0x1);
    reg &= ~ADCx_CTL_ADC_PREAMPEN;
    // reg |= ADCx_CTL_ADC_PESU_FUNC;//伪差分
    /* input differential mode */
    if (ADC_CH_INPUT3NP_DIFF == inputx) {
      reg &= ~ADCx_CTL_ADC_INMODE; /* enable differential input mode */
      reg &= ~ADCx_CTL_ADC_PREINR_MASK;
    }
    else{
     adc_reg->adc3_bias &= ~(ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP
           | ADCx_BIAS_INPUT_CLAMP_RES_MASK);
     reg |= ADCx_CTL_ADC_INMODE;
     reg |= ADCx_CTL_ADC_PREINR(0x6);
     reg |= ADCx_CTL_ADC_PREAMPEN;
    }

    reg |=  ADCx_CTL_DAC_EN | ADCx_CTL_ADC_DEMEN | ADCx_CTL_ADC_EQU_CONS(0x4);
    adc_reg->adc3_ctl = reg;
    mdelay(50);
    reg |= ADCx_CTL_ADC_EN;
    adc_reg->adc3_ctl = reg;
    return 0;
}

/* @brief ADC input channel analog configuration */
static int _att_adc_analog_input_config(uint16_t input_dev)
{
    int ret;

    if(input_dev & (1 << 0)){
        ret = _att_adc_ch0_analog_control(ADC_CH_INPUT0P);
        if (ret){
            att_buf_printf("%s,%d\n", __func__, __LINE__);
            return ret;
        }
    }
    
    if(input_dev & (1 << 1)){
        ret = _att_adc_ch1_analog_control(ADC_CH_INPUT1P);
        if (ret){
            att_buf_printf("%s,%d\n", __func__, __LINE__);
            return ret;
        }
    }

    if(input_dev & (1 << 2)){
        ret = _att_adc_ch2_analog_control(ADC_CH_INPUT2P);
        if (ret){
            att_buf_printf("%s,%d\n", __func__, __LINE__);
            return ret;
        }
    }

    if(input_dev & (1 << 3)){
        ret = _att_adc_ch3_analog_control(ADC_CH_INPUT3P);
        if (ret){
            att_buf_printf("%s,%d\n", __func__, __LINE__);
            return ret;
        }
    }

    return 0;
}

/* @brief ADC BIAS setting for power saving */
static void _att_adc_bias_setting(uint32_t bias)
{
  struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
  uint8_t i;
  uint32_t reg;
  uint32_t adc_bias = 0, en_flag = 0;
  for (i = 0; i < 4; i++) {
    if (en_flag & BIT(i)) {
      adc_bias = ADCx_BIAS_REG(adc_reg, i);
      sys_write32(ADC_BIAS_CONFIG, adc_bias);
      reg = sys_read32(adc_bias);
      reg |= ADCx_BIAS_INPUTP_CLAMP | ADCx_BIAS_INPUTN_CLAMP;
      att_buf_printf(reg, adc_bias);
        att_buf_printf("seting adc_%d bias\n", i);
    }
  }
  adc_reg->adc_com0_ctl &= ~ADC_COMx_MASK;
  adc_reg->adc_com1_ctl &= ~ADC_COMx_MASK;
  adc_reg->adc_com0_ctl |= ADC_COMx_CONFIG;
  adc_reg->adc_com1_ctl |= ADC_COMx_CONFIG;
  return;
}

/* @brief ADC channels enable at the same time */
static void _att_adc_digital_channels_en(bool ch0_en, bool ch1_en,
                  bool ch2_en, bool ch3_en)
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();
    uint32_t reg = adc_reg->adc_digctl;

    reg &= ~ADC_DIGCTL_ADC_DIG_MASK;

    if (ch0_en) {
        reg |= ADC_DIGCTL_ADC0_DIG_EN;
    }
    if (ch1_en) {
        reg |= ADC_DIGCTL_ADC1_DIG_EN;
    }
    if (ch2_en) {
        reg |= ADC_DIGCTL_ADC2_DIG_EN;
    }
    if (ch3_en) {
        reg |= ADC_DIGCTL_ADC3_DIG_EN;
    }

    adc_reg->adc_digctl = reg;
    return;
}

int32_t att_phy_audio_adc_enable(ain_track_e channel_id, ain_channel_param_t *channel_param)
{
  uint16_t input_dev;

  if(channel_id == INPUTSRC_ONLY_0){
      input_dev = 0x1;
  }else if(channel_id == INPUTSRC_ONLY_1){
      input_dev = 0x2;
  }else if(channel_id == INPUTSRC_ONLY_2){
      input_dev = 0x4;
  }else if(channel_id == INPUTSRC_ONLY_3){
      input_dev = 0x8;
  }else if(channel_id == INPUTSRC_ONLY_4){
      input_dev = 0x10;
  }else{
      att_buf_printf("adc_enable channel_id is: %d\n", channel_id);
      input_dev = 0x1;
  }

  /* reset ADC controller */
  att_reset_peripheral(RESET_ID_AUDIOREF);
  att_reset_peripheral(RESET_ID_ADC);
  att_clock_peripheral_enable(CLOCK_ID_ADC);

  _att_adc_sample_rate_set(channel_param->ain_sample_rate);
  _att_adc_ldo_enable();
  _att_adc_vmic_ctl_enable();
  att_adc_fifo_enable();
  _att_adc_digital_enable(input_dev, channel_param->ain_sample_rate);
  _att_adc_analog_input_config(input_dev);
  _att_adc_gain_config(&channel_param->ain_gain);
  _att_adc_bias_setting(channel_param->adc_bias);

  return 0;
}

int32_t  att_phy_audio_adc_disable(ain_track_e channel_id)
{
    _att_adc_fifo_disable();
    _att_adc_ldo_disable();
    
    att_reset_peripheral(RESET_ID_ADC);
    att_clock_peripheral_disable(CLOCK_ID_ADC);

    return 0;
}

/* @brief Dump the ADC relative registers */
static void att_adc_dump_register()
{
    struct att_audio_adc *adc_reg = _att_get_adc_reg_base();

    att_buf_printf("*       adc regster \n**");
    att_buf_printf("     RMU_MRCR2: %08x\n", sys_read32(RMU_MRCR2));
    att_buf_printf(" CMU_DEVCLKEN2: %08x\n", sys_read32(CMU_DEVCLKEN2));
    att_buf_printf("          BASE: %08x\n", (uint32_t)adc_reg);
    att_buf_printf("    ADC_DIGCTL: %08x\n", adc_reg->adc_digctl);
    att_buf_printf("    CH0_DIGCTL: %08x\n", adc_reg->ch0_digctl);
    att_buf_printf("    CH1_DIGCTL: %08x\n", adc_reg->ch1_digctl);
    att_buf_printf("    CH2_DIGCTL: %08x\n", adc_reg->ch2_digctl);
    att_buf_printf("    CH3_DIGCTL: %08x\n", adc_reg->ch3_digctl);
    att_buf_printf("      ch0_gain: %08x\n", adc_reg->ch0_gain);
    att_buf_printf("      ch1_gain: %08x\n", adc_reg->ch1_gain);
    att_buf_printf("      ch2_gain: %08x\n", adc_reg->ch2_gain);
    att_buf_printf("      ch3_gain: %08x\n", adc_reg->ch3_gain);
    att_buf_printf("   ADC_FIFOCTL: %08x\n", adc_reg->fifoctl);
    att_buf_printf("      ADC_STAT: %08x\n", adc_reg->stat);
    att_buf_printf(" ADC_FIFO0_DAT: %08x\n", adc_reg->fifo0_dat);
    att_buf_printf("HW_TRIGGER_CTL: %08x\n", adc_reg->hw_trigger_ctl);
    att_buf_printf("      adc0_ctl: %08x\n", adc_reg->adc0_ctl);
    att_buf_printf("     adc0_bias: %08x\n", adc_reg->adc0_bias);
    att_buf_printf("      adc1_ctl: %08x\n", adc_reg->adc1_ctl);
    att_buf_printf("     adc1_bias: %08x\n", adc_reg->adc1_bias);
    att_buf_printf("      adc2_ctl: %08x\n", adc_reg->adc2_ctl);
    att_buf_printf("     adc2_bias: %08x\n", adc_reg->adc2_bias);
    att_buf_printf("      adc3_ctl: %08x\n", adc_reg->adc3_ctl);
    att_buf_printf("     adc3_bias: %08x\n", adc_reg->adc3_bias);
    att_buf_printf("  adc_com0_ctl: %08x\n", adc_reg->adc_com0_ctl);
    att_buf_printf("  adc_com1_ctl: %08x\n", adc_reg->adc_com1_ctl);
    att_buf_printf("      VMIC_CTL: %08x\n", adc_reg->vmic_ctl);
    att_buf_printf("ADC_REF_LDO_CTL:%08x\n", sys_read32(ADC_REF_LDO_CTL));
    att_buf_printf(" AUDIOPLL0_CTL: %08x\n", sys_read32(AUDIO_PLL0_CTL));
    att_buf_printf("AUDIOPLL0_DEBUG:%08x\n", sys_read32(AUDIOPLL0_DEBUG));
    att_buf_printf("    CMU_ADCCLK: %08x\n", sys_read32(CMU_ADCCLK));
    att_buf_printf("      CMU_DMIC: %08x\n", sys_read32(CMU_DMICCLK));
    att_buf_printf("     dma19_ctl: %08x\n", sys_read32(0xC001c000+0x100*19));
    att_buf_printf("   dma19_start: %08x\n", sys_read32(0xC001c004+0x100*19));
    att_buf_printf("   dma19_sadd0: %08x\n", sys_read32(0xC001c008+0x100*19));
    att_buf_printf("   dma19_dadd0: %08x\n", sys_read32(0xC001c010+0x100*19));
    att_buf_printf("      dma19_bc: %08x\n", sys_read32(0xC001c018+0x100*19));
    att_buf_printf("      dma19_rc: %08x\n", sys_read32(0xC001c01c+0x100*19));
}

int32_t att_phy_audio_adc_start(ain_track_e channel_id)
{
    bool ch0_en = false, ch1_en = false;
    bool ch2_en = false, ch3_en = false;
    if(channel_id == INPUTSRC_ONLY_0){
        ch0_en = true;
    }else if(channel_id == INPUTSRC_ONLY_1){
        ch1_en = true;
    }else if(channel_id == INPUTSRC_ONLY_2){
        ch2_en = true;
    }else if(channel_id == INPUTSRC_ONLY_3){
        ch3_en = true;
    }else{
        att_buf_printf("channel_id is err: %d\n", channel_id);
    }
    _att_adc_digital_channels_en(ch0_en, ch1_en, ch2_en, ch3_en);
    att_adc_dump_register();
    return 0;
}

