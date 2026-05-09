/*
* common define for all pattern
*/
#ifndef _PHY_ADC_H_
#define _PHY_ADC_H_

#include "att_pattern_test.h"

#define ADC_DMA_CHANNEL 2

#ifndef BIT
#define BIT(n)  (1UL << (n))
#endif

/* CMU AUDIOPLL0 CTL bits */
#define CMU_AUDIOPLL0_CTL_PMD         (8)
#define CMU_AUDIOPLL0_CTL_EN          (7)
#define CMU_AUDIOPLL0_CTL_AUDPLL_MODE BIT(6)
#define CMU_AUDIOPLL0_CTL_APS0_SHIFT  (0)
#define CMU_AUDIOPLL0_CTL_APS0(x)    ((x) << CMU_AUDIOPLL0_CTL_APS0_SHIFT)
#define CMU_AUDIOPLL0_CTL_APS0_MASK	  CMU_AUDIOPLL0_CTL_APS0(0x3F)
#define CMU_AUDIOPLL0_CTL_MODE_F      BIT(6)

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

#define AUDIO_PLL0_DEBUG             (CMUA_REG_BASE + 0x48)

#define ADC_CH_INPUT0N                         (1 << 0) /* ADC channel INPUT0 negative point */
#define ADC_CH_INPUT0P                         (1 << 1) /* ADC channel INPUT0 positive point */
#define ADC_CH_INPUT0NP_DIFF                   (ADC_CH_INPUT0N | ADC_CH_INPUT0P)
#define ADC_CH_INPUT1N                         (1 << 2) /* ADC channel INPUT1 negative point */
#define ADC_CH_INPUT1P                         (1 << 3) /* ADC channel INPUT1 positive point */
#define ADC_CH_INPUT1NP_DIFF                   (ADC_CH_INPUT1N | ADC_CH_INPUT1P)
#define ADC_CH_INPUT2N                         (1 << 4) /* ADC channel INPUT2 negative point */
#define ADC_CH_INPUT2P                         (1 << 5) /* ADC channel INPUT2 positive point */
#define ADC_CH_INPUT2NP_DIFF                   (ADC_CH_INPUT2N | ADC_CH_INPUT2P)
#define ADC_CH_INPUT3N                         (1 << 6) /* ADC channel INPUT3 negative point */
#define ADC_CH_INPUT3P                         (1 << 7) /* ADC channel INPUT3 positive point */
#define ADC_CH_INPUT3NP_DIFF                   (ADC_CH_INPUT3N | ADC_CH_INPUT3P)
#define ADC_CH_DISABLE                         (0)
#define ADC_CH_DMIC                            (0xFF)

//-----------------------------------ADC_Control_Register Bits Location------------------------------------------//
/*
 * ADC_DIGCTL
 */
#define     ADC_DIGCTL_FILTER_MD_SEL_SHIFT       25
#define     ADC_DIGCTL_FILTER_MD_SEL_MASK        (0xF<<25)
#define     ADC_DIGCTL_FILTER_MD_SEL(x)          ((x) << ADC_DIGCTL_FILTER_MD_SEL_SHIFT)
#define     ADC_DIGCTL_DMIC_OVFS_SHIFT           22
#define     ADC_DIGCTL_DMIC_OVFS_MASK            (0x7<<22)
#define     ADC_DIGCTL_DMIC_OVFS(x)              ((x) << ADC_DIGCTL_DMIC_OVFS_SHIFT)
#define     ADC_DIGCTL_AMIC_OVFS_SHIFT           19
#define     ADC_DIGCTL_AMIC_OVFS_MASK            (0x7<<19)
#define     ADC_DIGCTL_ADC_DIG_SHIFT             (19)
#define     ADC_DIGCTL_ADC_DIG_MASK              ((0xFF) << ADC_DIGCTL_ADC_DIG_SHIFT)
#define     ADC_DIGCTL_AMIC_OVFS(x)              ((x) << ADC_DIGCTL_AMIC_OVFS_SHIFT)
#define     ADC_DIGCTL_ADC3_DIG_EN               BIT(14)
#define     ADC_DIGCTL_ADC2_DIG_EN               BIT(13)
#define     ADC_DIGCTL_ADC1_DIG_EN               BIT(12)
#define     ADC_DIGCTL_ADC0_DIG_EN               BIT(11)
#define     ADC_DIGCTL_DMIC_PRE_GAIN_SHIFT       8
#define     ADC_DIGCTL_DMIC_PRE_GAIN_MASK        (0x7<<8)
#define     ADC_DIGCTL_DMIC_PRE_GAIN(x)          ((x) << ADC_DIGCTL_DMIC_PRE_GAIN_SHIFT)
#define     ADC_DIGCTL_DMIC23_CHS                BIT(5)
#define     ADC_DIGCTL_DMIC01_CHS                BIT(4)
#define     ADC_DIGCTL_ADDEN                     BIT(3)
#define     ADC_DIGCTL_AADEN                     BIT(2)
#define     ADC_DIGCTL_ADDCS                     BIT(1)

/*
 * CH0_DIGCTL
 */
#define CH0_DIGCTL_ADOS_SHIFT                    (18)
#define CH0_DIGCTL_ADOS_MASK                     (0x7<< CH0_DIGCTL_ADOS_SHIFT)
#define CH0_DIGCTL_ADOS(x)                       (x << CH0_DIGCTL_ADOS_SHIFT)
#define CH0_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH0_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH0_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH0_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH0_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH0_DIGCTL_HPF_AS_TS_SHIFT)
#define CH0_DIGCTL_HPF_AS_TS(x)                  ((x) << CH0_DIGCTL_HPF_AS_TS_SHIFT)
#define CH0_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH0_DIGCTL_HPFEN                         BIT(11)
#define CH0_DIGCTL_HPF_S                         BIT(10)
#define CH0_DIGCTL_HPF_N_SHIFT                   (4)
#define CH0_DIGCTL_HPF_N_MASK                    (0x3F << CH0_DIGCTL_HPF_N_SHIFT)
#define CH0_DIGCTL_HPF_N(x)                      ((x) << CH0_DIGCTL_HPF_N_SHIFT)

/*
 * CH1_DIGCTL
 */
#define CH1_DIGCTL_ADOS_SHIFT                    (18)
#define CH1_DIGCTL_ADOS_MASK                     (0x7<< CH1_DIGCTL_ADOS_SHIFT)
#define CH1_DIGCTL_ADOS(x)                       (x << CH1_DIGCTL_ADOS_SHIFT)
#define CH1_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH1_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH1_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH1_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH1_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH1_DIGCTL_HPF_AS_TS_SHIFT)
#define CH1_DIGCTL_HPF_AS_TS(x)                  ((x) << CH1_DIGCTL_HPF_AS_TS_SHIFT)
#define CH1_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH1_DIGCTL_HPFEN                         BIT(11)
#define CH1_DIGCTL_HPF_S                         BIT(10)
#define CH1_DIGCTL_HPF_N_SHIFT                   (4)
#define CH1_DIGCTL_HPF_N_MASK                    (0x3F << CH1_DIGCTL_HPF_N_SHIFT)
#define CH1_DIGCTL_HPF_N(x)                      ((x) << CH1_DIGCTL_HPF_N_SHIFT)

/*
 * CH2_DIGCTL
 */
#define CH2_DIGCTL_ADOS_SHIFT                    (18)
#define CH2_DIGCTL_ADOS_MASK                     (0x7<< CH2_DIGCTL_ADOS_SHIFT)
#define CH2_DIGCTL_ADOS(x)                       (x << CH2_DIGCTL_ADOS_SHIFT)
#define CH2_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH2_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH2_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH2_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH2_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH2_DIGCTL_HPF_AS_TS_SHIFT)
#define CH2_DIGCTL_HPF_AS_TS(x)                  ((x) << CH2_DIGCTL_HPF_AS_TS_SHIFT)
#define CH2_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH2_DIGCTL_HPFEN                         BIT(11)
#define CH2_DIGCTL_HPF_S                         BIT(10)
#define CH2_DIGCTL_HPF_N_SHIFT                   (4)
#define CH2_DIGCTL_HPF_N_MASK                    (0x3F << CH2_DIGCTL_HPF_N_SHIFT)
#define CH2_DIGCTL_HPF_N(x)                      ((x) << CH2_DIGCTL_HPF_N_SHIFT)

/*
 * CH3_DIGCTL
 */
#define CH3_DIGCTL_ADOS_SHIFT                    (18)
#define CH3_DIGCTL_ADOS_MASK                     (0x7<< CH3_DIGCTL_ADOS_SHIFT)
#define CH3_DIGCTL_ADOS(x)                       (x << CH3_DIGCTL_ADOS_SHIFT)
#define CH3_DIGCTL_MIC_SEL                       BIT(17) /* select ADC analog or digital MIC */
#define CH3_DIGCTL_DAT_OUT_DSP_EN                BIT(16)
#define CH3_DIGCTL_DAT_OUT_EN                    BIT(15) /* 0: no output on ADC0 */
#define CH3_DIGCTL_HPF_AS_TS_SHIFT               (13)
#define CH3_DIGCTL_HPF_AS_TS_MASK                (0x3 << CH3_DIGCTL_HPF_AS_TS_SHIFT)
#define CH3_DIGCTL_HPF_AS_TS(x)                  ((x) << CH3_DIGCTL_HPF_AS_TS_SHIFT)
#define CH3_DIGCTL_HPF_AS_EN                     BIT(12) /* HPF auto-set enable */
#define CH3_DIGCTL_HPFEN                         BIT(11)
#define CH3_DIGCTL_HPF_S                         BIT(10)
#define CH3_DIGCTL_HPF_N_SHIFT                   (4)
#define CH3_DIGCTL_HPF_N_MASK                    (0x3F << CH3_DIGCTL_HPF_N_SHIFT)
#define CH3_DIGCTL_HPF_N(x)                      ((x) << CH3_DIGCTL_HPF_N_SHIFT)

/*
 * CH0_GAIN
 */
#define CH0_GAIN_DONE_PD                         BIT(31)
#define CH0_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH0_GAIN_GAIN_STATE                      BIT(29)
#define CH0_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH0_GAIN_TIMEOUT_EN                      BIT(26)
#define CH0_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH0_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH0_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH0_GAIN_PERIOD_MASK                     (0xFF << CH0_GAIN_PERIOD_SHIFT)
#define CH0_GAIN_PERIOD(x)                       (x << CH0_GAIN_PERIOD_SHIFT)
#define CH0_GAIN_GAIN_SHIFT                      0
#define CH0_GAIN_GAIN_MASK                       (0x3FF << CH0_GAIN_GAIN_SHIFT)
#define CH0_GAIN_GAIN(x)                         (x << CH0_GAIN_GAIN_SHIFT)

/*
 * CH1_GAIN
 */
#define CH1_GAIN_DONE_PD                         BIT(31)
#define CH1_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH1_GAIN_GAIN_STATE                      BIT(29)
#define CH1_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH1_GAIN_TIMEOUT_EN                      BIT(26)
#define CH1_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH1_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH1_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH1_GAIN_PERIOD_MASK                     (0xFF << CH1_GAIN_PERIOD_SHIFT)
#define CH1_GAIN_PERIOD(x)                       (x << CH1_GAIN_PERIOD_SHIFT)
#define CH1_GAIN_GAIN_SHIFT                      0
#define CH1_GAIN_GAIN_MASK                       (0x3FF << CH1_GAIN_GAIN_SHIFT)
#define CH1_GAIN_GAIN(x)                         (x << CH1_GAIN_GAIN_SHIFT)

/*
 * CH2_GAIN
 */
#define CH2_GAIN_DONE_PD                         BIT(31)
#define CH2_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH2_GAIN_GAIN_STATE                      BIT(29)
#define CH2_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH2_GAIN_TIMEOUT_EN                      BIT(26)
#define CH2_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH2_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH2_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH2_GAIN_PERIOD_MASK                     (0xFF << CH2_GAIN_PERIOD_SHIFT)
#define CH2_GAIN_PERIOD(x)                       (x << CH2_GAIN_PERIOD_SHIFT)
#define CH2_GAIN_GAIN_SHIFT                      0
#define CH2_GAIN_GAIN_MASK                       (0x3FF << CH2_GAIN_GAIN_SHIFT)
#define CH2_GAIN_GAIN(x)                         (x << CH2_GAIN_GAIN_SHIFT)

/*
 * CH3_GAIN
 */  
#define CH3_GAIN_DONE_PD                         BIT(31)
#define CH3_GAIN_GAIN_IRQ_EN                     BIT(30)
#define CH3_GAIN_GAIN_STATE                      BIT(29)
#define CH3_GAIN_TIMEOUT_LENGTH                  BIT(27)
#define CH3_GAIN_TIMEOUT_EN                      BIT(26)
#define CH3_GAIN_ZEROCROSS_EN                    BIT(25)
#define CH3_GAIN_SOFT_STEP_EN                    BIT(24)
#define CH3_GAIN_PERIOD_SHIFT                    BIT(16)
#define CH3_GAIN_PERIOD_MASK                     (0xFF << CH3_GAIN_PERIOD_SHIFT)
#define CH3_GAIN_PERIOD(x)                       (x << CH3_GAIN_PERIOD_SHIFT)
#define CH3_GAIN_GAIN_SHIFT                      0
#define CH3_GAIN_GAIN_MASK                       (0x3FF << CH3_GAIN_GAIN_SHIFT)
#define CH3_GAIN_GAIN(x)                         (x << CH3_GAIN_GAIN_SHIFT)

/*
 * ADC_FIFOCTL
 */
#define ADC_FIFOCTL_INT_SEL                      BIT(15)
#define ADC_FIFOCTL_DRQ_LEVEL_SHIFT              (8)
#define ADC_FIFOCTL_DRQ_LEVEL_MASK               (0x7F << ADC_FIFOCTL_DRQ_LEVEL_SHIFT)
#define ADC_FIFOCTL_DRQ_LEVEL(x)                 ((x) << ADC_FIFOCTL_DRQ_LEVEL_SHIFT)
#define ADC_FIFOCTL_ADCFIFO0_DMAWIDTH            BIT(7)
#define ADC_FIFOCTL_ADF0OS_SHIFT                 (4)
#define ADC_FIFOCTL_ADF0OS_MASK                  (0x7 << ADC_FIFOCTL_ADF0OS_SHIFT)
#define ADC_FIFOCTL_ADF0OS(x)                    ((x) << ADC_FIFOCTL_ADF0OS_SHIFT)
#define ADC_FIFOCTL_ADF0FDDE                     BIT(3)
#define ADC_FIFOCTL_ADF0FIE                      BIT(2)
#define ADC_FIFOCTL_ADF0FDE                      BIT(1)
#define ADC_FIFOCTL_ADF0RT                       BIT(0)

/*
 * ADC_STAT
 */
#define ADC_STAT_FIFO0_EMPTY_ERIRQ               BIT(12)
#define ADC_STAT_FIFO0_FULL_ERIRQ                BIT(11)
#define ADC_STAT_FIFO0_EMPTY_ERPD                BIT(10)
#define ADC_STAT_FIFO0_FULL_ERPD                 BIT(9)
#define ADC_STAT_ADF0EF                          BIT(8)
#define ADC_STAT_ADF0IP                          BIT(7)
#define ADC_STAT_ADF0S_SHIFT                     (0)
#define ADC_STAT_ADF0S_MASK                      (0x7F << ADC_STAT_ADF0S_SHIFT)

/*
 * ADC_FIFO0_DAT
 */
#define ADC_FIFO0_DAT_ADDAT_SHIFT                (8)
#define ADC_FIFO0_DAT_ADDAT_MASK                 (0xFFFFFF << ADC_FIFO0_DAT_ADDAT_SHIFT)
#define ADC_FIFO0_DAT_ADDAT(x)                   ((x) << ADC_FIFO0_DAT_ADDAT_SHIFT)

/*
 * HW_TRIGGER_ADC_CTL
 */
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC3_EN        BIT(7)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC2_EN        BIT(6)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC1_EN        BIT(5)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC0_EN        BIT(4)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC_SHIFT      (4)
#define HW_TRIGGER_ADC_CTL_INT_TO_ADC_MASK       (0xff << HW_TRIGGER_ADC_CTL_INT_TO_ADC_SHIFT)
#define HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_SHIFT (0)
#define HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_MASK  (0xF << HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_SHIFT)
#define HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL(x)    ((x) << HW_TRIGGER_ADC_CTL_TRIGGER_SRC_SEL_SHIFT)

/*
 * ADCx_CTL
 */
#define ADCx_CTL_ADC_PA2ADINV                    BIT(31)
#define ADCx_CTL_ADC_PA2ADFDSE                   BIT(30)
#define ADCx_CTL_ADC_PA2ADPD                     BIT(29)
#define ADCx_CTL_ADC_PA2ADEN                     BIT(28)
#define ADCx_CTL_DTERR_DBG_EN                    BIT(25)
#define ADCx_CTL_CMPCLK_DBG_EN                   BIT(24)
#define ADCx_CTL_ADC_PREAMPEN                    BIT(19)
#define ADCx_CTL_ADC_PREINR_SHIFT                16
#define ADCx_CTL_ADC_PREINR_MASK                 (0x7<< 16)
#define ADCx_CTL_ADC_PREINR(x)                   (x << 16)
#define ADCx_CTL_ADC_ID_SEL                      BIT(15)
#define ADCx_CTL_ADC_INMODE                      BIT(14)
#define ADCx_CTL_ADC_QUAN_DLY_SHIFT              12
#define ADCx_CTL_ADC_QUAN_DLY_MASK               (0x3 << 12)
#define ADCx_CTL_ADC_QUAN_DLY(x)                 (x << 12)
#define ADCx_CTL_ADC_PESU_FUNC                   BIT(11)
#define ADCx_CTL_ADC_INRSEL_SHIFT                8
#define ADCx_CTL_ADC_INRSEL_MASK                 (0x7 << ADCx_CTL_ADC_INRSEL_SHIFT)
#define ADCx_CTL_ADC_INRSEL(x)                   (x << ADCx_CTL_ADC_INRSEL_SHIFT)
#define ADCx_CTL_ADC_EQU_CONS_SHIFT              4
#define ADCx_CTL_ADC_EQU_CONS_MASK               (0x7 << ADCx_CTL_ADC_EQU_CONS_SHIFT)
#define ADCx_CTL_ADC_EQU_CONS(x)                 (x << ADCx_CTL_ADC_EQU_CONS_SHIFT)
#define ADCx_CTL_ADC_DEMEN                       BIT(2)
#define ADCx_CTL_ADC_EN                          BIT(1)
#define ADCx_CTL_DAC_EN                          BIT(0)

/*
 * ADCx_BIAS
 */
#define ADCx_BIAS_ADC_CLK_SEL                   BIT(30)
#define ADCx_BIAS_IS_OPCM1_SHIFT                 28
#define ADCx_BIAS_IS_OPCM1_MASK                  (0x3 << ADCx_BIAS_IS_OPCM1_SHIFT)
#define ADCx_BIAS_IS_OPCM1(x)                    (x << ADCx_BIAS_IS_OPCM1_SHIFT)
#define ADCx_BIAS_INPUT_CLAMP_RES_SHIFT          26
#define ADCx_BIAS_INPUT_CLAMP_RES_MASK           (0x3 << ADCx_BIAS_INPUT_CLAMP_RES_SHIFT)
#define ADCx_BIAS_INPUT_CLAMP_RES(x)             (x << ADCx_BIAS_INPUT_CLAMP_RES_SHIFT)
#define ADCx_BIAS_INPUTN_CLAMP                   BIT(25)
#define ADCx_BIAS_INPUTP_CLAMP                   BIT(24)
#define ADCx_BIAS_PREOP_IQSH_SHIFT               21
#define ADCx_BIAS_PREOP_IQSH_MASK                (0x7 << ADCx_BIAS_PREOP_IQSH_SHIFT)
#define ADCx_BIAS_OPBUF_ODSCH                    BIT(20)
#define ADCx_BIAS_OPBUF_IQSH_SHIFT               18
#define ADCx_BIAS_OPBUF_IQSH_MASK                (0x3 << ADCx_BIAS_OPBUF_IQSH_SHIFT)
#define ADCx_BIAS_OPBUF_IQSH(x)                  (x << ADCx_BIAS_OPBUF_IQSH_SHIFT)
#define ADCx_BIAS_IS_ABIAS_SHIFT                 16
#define ADCx_BIAS_IS_ABIAS_MASK                  (0x3 << ADCx_BIAS_IS_ABIAS_SHIFT)
#define ADCx_BIAS_IS_ABIAS(x)                    (x << ADCx_BIAS_IS_ABIAS_SHIFT)
#define ADCx_BIAS_IS_PREOP_SHIFT                 12
#define ADCx_BIAS_IS_PREOP_MASK                  (0xF << ADCx_BIAS_IS_PREOP_SHIFT)
#define ADCx_BIAS_IS_PREOP(x)                    (x << ADCx_BIAS_IS_PREOP_SHIFT)
#define ADCx_BIAS_IS_BUFOP_SHIFT                 9
#define ADCx_BIAS_IS_BUFOP_MASK                  (0x7 << ADCx_BIAS_IS_BUFOP_SHIFT)
#define ADCx_BIAS_IS_BUFOP(x)                    (x << ADCx_BIAS_IS_BUFOP_SHIFT)
#define ADCx_BIAS_IS_DLY_SHIFT                   6
#define ADCx_BIAS_IS_DLY_MASK                    (0x7 << ADCx_BIAS_IS_DLY_SHIFT)
#define ADCx_BIAS_IS_DLY(x)                      (x << ADCx_BIAS_IS_DLY_SHIFT)
#define ADCx_BIAS_IS_OP2_SHIFT                   3
#define ADCx_BIAS_IS_OP2_MASK                    (0x7 << ADCx_BIAS_IS_OP2_SHIFT)
#define ADCx_BIAS_IS_OP2(x)                      (x << ADCx_BIAS_IS_OP2_SHIFT)
#define ADCx_BIAS_IS_OP1_SHIFT                   0
#define ADCx_BIAS_IS_OP1_MASK                    (0x7<< ADCx_BIAS_IS_OP1_SHIFT)
#define ADCx_BIAS_IS_OP1(x)                      (x << ADCx_BIAS_IS_OP1_SHIFT)

/*
 * ADC_COM0_CTL
 */
#define ADC_COM0_CTL_ODSC_FSUP                   BIT(23)
#define ADC_COM0_CTL_IS_OPFSUP_SHIFT             20
#define ADC_COM0_CTL_IS_OPFSUP_MASK              (0x7 << ADC_COM0_CTL_IS_OPFSUP_SHIFT)
#define ADC_COM0_CTL_IS_OPFSUP(x)                (x << ADC_COM0_CTL_IS_OPFSUP_SHIFT)
#define ADC_COM0_CTL_IS_OPVB_SHIFT               16
#define ADC_COM0_CTL_IS_OPVB_MASK                (0x7 << ADC_COM0_CTL_IS_OPVB_SHIFT)
#define ADC_COM0_CTL_IS_OPVB(x)                  (x << ADC_COM0_CTL_IS_OPVB_SHIFT)
#define ADC_COM0_CTL_IS_VBIAS_SHIFT              12
#define ADC_COM0_CTL_IS_VBIAS_MASK               (0xF << ADC_COM0_CTL_IS_VBIAS_SHIFT)
#define ADC_COM0_CTL_IS_VBIAS(x)                 (x << ADC_COM0_CTL_IS_VBIAS_SHIFT)
#define ADC_COM0_CTL_SHCL_SET_SHIFT              8
#define ADC_COM0_CTL_SHCL_SET_MASK               (0xF << ADC_COM0_CTL_SHCL_SET_SHIFT)
#define ADC_COM0_CTL_SHCL_SET(x)                 (x << ADC_COM0_CTL_SHCL_SET_SHIFT)
#define ADC_COM0_CTL_SHCL_PW_SHIFT               4
#define ADC_COM0_CTL_SHCL_PW_MASK                (0XF << ADC_COM0_CTL_SHCL_PW_SHIFT)
#define ADC_COM0_CTL_SHCL_PW(x)                  (x << ADC_COM0_CTL_SHCL_PW_SHIFT)
#define ADC_COM0_CTL_SHCL_SEL                    BIT(3)
#define ADC_COM0_CTL_NDBFM                       BIT(2)
#define ADC_COM0_CTL_DARSEL_SHIFT                0
#define ADC_COM0_CTL_DARSEL_MASK                 (3<<0)
#define ADC_COM0_CTL_DARSEL(x)                   (x << ADC_COM0_CTL_DARSEL_SHIFT)

/*
 * ADC_COM1_CTL
 */
#define ADC_COM1_CTL_ODSC_FSUP                   BIT(23)
#define ADC_COM1_CTL_IS_OPFSUP_SHIFT             20
#define ADC_COM1_CTL_IS_OPFSUP_MASK              (0x7<<20)
#define ADC_COM1_CTL_IS_OPFSUP(x)                (x << ADC_COM1_CTL_IS_OPFSUP_SHIFT)
#define ADC_COM1_CTL_IS_OPVB_SHIFT               16
#define ADC_COM1_CTL_IS_OPVB_MASK                (0x7 << ADC_COM1_CTL_IS_OPVB_SHIFT)
#define ADC_COM1_CTL_IS_OPVB(x)                  (x << ADC_COM1_CTL_IS_OPVB_SHIFT)
#define ADC_COM1_CTL_IS_VBIAS_SHIFT              12
#define ADC_COM1_CTL_IS_VBIAS_MASK               (0xF<<12)
#define ADC_COM1_CTL_IS_VBIAS(x)                 (x << ADC_COM1_CTL_IS_VBIAS_SHIFT)
#define ADC_COM1_CTL_SHCL_SET_SHIFT              8
#define ADC_COM1_CTL_SHCL_SET_MASK               (0xF<<8)
#define ADC_COM1_CTL_SHCL_SET(x)                 (x << ADC_COM1_CTL_SHCL_SET_SHIFT)
#define ADC_COM1_CTL_SHCL_PW_SHIFT               4
#define ADC_COM1_CTL_SHCL_PW_MASK                (0XF<<4)
#define ADC_COM1_CTL_SHCL_PW(x)                  (x << ADC_COM1_CTL_SHCL_PW_SHIFT)
#define ADC_COM1_CTL_SHCL_SEL                    BIT(3)
#define ADC_COM1_CTL_NDBFM                       BIT(2)
#define ADC_COM1_CTL_DARSEL_SHIFT                0
#define ADC_COM1_CTL_DARSEL_MASK                 (3<<0)
#define ADC_COM1_CTL_DARSEL(x)                   (x << ADC_COM1_CTL_DARSEL_SHIFT)

/*
 * ADC_VMIC_CTL
 */
#define ADC_VMIC_CTL_VMIC_BIAS_CTL_SHIFT         (8)
#define ADC_VMIC_CTL_VMIC_BIAS_CTL_MASK          (0x3 << ADC_VMIC_CTL_VMIC_BIAS_CTL_SHIFT)
#define ADC_VMIC_CTL_VMIC_BIAS_CTL(x)            ((x) << ADC_VMIC_CTL_VMIC_BIAS_CTL_SHIFT)
#define ADC_VMIC_CTL_VMIC0_SOFTUP_EN             BIT(7)
#define ADC_VMIC_CTL_VMIC0_VOL_SHIFT             (4) /* VMIC0 output voltage control */
#define ADC_VMIC_CTL_VMIC0_VOL_MASK              (0x3 << ADC_VMIC_CTL_VMIC0_VOL_SHIFT)
#define ADC_VMIC_CTL_VMIC0_VOL(x)                ((x) << ADC_VMIC_CTL_VMIC0_VOL_SHIFT)
#define ADC_VMIC_CTL_VMIC0_RESL                  BIT(3)
#define ADC_VMIC_CTL_VMIC0_FILTER                BIT(2)
#define ADC_VMIC_CTL_VMIC0_EN_SHIFT              (0)
#define ADC_VMIC_CTL_VMIC0_EN_MASK               (0x3 << ADC_VMIC_CTL_VMIC0_EN_SHIFT)
#define ADC_VMIC_CTL_VMIC0_EN(x)                 ((x) << ADC_VMIC_CTL_VMIC0_EN_SHIFT)

/*
 * ADC_REF_LDO_CTL
 */
#define ADC_REF_LDO_CTL_IB_DGB                   BIT(24)
#define ADC_REF_LDO_CTL_AULDO_PD_CTL_SHIFT       (22) /* AULDO pull down current control. 0: small; 3: large */
#define ADC_REF_LDO_CTL_AULDO_PD_CTL_MASK        (0x3 << ADC_REF_LDO_CTL_AULDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_PD_CTL(x)          ((x) << ADC_REF_LDO_CTL_AULDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_VOL_SHIFT          (20) /* AULDO pull down current control. 0: small; 3: large */
#define ADC_REF_LDO_CTL_AULDO_VOL_MASK           (0x3 << ADC_REF_LDO_CTL_AULDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_VOL(x)             ((x) << ADC_REF_LDO_CTL_AULDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_EN_SHIFT           (18) /* AULDO pull down current control. 0: small; 3: large */
#define ADC_REF_LDO_CTL_AULDO_EN_MASK            (0x3 << ADC_REF_LDO_CTL_AULDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_AULDO_EN(x)              ((x) << ADC_REF_LDO_CTL_AULDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_IB_ADLDO_SHIFT           (16) /* AUDIO I bias control */
#define ADC_REF_LDO_CTL_IB_ADLDO_MASK            (0x3 << ADC_REF_LDO_CTL_IB_ADLDO_SHIFT)
#define ADC_REF_LDO_CTL_IB_ADLDO(x)              ((x) << ADC_REF_LDO_CTL_IB_ADLDO_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_PD_CTL_SHIFT       (14) /* AULDO output voltage control */
#define ADC_REF_LDO_CTL_DALDO_PD_CTL_MASK        (0x3 << ADC_REF_LDO_CTL_DALDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_PD_CTL(x)          ((x) << ADC_REF_LDO_CTL_DALDO_PD_CTL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_VOL_SHIFT          (12) /* AULDO output voltage control */
#define ADC_REF_LDO_CTL_DALDO_VOL_MASK           (0x3 << ADC_REF_LDO_CTL_DALDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_VOL(x)             ((x) << ADC_REF_LDO_CTL_DALDO_VOL_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_EN_SHIFT           (10) /* AULDO output voltage control */
#define ADC_REF_LDO_CTL_DALDO_EN_MASK            (0x3 << ADC_REF_LDO_CTL_DALDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_DALDO_EN(x)              ((x) << ADC_REF_LDO_CTL_DALDO_EN_SHIFT)
#define ADC_REF_LDO_CTL_IB_DALD0_SHIFT           (8) /* AULDO enable for ADC */
#define ADC_REF_LDO_CTL_IB_DALD0_MASK            (0x3 << ADC_REF_LDO_CTL_IB_DALD0_SHIFT)
#define ADC_REF_LDO_CTL_IB_DALD0(x)              ((x) << ADC_REF_LDO_CTL_IB_DALD0_SHIFT)
#define ADC_REF_LDO_CTL_VREF_VOL_SHIFT           (4)
#define ADC_REF_LDO_CTL_VREF_VOL_MASK            (0xf << ADC_REF_LDO_CTL_IB_VREF_SHIFT)
#define ADC_REF_LDO_CTL_VREF_VOL(x)              ((x) << ADC_REF_LDO_CTL_IB_VREF_SHIFT)
#define ADC_REF_LDO_CTL_VREF_PD                  BIT(3) /* VREF fastup control */
#define ADC_REF_LDO_CTL_IB_VREF                  BIT(2) /* VREF enable control */
#define ADC_REF_LDO_CTL_VREF_FU                  BIT(1) /* VREF fastup control */
#define ADC_REF_LDO_CTL_VREF_EN                  BIT(0) /* VREF enable control */
//-------------------------------ADC CLK--------------------------------------------------//
/*
 * CMU_ADCCLK
 */
#define CMU_ADCCLK_FIRCLKDIV_SHIFT            (28)
#define CMU_ADCCLK_FIRCLKDIV_MASK             (0xF << CMU_ADCCLK_FIRCLKDIV_SHIFT)
#define CMU_ADCCLK_FIRCLKDIV(x)               (x << CMU_ADCCLK_FIRCLKDIV_SHIFT)
#define CMU_ADCCLK_FIRCLKRVS                  BIT(27)
#define CMU_ADCCLK_FIRCLKEN                   BIT(26)
#define CMU_ADCCLK_ADCCLKDIV_SHIFT            (6)
#define CMU_ADCCLK_ADCCLKDIV_MASK             (0x3 << CMU_ADCCLK_ADCCLKDIV_SHIFT)
#define CMU_ADCCLK_ADCCLKDIV(x)               (x << CMU_ADCCLK_ADCCLKDIV_SHIFT)
#define CMU_ADCCLK_AMICLKRVS                  BIT(5)
#define CMU_ADCCLK_AMICCLKEN                  BIT(4)
#define CMU_ADCCLK_ADCFIFO1CLKEN              BIT(2)
#define CMU_ADCCLK_ADCFIFO0CLKEN              BIT(1)
#define CMU_ADCCLK_ADCCLKSRC                  (0)

/*
 * CMU_DMICCLK
 */
#define CMU_DMICCLK_DMIC23CLKDIV_SHIFT        10
#define CMU_DMICCLK_DMIC23CLKDIV_MASK         (0x3<<10)
#define CMU_DMICCLK_DMIC23CLKDIV(x)            (x<<10)
#define CMU_DMICCLK_DMIC23CLKRVS              BIT(9)
#define CMU_DMICCLK_DMIC23CLKEN               BIT(8)
#define CMU_DMICCLK_DMIC01CLKDIV_SHIFT        6
#define CMU_DMICCLK_DMIC01CLKDIV_MASK         (0x3<<6)
#define CMU_DMICCLK_DMIC01CLKDIV(x)            (x<<6)
#define CMU_DMICCLK_DMIC01CLKRVS              BIT(5)
#define CMU_DMICCLK_DMIC01CLKEN               BIT(4)
#define CMU_DMICCLK_DMICCLKPREDIV             BIT(3)
#define CMU_DMICCLK_DMICOVFS_SHIFT            1
#define CMU_DMICCLK_DMICOVFS_MASK             (0x3<<1)
#define CMU_DMICCLK_DMICOVFS(x)                (x<<1)
#define CMU_DMICCLK_DMICCLKEN                 BIT(0)
/*---------------------------------------------------------------*/

#define ADC_GAIN_MAX 2

typedef struct {
	int16_t ch_again[2];
    int16_t ch_dgain[2];		 
} att_adc_gain_t;

/*
 * enum a_pll_series_e
 * @brief The series of audio pll
 */
typedef enum {
	AUDIOPLL_44KSR = 0, /* 44.1K sample rate seires */
	AUDIOPLL_48KSR /* 48K sample rate series */
} a_pll_series_e;

/*
 * enum a_pll_type_e
 * @brief The audio pll type selection
 */
typedef enum {
	AUDIOPLL_TYPE_0 = 0, /* AUDIO_PLL0 */
	AUDIOPLL_TYPE_1, /* AUDIO_PLL1 */
} a_pll_type_e;

/*
 * enum a_pll_mode_e
 * @brief The mode of audio pll
 */
typedef enum {
	AUDIOPLL_INTEGER_N = 0,  /* integer-N*/
	AUDIOPLL_FRACTIONAL_N    /* fractional-N */
} a_pll_mode_e;

/**
 * enum audio_sr_sel_e
 * @brief The sample rate choices
 */
typedef enum {
	SAMPLE_RATE_8KHZ   = 8,
	SAMPLE_RATE_11KHZ  = 11,   /* 11.025KHz */
	SAMPLE_RATE_12KHZ  = 12,
	SAMPLE_RATE_16KHZ  = 16,
	SAMPLE_RATE_22KHZ  = 22,   /* 22.05KHz */
	SAMPLE_RATE_24KHZ  = 24,
	SAMPLE_RATE_32KHZ  = 32,
	SAMPLE_RATE_44KHZ  = 44,   /* 44.1KHz */
	SAMPLE_RATE_48KHZ  = 48,
	SAMPLE_RATE_64KHZ  = 64,
	SAMPLE_RATE_88KHZ  = 88,   /* 88.2KHz */
	SAMPLE_RATE_96KHZ  = 96,
	SAMPLE_RATE_176KHZ = 176,  /* 176.4KHz */
	SAMPLE_RATE_192KHZ = 192,
} audio_sr_sel_e;

typedef enum
{
    AINCHANNEL_AMIC_L = 0,
    AINCHANNEL_AMIC_R,
    AINCHANNEL_AMIC_LR,
    AINCHANNEL_DMIC_L,
    AINCHANNEL_DMIC_R,
    AINCHANNEL_DMIC_LR,
    AINCHANNEL_I2SRX_MASTER,
    AINCHANNEL_I2SRX_SLAVE,
    AINCHANNEL_MAX,
} ain_channel_e;


typedef enum
{
  INPUTSRC_ONLY_disable,
  INPUTSRC_ONLY_0,
  INPUTSRC_ONLY_1,
  INPUTSRC_ONLY_2,
  INPUTSRC_ONLY_3,
  INPUTSRC_ONLY_4,
  INPUTSRC_ONLY_5,
  INPUTSRC_ONLY_6,
  INPUTSRC_ONLY_7
    
} ain_track_e;

typedef struct
{
    att_adc_gain_t ain_gain;
    ain_track_e ain_track;
    //DMACALLBACK ain_dma_cb;
    
    uint8_t dmic_channel_aligning;
    
    audio_sr_sel_e ain_sample_rate;
    uint8_t *inputsrc_buf;
    uint32_t inputsrc_buf_len;
    
    uint32_t adc_bias;
    uint8_t use_vmic;

    void *reserve;
} ain_channel_param_t;


int32_t  att_phy_audio_adc_disable(ain_track_e channel_id);
int32_t att_phy_audio_adc_enable(ain_track_e channel_id, ain_channel_param_t *channel_param);
int32_t att_phy_audio_adc_start(ain_track_e channel_id);
int att_adc_fifo_enable(void);


#endif
