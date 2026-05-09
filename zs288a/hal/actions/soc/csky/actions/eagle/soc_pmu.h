/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions LEOPARD family PMU public APIs
 */

#ifndef _SOC_PMU_H_
#define _SOC_PMU_H_

#include <drivers/pmu.h>

#ifdef __cplusplus
extern "C" {
#endif

//--------------PMUVDD-------------------------------------------//
#define     VOUT_CTL0_SEG_LED_EN                                              BIT(28)
#define     VOUT_CTL0_VDD_SET_READ_e                                          27
#define     VOUT_CTL0_VDD_SET_READ_SHIFT                                      23
#define     VOUT_CTL0_VDD_SET_READ_MASK                                       (0x1F<<23)
#define     VOUT_CTL0_VDD_BYPASS_READ                                         BIT(22)
#define     VOUT_CTL0_VCC_SET_DC5V_e                                          21
#define     VOUT_CTL0_VCC_SET_DC5V_SHIFT                                      19
#define     VOUT_CTL0_VCC_SET_DC5V_MASK                                       (0x7<<19)
#define     VOUT_CTL0_VC18_SW                                                 BIT(18)
#define     VOUT_CTL0_VD12_SW                                                 BIT(17)
#define     VOUT_CTL0_VC18OVSET                                               BIT(16)
#define     VOUT_CTL0_VCC_OC_SET                                              BIT(15)
#define     VOUT_CTL0_VCC_SET_e                                               14
#define     VOUT_CTL0_VCC_SET_SHIFT                                           12
#define     VOUT_CTL0_VCC_SET_MASK                                            (0x7<<12)
#define     VOUT_CTL0_VC18_SET_e                                              11
#define     VOUT_CTL0_VC18_SET_SHIFT                                          10
#define     VOUT_CTL0_VC18_SET_MASK                                           (0x3<<10)
#define     VOUT_CTL0_VD12_25IN                                               BIT(2)
#define     VOUT_CTL0_VD12_25DE                                               BIT(1)

#define     VOUT_CTL1_S1_VD12_SET_READ_e                                      31
#define     VOUT_CTL1_S1_VD12_SET_READ_SHIFT                                  28
#define     VOUT_CTL1_S1_VD12_SET_READ_MASK                                   (0xF<<28)
#define     VOUT_CTL1_S1_VD12_LIMIT_S1                                        BIT(27)
#define     VOUT_CTL1_S1_VDD_BYPASS_LIMIT_S1                                  BIT(26)
#define     VOUT_CTL1_S1_SH_TMODE_S1BT                                        BIT(25)
#define     VOUT_CTL1_S1_SVCC_CAL_S1                                          BIT(24)
#define     VOUT_CTL1_S1_VDD_BYPASS_S1BT_e                                    23
#define     VOUT_CTL1_S1_VDD_BYPASS_S1BT_SHIFT                                22
#define     VOUT_CTL1_S1_VDD_BYPASS_S1BT_MASK                                 (0x3<<22)
#define     VOUT_CTL1_S1_VC18_EN_S1                                           BIT(21)
#define     VOUT_CTL1_S1_EN_LGBIAS_S1BT                                       BIT(20)
#define     VOUT_CTL1_S1_VCCFB_SET_S1BT                                       BIT(19)
#define     VOUT_CTL1_S1_VC18FB_SET_S1BT                                      BIT(18)
#define     VOUT_CTL1_S1_VDDFB_SET_S1BT                                       BIT(16)
#define     VOUT_CTL1_S1_VDD_25SET_S1_e                                       14
#define     VOUT_CTL1_S1_VDD_25SET_S1_SHIFT                                   12
#define     VOUT_CTL1_S1_VDD_25SET_S1_MASK                                    (0x7<<12)
#define     VOUT_CTL1_S1_VD12_SET_S1BT_e                                      11
#define     VOUT_CTL1_S1_VD12_SET_S1BT_SHIFT                                  8
#define     VOUT_CTL1_S1_VD12_SET_S1BT_MASK                                   (0xF<<8)
#define     VOUT_CTL1_S1_VDD_SET_DSP_e                                        7
#define     VOUT_CTL1_S1_VDD_SET_DSP_SHIFT                                    4
#define     VOUT_CTL1_S1_VDD_SET_DSP_MASK                                     (0xF<<4)
#define     VOUT_CTL1_S1_VDD_SET_S1BT_e                                       3
#define     VOUT_CTL1_S1_VDD_SET_S1BT_SHIFT                                   0
#define     VOUT_CTL1_S1_VDD_SET_S1BT_MASK                                    (0xF<<0)

#define     VOUT_CTL1_S1M_VDD_BYPASS_LIMIT_S1M                                BIT(26)
#define     VOUT_CTL1_S1M_SH_TMODE_S1M                                        BIT(25)
#define     VOUT_CTL1_S1M_VDD_BYPASS_S1M_e                                    23
#define     VOUT_CTL1_S1M_VDD_BYPASS_S1M_SHIFT                                22
#define     VOUT_CTL1_S1M_VDD_BYPASS_S1M_MASK                                 (0x3<<22)
#define     VOUT_CTL1_S1M_EN_LGBIAS_S1ML                                      BIT(21)
#define     VOUT_CTL1_S1M_EN_LGBIAS_S1M                                       BIT(20)
#define     VOUT_CTL1_S1M_VCCFB_SET_S1M                                       BIT(19)
#define     VOUT_CTL1_S1M_VC18FB_SET_S1M                                      BIT(18)
#define     VOUT_CTL1_S1M_VDDFB_SET_S1M                                       BIT(16)
#define     VOUT_CTL1_S1M_VD12_TEMP_e                                         15
#define     VOUT_CTL1_S1M_VD12_TEMP_SHIFT                                     14
#define     VOUT_CTL1_S1M_VD12_TEMP_MASK                                      (0x3<<14)
#define     VOUT_CTL1_S1M_VDD_TEMP_e                                          13
#define     VOUT_CTL1_S1M_VDD_TEMP_SHIFT                                      12
#define     VOUT_CTL1_S1M_VDD_TEMP_MASK                                       (0x3<<12)
#define     VOUT_CTL1_S1M_VD12_SET_S1M_e                                      11
#define     VOUT_CTL1_S1M_VD12_SET_S1M_SHIFT                                  8
#define     VOUT_CTL1_S1M_VD12_SET_S1M_MASK                                   (0xF<<8)
#define     VOUT_CTL1_S1M_VDD_SET_S1ML_e                                      7
#define     VOUT_CTL1_S1M_VDD_SET_S1ML_SHIFT                                  4
#define     VOUT_CTL1_S1M_VDD_SET_S1ML_MASK                                   (0xF<<4)
#define     VOUT_CTL1_S1M_VDD_SET_S1M_e                                       3
#define     VOUT_CTL1_S1M_VDD_SET_S1M_SHIFT                                   0
#define     VOUT_CTL1_S1M_VDD_SET_S1M_MASK                                    (0xF<<0)

#define     VOUT_CTL1_S3_VDD_BYPASS_LIMIT_S3                                  BIT(26)
#define     VOUT_CTL1_S3_SH_TMODE_S3                                          BIT(25)
#define     VOUT_CTL1_S3_SVCC_CAL_S3                                          BIT(24)
#define     VOUT_CTL1_S3_VDD_BYPASS_S3_e                                      23
#define     VOUT_CTL1_S3_VDD_BYPASS_S3_SHIFT                                  22
#define     VOUT_CTL1_S3_VDD_BYPASS_S3_MASK                                   (0x3<<22)
#define     VOUT_CTL1_S3_VC18_EN_S3                                           BIT(21)
#define     VOUT_CTL1_S3_BIAS_S3                                              BIT(20)
#define     VOUT_CTL1_S3_VCCFB_SET_S3                                         BIT(19)
#define     VOUT_CTL1_S3_VC18FB_SET_S3                                        BIT(18)
#define     VOUT_CTL1_S3_VDDFB_SET_S3                                         BIT(16)
#define     VOUT_CTL1_S3_VD12_SET_S3_HOSCEN_e                                 14
#define     VOUT_CTL1_S3_VD12_SET_S3_HOSCEN_SHIFT                             12
#define     VOUT_CTL1_S3_VD12_SET_S3_HOSCEN_MASK                              (0x7<<12)
#define     VOUT_CTL1_S3_VD12_SET_S3_e                                        10
#define     VOUT_CTL1_S3_VD12_SET_S3_SHIFT                                    8
#define     VOUT_CTL1_S3_VD12_SET_S3_MASK                                     (0x7<<8)
#define     VOUT_CTL1_S3_VDD_SET_S3_HOSCEN_e                                  6
#define     VOUT_CTL1_S3_VDD_SET_S3_HOSCEN_SHIFT                              4
#define     VOUT_CTL1_S3_VDD_SET_S3_HOSCEN_MASK                               (0x7<<4)
#define     VOUT_CTL1_S3_VDD_SET_S3_e                                         2
#define     VOUT_CTL1_S3_VDD_SET_S3_SHIFT                                     0
#define     VOUT_CTL1_S3_VDD_SET_S3_MASK                                      (0x7<<0)

#define     PMU_DET_COUNTER8HZ_PD                                             BIT(12)
#define     PMU_DET_S1MAIN_REQ                                                BIT(11)
#define     PMU_DET_S1BT_REQ                                                  BIT(10)
#define     PMU_DET_DC5VIN_DET_ANALOG                                         BIT(1)
#define     PMU_DET_DC5VIN_DET                                                BIT(0)
#define     PMU_DC5V_DET_COUNTER8HZ_PD                                        BIT(12)
#define     PMU_DC5V_DET_DC5VIN_DET                                           BIT(0)

#define     PMU_INTMASK_COUNTER8HZ_INTEN                                      BIT(14)
#define     PMU_INTMASK_REMOTE2_INTEN                                         BIT(12)
#define     PMU_INTMASK_REMOTE1_INTEN                                         BIT(11)
#define     PMU_INTMASK_DC5VCMP_INTEN                                         BIT(10)
#define     PMU_INTMASK_CHIPEN_DOWN_INTEN                                     BIT(9)
#define     PMU_INTMASK_CHIPEN_UP_INTEN                                       BIT(8)
#define     PMU_INTMASK_ONOFF_P_INTEN                                         BIT(7)
#define     PMU_INTMASK_WIO0LV_INTEN                                          BIT(6)
#define     PMU_INTMASK_ALARM8HZ_INTEN                                        BIT(4)
#define     PMU_INTMASK_DC5VOUT_INTEN                                         BIT(3)
#define     PMU_INTMASK_DC5VIN_INTEN                                          BIT(2)
#define     PMU_INTMASK_ONOFF_S_INTEN                                         BIT(1)
#define     PMU_INTMASK_ONOFF_L_INTEN                                         BIT(0)

#define     DCDC_VC18_CTL_EN_OCP                                              BIT(31)
#define     DCDC_VC18_CTL_OCP_S_L_e                                           30
#define     DCDC_VC18_CTL_OCP_S_L_SHIFT                                       29
#define     DCDC_VC18_CTL_OCP_S_L_MASK                                        (0x3<<29)
#define     DCDC_VC18_CTL_EN_RING                                             BIT(28)
#define     DCDC_VC18_CTL_PMOS_DT                                             BIT(26)
#define     DCDC_VC18_CTL_NMOS_DT                                             BIT(24)
#define     DCDC_VC18_CTL_CH_RIPPLE_SEL_e                                     23
#define     DCDC_VC18_CTL_CH_RIPPLE_SEL_SHIFT                                 22
#define     DCDC_VC18_CTL_CH_RIPPLE_SEL_MASK                                  (0x3<<22)
#define     DCDC_VC18_CTL_OFFMIN_SEL_e                                        21
#define     DCDC_VC18_CTL_OFFMIN_SEL_SHIFT                                    20
#define     DCDC_VC18_CTL_OFFMIN_SEL_MASK                                     (0x3<<20)
#define     DCDC_VC18_CTL_EN_IZERO                                            BIT(19)
#define     DCDC_VC18_CTL_EN_ZRCL                                             BIT(18)
#define     DCDC_VC18_CTL_IZ_SEL                                              BIT(17)
#define     DCDC_VC18_CTL_IZSL_e                                              16
#define     DCDC_VC18_CTL_IZSL_SHIFT                                          11
#define     DCDC_VC18_CTL_IZSL_MASK                                           (0x3F<<11)
#define     DCDC_VC18_CTL_ONTIME_SEL_e                                        10
#define     DCDC_VC18_CTL_ONTIME_SEL_SHIFT                                    8
#define     DCDC_VC18_CTL_ONTIME_SEL_MASK                                     (0x7<<8)
#define     DCDC_VC18_CTL_BIASSET                                             BIT(7)
#define     DCDC_VC18_CTL_EN_EATOFF                                           BIT(6)
#define     DCDC_VC18_CTL_TCM1                                                BIT(5)
#define     DCDC_VC18_CTL_TCM2                                                BIT(4)

#define     DCDC_VD12_CTL_EN_OCP                                              BIT(31)
#define     DCDC_VD12_CTL_OCP_S_L_e                                           30
#define     DCDC_VD12_CTL_OCP_S_L_SHIFT                                       29
#define     DCDC_VD12_CTL_OCP_S_L_MASK                                        (0x3<<29)
#define     DCDC_VD12_CTL_EN_RING                                             BIT(28)
#define     DCDC_VD12_CTL_PMOS_DT                                             BIT(26)
#define     DCDC_VD12_CTL_NMOS_DT                                             BIT(24)
#define     DCDC_VD12_CTL_CH_RIPPLE_SEL_e                                     23
#define     DCDC_VD12_CTL_CH_RIPPLE_SEL_SHIFT                                 22
#define     DCDC_VD12_CTL_CH_RIPPLE_SEL_MASK                                  (0x3<<22)
#define     DCDC_VD12_CTL_OFFMIN_SEL_e                                        21
#define     DCDC_VD12_CTL_OFFMIN_SEL_SHIFT                                    20
#define     DCDC_VD12_CTL_OFFMIN_SEL_MASK                                     (0x3<<20)
#define     DCDC_VD12_CTL_EN_IZERO                                            BIT(19)
#define     DCDC_VD12_CTL_EN_ZRCL                                             BIT(18)
#define     DCDC_VD12_CTL_IZ_SEL                                              BIT(17)
#define     DCDC_VD12_CTL_IZSL_e                                              16
#define     DCDC_VD12_CTL_IZSL_SHIFT                                          11
#define     DCDC_VD12_CTL_IZSL_MASK                                           (0x3F<<11)
#define     DCDC_VD12_CTL_ONTIME_SEL_e                                        10
#define     DCDC_VD12_CTL_ONTIME_SEL_SHIFT                                    8
#define     DCDC_VD12_CTL_ONTIME_SEL_MASK                                     (0x7<<8)
#define     DCDC_VD12_CTL_BIASSET                                             BIT(7)
#define     DCDC_VD12_CTL_EN_EATOFF                                           BIT(6)
#define     DCDC_VD12_CTL_TCM1                                                BIT(5)
#define     DCDC_VD12_CTL_TCM2                                                BIT(4)

#define     PWRGATE_DIG_MAINCPU_PG                                               BIT(31)
#define     PWRGATE_DIG_RAM0_MAIN_FORCE                                       BIT(30)
#define     PWRGATE_DIG_SHARERAM_FORCE                                        BIT(24)
#define     PWRGATE_DIG_RAM_AUTOSLEEP                                         BIT(23)

#define     PWRGATE_DIG_ACK_MAINCPU_ACK                                          BIT(31)

#define     RAM_SHUTDOWN_RAM_USB1_SD                                          BIT(27)
#define     RAM_SHUTDOWN_RAM_USB0_SD                                          BIT(26)
#define     RAM_SHUTDOWN_SHARERAM_SD                                          BIT(17)
#define     RAM_SHUTDOWN_RAM13_SD                                             BIT(13)
#define     RAM_SHUTDOWN_RAM12_SD                                             BIT(12)
#define     RAM_SHUTDOWN_RAM11_SD                                             BIT(11)
#define     RAM_SHUTDOWN_RAM10_SD                                             BIT(10)
#define     RAM_SHUTDOWN_RAM9_SD                                              BIT(9)
#define     RAM_SHUTDOWN_RAM8_SD                                              BIT(8)
#define     RAM_SHUTDOWN_RAM7_SD                                              BIT(7)
#define     RAM_SHUTDOWN_RAM6_SD                                              BIT(6)
#define     RAM_SHUTDOWN_RAM5_SD                                              BIT(5)
#define     RAM_SHUTDOWN_RAM4_SD                                              BIT(4)
#define     RAM_SHUTDOWN_RAM3_SD                                              BIT(3)
#define     RAM_SHUTDOWN_RAM2_SD                                              BIT(2)
#define     RAM_SHUTDOWN_RAM1_SD                                              BIT(1)
#define     RAM_SHUTDOWN_RAM0_SD                                              BIT(0)

#define     RAM_DEEPSLEEP_RAM_USB1_DS                                         BIT(27)
#define     RAM_DEEPSLEEP_RAM_USB0_DS                                         BIT(26)
#define     RAM_DEEPSLEEP_SHARERAM_DS                                         BIT(17)
#define     RAM_DEEPSLEEP_RAM13_DS                                            BIT(13)
#define     RAM_DEEPSLEEP_RAM12_DS                                            BIT(12)
#define     RAM_DEEPSLEEP_RAM11_DS                                            BIT(11)
#define     RAM_DEEPSLEEP_RAM10_DS                                            BIT(10)
#define     RAM_DEEPSLEEP_RAM9_DS                                             BIT(9)
#define     RAM_DEEPSLEEP_RAM8_DS                                             BIT(8)
#define     RAM_DEEPSLEEP_RAM7_DS                                             BIT(7)
#define     RAM_DEEPSLEEP_RAM6_DS                                             BIT(6)
#define     RAM_DEEPSLEEP_RAM5_DS                                             BIT(5)
#define     RAM_DEEPSLEEP_RAM4_DS                                             BIT(4)
#define     RAM_DEEPSLEEP_RAM3_DS                                             BIT(3)
#define     RAM_DEEPSLEEP_RAM2_DS                                             BIT(2)
#define     RAM_DEEPSLEEP_RAM1_DS                                             BIT(1)
#define     RAM_DEEPSLEEP_RAM0_DS                                             BIT(0)

#define     RAM_LIGHTSLEEP_RAM_USB1_LS                                        BIT(27)
#define     RAM_LIGHTSLEEP_RAM_USB0_LS                                        BIT(26)
#define     RAM_LIGHTSLEEP_SHARERAM_LS                                        BIT(17)
#define     RAM_LIGHTSLEEP_RAM13_LS                                           BIT(13)
#define     RAM_LIGHTSLEEP_RAM12_LS                                           BIT(12)
#define     RAM_LIGHTSLEEP_RAM11_LS                                           BIT(11)
#define     RAM_LIGHTSLEEP_RAM10_LS                                           BIT(10)
#define     RAM_LIGHTSLEEP_RAM9_LS                                            BIT(9)
#define     RAM_LIGHTSLEEP_RAM8_LS                                            BIT(8)
#define     RAM_LIGHTSLEEP_RAM7_LS                                            BIT(7)
#define     RAM_LIGHTSLEEP_RAM6_LS                                            BIT(6)
#define     RAM_LIGHTSLEEP_RAM5_LS                                            BIT(5)
#define     RAM_LIGHTSLEEP_RAM4_LS                                            BIT(4)
#define     RAM_LIGHTSLEEP_RAM3_LS                                            BIT(3)
#define     RAM_LIGHTSLEEP_RAM2_LS                                            BIT(2)
#define     RAM_LIGHTSLEEP_RAM1_LS                                            BIT(1)
#define     RAM_LIGHTSLEEP_RAM0_LS                                            BIT(0)

//--------------PMUSVCC-------------------------------------------//
//--------------Bits Location------------------------------------------//
#define     BDG_CTL_BDG_RF_e                                             28
#define     BDG_CTL_BDG_RF_SHIFT                                         24
#define     BDG_CTL_BDG_RF_MASK                                          (0x1F<<24)
#define     BDG_CTL_SVCC_SHIPPING                                        BIT(23)
#define     BDG_CTL_LDOBIAS_SEL_e                                        22
#define     BDG_CTL_LDOBIAS_SEL_SHIFT                                    21
#define     BDG_CTL_LDOBIAS_SEL_MASK                                     (0x3<<21)
#define     BDG_CTL_VCCBIAS_SEL_e                                        20
#define     BDG_CTL_VCCBIAS_SEL_SHIFT                                    19
#define     BDG_CTL_VCCBIAS_SEL_MASK                                     (0x3<<19)
#define     BDG_CTL_SVCC_IBSET                                           BIT(18)
#define     BDG_CTL_RFBGR_BUF                                            BIT(16)
#define     BDG_CTL_SVCC_CAL_e                                           15
#define     BDG_CTL_SVCC_CAL_SHIFT                                       12
#define     BDG_CTL_SVCC_CAL_MASK                                        (0xF<<12)
#define     BDG_CTL_TEMP_RFBGR_e                                         11
#define     BDG_CTL_TEMP_RFBGR_SHIFT                                     9
#define     BDG_CTL_TEMP_RFBGR_MASK                                      (0x7<<9)
#define     BDG_CTL_TEMP_SET_e                                           8
#define     BDG_CTL_TEMP_SET_SHIFT                                       6
#define     BDG_CTL_TEMP_SET_MASK                                        (0x7<<6)
#define     BDG_CTL_SH_BUF                                               BIT(5)
#define     BDG_CTL_BDG_VOL_e                                            4
#define     BDG_CTL_BDG_VOL_SHIFT                                        0
#define     BDG_CTL_BDG_VOL_MASK                                         (0x1F<<0)

#define     SYSTEM_SET_DC5VPD_SET_e                                      31
#define     SYSTEM_SET_DC5VPD_SET_SHIFT                                  30
#define     SYSTEM_SET_DC5VPD_SET_MASK                                   (0x3<<30)
#define     SYSTEM_SET_DC5VPAT_RST_EN                                    BIT(29)
#define     SYSTEM_SET_DC5VIN_RST_DELAY                                  BIT(28)
#define     SYSTEM_SET_DC5VIN_RST_EN                                     BIT(27)
#define     SYSTEM_SET_ONOFF_SEL_e                                       26
#define     SYSTEM_SET_ONOFF_SEL_SHIFT                                   25
#define     SYSTEM_SET_ONOFF_SEL_MASK                                    (0x3<<25)
#define     SYSTEM_SET_SIM_A_EN                                          BIT(24)
#define     SYSTEM_SET_ONOFF_PRESS_TIME_e                                23
#define     SYSTEM_SET_ONOFF_PRESS_TIME_SHIFT                            21
#define     SYSTEM_SET_ONOFF_PRESS_TIME_MASK                             (0x7<<21)
#define     SYSTEM_SET_ONOFF_RST_EN_e                                    20
#define     SYSTEM_SET_ONOFF_RST_EN_SHIFT                                19
#define     SYSTEM_SET_ONOFF_RST_EN_MASK                                 (0x3<<19)
#define     SYSTEM_SET_ONOFF_RST_EN(x)                                   ((x)<<19)
#define     SYSTEM_SET_ONOFF_RST_TIME                                    BIT(18)
#define     SYSTEM_SET_ONOFF_PRES                                        BIT(17)
#define     SYSTEM_SET_PULLR_SEL                                         BIT(16)
#define     SYSTEM_SET_CHIPEN_UP_TIME                                    BIT(15)
#define     SYSTEM_SET_CHIPEN_DOWN_TIME_e                                14
#define     SYSTEM_SET_CHIPEN_DOWN_TIME_SHIFT                            13
#define     SYSTEM_SET_CHIPEN_DOWN_TIME_MASK                             (0x3<<13)
#define     SYSTEM_SET_CHIPEN_WAKE_SEL                                   BIT(12)
#define     SYSTEM_SET_LB_EN                                             BIT(11)
#define     SYSTEM_SET_LB_VOL_e                                          10
#define     SYSTEM_SET_LB_VOL_SHIFT                                      9
#define     SYSTEM_SET_LB_VOL_MASK                                       (0x3<<9)
#define     SYSTEM_SET_OC_EN                                             BIT(8)
#define     SYSTEM_SET_LVPRO_EN                                          BIT(7)
#define     SYSTEM_SET_ANA_DET_T                                         BIT(6)
#define     SYSTEM_SET_VC18SPD                                           BIT(5)
#define     SYSTEM_SET_VD12SPD                                           BIT(4)
#define     SYSTEM_SET_VDDSPD                                            BIT(3)
#define     SYSTEM_SET_VCCSPD                                            BIT(2)
#define     SYSTEM_SET_CHIPEN_STATE                                      BIT(0)

#define     POWER_CTL_S4CLK_SEL                                          BIT(1)
#define     POWER_CTL_EN_S4                                              BIT(0)

#define     WAKE_CTL_REMOTE2_SEL                                         BIT(21)
#define     WAKE_CTL_REMOTE2_VOL                                         BIT(20)
#define     WAKE_CTL_WIO0LV_VOL_e                                        19
#define     WAKE_CTL_WIO0LV_VOL_SHIFT                                    18
#define     WAKE_CTL_WIO0LV_VOL_MASK                                     (0x3<<18)
#define     WAKE_CTL_DC5VCMP_VOL_e                                       17
#define     WAKE_CTL_DC5VCMP_VOL_SHIFT                                   16
#define     WAKE_CTL_DC5VCMP_VOL_MASK                                    (0x3<<16)
#define     WAKE_CTL_VCCLDO_PDCTL                                        BIT(15)
#define     WAKE_CTL_VDDLDO_PDCTL                                        BIT(14)
#define     WAKE_CTL_BATWK_EN                                            BIT(13)
#define     WAKE_CTL_REMOTE2_WKEN                                        BIT(12)
#define     WAKE_CTL_REMOTE_WKEN                                         BIT(11)
#define     WAKE_CTL_DC5VCMP_WKEN                                        BIT(10)
#define     WAKE_CTL_DC5VCMP_SEL                                         BIT(9)
#define     WAKE_CTL_WIO0LV_DETEN                                        BIT(8)
#define     WAKE_CTL_DC5V_OUT_SETIN                                      BIT(7)
#define     WAKE_CTL_WIO0LV_WKEN                                         BIT(6)
#define     WAKE_CTL_WIO_WKEN                                            BIT(5)
#define     WAKE_CTL_ALARM8HZ_WKEN                                       BIT(4)
#define     WAKE_CTL_DC5VOUT_WKEN                                        BIT(3)
#define     WAKE_CTL_DC5VIN_WKEN                                         BIT(2)
#define     WAKE_CTL_SHORT_WKEN                                          BIT(1)
#define     WAKE_CTL_LONG_WKEN                                           BIT(0)

#define     WAKE_PD_PRST_PD                                              BIT(25)
#define     WAKE_PD_CHIPEN_RST_PD                                        BIT(24)
#define     WAKE_PD_DC5VPAT_RST_PD                                       BIT(23)
#define     WAKE_PD_ONOFF_8S_RESET                                       BIT(22)
#define     WAKE_PD_ONOFF_RESET                                          WAKE_PD_ONOFF_8S_RESET
#define     WAKE_PD_WD_RST_PD                                            BIT(21)
#define     WAKE_PD_DC5VIN_RST_PD                                        BIT(20)
#define     WAKE_PD_POWEROK_PD                                           BIT(19)
#define     WAKE_PD_LB_PD                                                BIT(18)
#define     WAKE_PD_OC_PD                                                BIT(17)
#define     WAKE_PD_LVPRO_PD                                             BIT(16)
#define     WAKE_PD_RESTART_PD                                           BIT(15)
#define     WAKE_PD_CHIPEN_OFF_PD                                        BIT(14)
#define     WAKE_PD_BATWK_PD                                             BIT(13)
#define     WAKE_PD_REMOTE2_PD                                           BIT(12)
#define     WAKE_PD_REMOTE_PD                                            BIT(11)
#define     WAKE_PD_DC5VCMP_PD                                           BIT(10)
#define     WAKE_PD_CHIPEN_DOWN_PD                                       BIT(9)
#define     WAKE_PD_CHIPEN_UP_PD                                         BIT(8)
#define     WAKE_PD_ONOFF_P_PD                                           BIT(7)
#define     WAKE_PD_WIO0LV_PD                                            BIT(6)
#define     WAKE_PD_WIO_PD                                               BIT(5)
#define     WAKE_PD_ALARM8HZ_PD                                          BIT(4)
#define     WAKE_PD_DC5VOUT_PD                                           BIT(3)
#define     WAKE_PD_DC5VIN_PD                                            BIT(2)
#define     WAKE_PD_ONOFF_S_PD                                           BIT(1)
#define     WAKE_PD_ONOFF_L_PD                                           BIT(0)

#define     COUNTER8HZ_CLK_SEL                                           BIT(27)
#define     COUNTER8HZ_COUNTER_EN                                        BIT(26)
#define     COUNTER8HZ_COUNTER_VAL_e                                     25
#define     COUNTER8HZ_COUNTER_VAL_SHIFT                                 0
#define     COUNTER8HZ_COUNTER_VAL_MASK                                  (0x3FFFFFF<<0)

#define     ALARM8HZ_ALARM8HZ_PD                                         BIT(26)
#define     ALARM8HZ_ALARM_VAL_e                                         25
#define     ALARM8HZ_ALARM_VAL_SHIFT                                     0
#define     ALARM8HZ_ALARM_VAL_MASK                                      (0x3FFFFFF<<0)
#define     ALARM8HZ_VAL_MAX									         (0x3FFFFFF)

#define     REG_BKUP_REG_SVCC_e                                          31
#define     REG_BKUP_REG_SVCC_SHIFT                                      0
#define     REG_BKUP_REG_SVCC_MASK                                       (0xFFFFFFFF<<0)

/* Max cycles of counter8hz, bit0~25 */
#define PMU_COUTNER8HZ_MAX          (0x3FFFFFF)

/* @brief Register the device that PMU start to monitor */
int soc_pmu_register_notify(struct detect_param_t *param);

/* @brief Unregister the device that PMU stop to monitor */
void soc_pmu_unregister_notify(uint8_t detect_dev);

/* @brief Get the wakeup source caused by system power up */
//uint32_t soc_pmu_get_wakeup_source(void);

/* @brief return the wakeup setting by system startup */
uint32_t soc_pmu_get_wakeup_setting(void);

/* @brief check if system wakeup by RTC alarm */
bool soc_pmu_is_alarm_wakeup(void);

/* @brief get the current DC5V status of plug in or out  and if retval of status is 1 indicates that plug-in*/
bool soc_pmu_get_dc5v_status(void);

/* @brief configure the long press on-off key time */
void soc_pmu_config_onoffkey_function(uint8_t val, uint8_t low_high);

/* @brief check long onoff reset func, if clear, set */
void soc_pmu_check_onoff_reset_func(void);

/* @brief configure the long press on-off key time */
void soc_pmu_config_onoffkey_time(uint8_t val);

/* @brief check if the onoff key has been pressed or not */
bool soc_pmu_is_onoff_key_pressed(uint8_t low_high);

/* @brief configure the on-off key reset time */
void soc_pmu_config_onoffrst_time(uint8_t val);

void soc_pmu_config_onoffkey_threshold(uint8_t val);

/* @brief counter 8hz clock enable */
void soc_pmu_counter8hz_enable(void);

/* @brief get counter8hz and the retval is by cycles */
int soc_pmu_get_counter8hz_cycles(bool is_sync);

/*@brief 8hzchcle cal to ms by rc32k 
rc32k_sum = rc32k_old + rc32k_new 
*/
uint32_t sys_pmu_8hzcycle_to_ms(uint32_t cycle, uint32_t rc32k_sum);

/* @brief enable PMU alarm 8hz */
int soc_pmu_alarm8hz_enable(uint32_t alarm_msec);

/* @brief disable PMU alarm8hz */
void soc_pmu_alarm8hz_disable(void);

/* @brief get alarm8hz cycles */
int soc_pmu_get_alarm8hz(void);

/* @brief get current rc32k freq by hosc count, cal_cyc is rc32k cycle */
uint32_t acts_clock_rc32k_set_cal_cyc(uint32_t cal_cyc);

/* @brief get calibrate mul rc32k by hosc return hosc/rc32k */
uint32_t soc_rc32K_mutiple_hosc(void);

/* @brief get rc32k freq */
uint32_t soc_rc32K_freq(void);

/* @brief get S1 VDD voltage  */
uint32_t soc_pmu_get_vdd_voltage(enum pmu_vdd_detect_mode mode);

/* @brief set S1 VDD voltage  */
void soc_pmu_set_vdd_voltage(uint32_t volt_mv);

void soc_pmu_set_vd12_voltage(uint32_t volt_mv);

/* @brief get temperature degrees (multiply 10) in centigrade and if retval is negative will get error */
int soc_pmu_get_temperature(void);

#ifdef __cplusplus
}
#endif

#endif /* _SOC_PMU_H_ */
