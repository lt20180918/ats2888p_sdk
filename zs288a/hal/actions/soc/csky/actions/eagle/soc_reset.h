/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file peripheral reset configuration macros for Actions SoC
 */

#ifndef	_ACTIONS_SOC_RESET_H_
#define	_ACTIONS_SOC_RESET_H_


#define RMUNODE	DT_NODELABEL(rmu)

#define RESET_ID_DMAC				0
#define RESET_ID_SD0				4
#define RESET_ID_SD1				5
#define RESET_ID_SPI0				6

#define RESET_ID_SPI2				8
#define RESET_ID_SPI3				9
#define RESET_ID_SPI0CACHE			12

#define RESET_ID_USB0				14
#define RESET_ID_USB0H				15
#define RESET_ID_USB1				16
#define RESET_ID_USB1H				17

#define RESET_ID_LCD				18
#define RESET_ID_SEGLED				19
#define RESET_ID_SE					22

#define RESET_ID_BTHUB				24
#define RESET_ID_BIST				31



#define RESET_ID_PWM0				(0+32)
#define RESET_ID_PWM1				(1+32)
#define RESET_ID_PWM2				(2+32)
#define RESET_ID_PWM3				(3+32)
#define RESET_ID_PWM4				(4+32)
#define RESET_ID_PWM5				(5+32)

#define RESET_ID_TIMER0			(8+32)
#define RESET_ID_TIMER1			(9+32)
#define RESET_ID_TIMER2			(10+32)
#define RESET_ID_TIMER3			(11+32)
#define RESET_ID_TIMER4			(12+32)
#define RESET_ID_TIMER5			(13+32)

#define RESET_ID_UART0				(16+32)
#define RESET_ID_UART1				(17+32)
#define RESET_ID_UART2				(18+32)

#define RESET_ID_I2C0				(20+32)
#define RESET_ID_I2C1				(21+32)
#define RESET_ID_FM				(23+32)
#define RESET_ID_EFUSE				(24+32)
#define RESET_ID_LRADC				(25+32)
#define RESET_ID_LRADC2			(26+32)
#define RESET_ID_AVS				(27+32)
#define RESET_ID_IRC				(28+32)



#define RESET_ID_DSP_ALL 64
#define RESET_ID_DSP_PART 65
#define RESET_ID_AUDIOREF 67
#define RESET_ID_ASRC				68
#define RESET_ID_DAC				69
#define RESET_ID_ADC				70
#define RESET_ID_I2STX0 72
#define RESET_ID_I2STX1 73
#define RESET_ID_I2STX2 74
#define RESET_ID_I2STX3 75
#define RESET_ID_I2STX4 76
#define RESET_ID_I2STX5 77
#define RESET_ID_I2SRX0 80
#define RESET_ID_I2SRX1 81
#define RESET_ID_I2SRX0SRD 82
#define RESET_ID_I2SRX1SRD 83
#define RESET_ID_I2SRX2SRD 84
#define RESET_ID_I2SRX3SRD 85
#define RESET_ID_SPDIFTX			88
#define RESET_ID_SPDIFRX			89
#define RESET_ID_CEC				92
#define RESET_ID_AUCLKCNT0	93
#define RESET_ID_AUCLKCNT1	94
#define RESET_ID_AUCLKCNT2 95

#define	RESET_ID_MAX_ID 95


#ifndef _ASMLANGUAGE

void acts_reset_peripheral_assert(int reset_id);
void acts_reset_peripheral_deassert(int reset_id);
void acts_reset_peripheral(int reset_id);

#endif /* _ASMLANGUAGE */

#endif /* _ACTIONS_SOC_RESET_H_	*/
