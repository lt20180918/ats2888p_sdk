/*
 * Copyright (c) 1997-2015, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SOC_ASRC_H_
#define SOC_ASRC_H_

#define     ASRC_BASE                                                         0xC0080000
#define     ASRC_SEL                                                          (ASRC_BASE+0x0000)
#define     ASRC_AUDIO_SCLK_SEL                                               (ASRC_BASE+0x0004)
#define     ASRC_DEBUG                                                        (ASRC_BASE+0x0008)
#define     ASRC_IO_SEL                                                       (ASRC_BASE+0x000C)
#define     ASRC0_CTL                                                         (ASRC_BASE+0x0100)
#define     ASRC0_FIFO                                                        (ASRC_BASE+0x0104)
#define     ASRC0_FIFO_LEVEL                                                  (ASRC_BASE+0x0108)
#define     ASRC0_INTERRUPT                                                   (ASRC_BASE+0x010C)
#define     ASRC0_FILTER                                                      (ASRC_BASE+0x0110)
#define     ASRC0_DECIMATIONRATIO_L                                           (ASRC_BASE+0x0114)
#define     ASRC0_DECIMATIONRATIO_H                                           (ASRC_BASE+0x0118)
#define     ASRC0_FADE                                                        (ASRC_BASE+0x011C)
#define     ASRC0_PHASE_DELTA                                                 (ASRC_BASE+0x0120)
#define     ASRC0_PHASE_ACC_L                                                 (ASRC_BASE+0x0124)
#define     ASRC0_PHASE_ACC_H                                                 (ASRC_BASE+0x0128)
#define     ASRC0_PHASE_DIFF_L                                                (ASRC_BASE+0x012C)
#define     ASRC0_PHASE_DIFF_H                                                (ASRC_BASE+0x0130)
#define     ASRC0_PHASE_SHIFTBIT                                              (ASRC_BASE+0x0134)
#define     ASRC0_FRAMESIZE                                                   (ASRC_BASE+0x0138)
#define     ASRC0_SHIFT_TABLEBIT                                              (ASRC_BASE+0x013C)
#define     ASRC0_TABLEADDR                                                   (ASRC_BASE+0x0140)
#define     ASRC0_FIFO_IN_DATA                                                (ASRC_BASE+0x0144)
#define     ASRC0_FIFO_OUT_DATA                                               (ASRC_BASE+0x0148)
#define     ASRC0_COEF_STEP_INIT                                              (ASRC_BASE+0x015C)
#define     ASRC0_FADE_GAIN                                                   (ASRC_BASE+0x0160)
#define     ASRC1_CTL                                                         (ASRC_BASE+0x0200)
#define     ASRC1_FIFO                                                        (ASRC_BASE+0x0204)
#define     ASRC1_FIFO_LEVEL                                                  (ASRC_BASE+0x0208)
#define     ASRC1_INTERRUPT                                                   (ASRC_BASE+0x020C)
#define     ASRC1_FILTER                                                      (ASRC_BASE+0x0210)
#define     ASRC1_DECIMATIONRATIO_L                                           (ASRC_BASE+0x0214)
#define     ASRC1_DECIMATIONRATIO_H                                           (ASRC_BASE+0x0218)
#define     ASRC1_FADE                                                        (ASRC_BASE+0x021C)
#define     ASRC1_PHASE_DELTA                                                 (ASRC_BASE+0x0220)
#define     ASRC1_PHASE_ACC_L                                                 (ASRC_BASE+0x0224)
#define     ASRC1_PHASE_ACC_H                                                 (ASRC_BASE+0x0228)
#define     ASRC1_PHASE_DIFF_L                                                (ASRC_BASE+0x022C)
#define     ASRC1_PHASE_DIFF_H                                                (ASRC_BASE+0x0230)
#define     ASRC1_PHASE_SHIFTBIT                                              (ASRC_BASE+0x0234)
#define     ASRC1_FRAMESIZE                                                   (ASRC_BASE+0x0238)
#define     ASRC1_SHIFT_TABLEBIT                                              (ASRC_BASE+0x023C)
#define     ASRC1_TABLEADDR                                                   (ASRC_BASE+0x0240)
#define     ASRC1_FIFO_IN_DATA                                                (ASRC_BASE+0x0244)
#define     ASRC1_FIFO_OUT_DATA                                               (ASRC_BASE+0x0248)
#define     ASRC1_COEF_STEP_INIT                                              (ASRC_BASE+0x025C)
#define     ASRC1_FADE_GAIN                                                   (ASRC_BASE+0x0260)

#define ASRC_INTERRUPT_PHASE_OV                                   5
#define ASRC_INTERRUPT_PHASE_PD                                   4
#define ASRC_INTERRUPT_FADE_END                                   3
#define ASRC_INTERRUPT_OUTFIFO_FULL                               2
#define ASRC_INTERRUPT_INFIFO_EMPTY                               1
#define ASRC_INTERRUPT_FRAME_END                                  0

#endif /* SOC_ASRC_H_ */
