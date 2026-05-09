/*
 * Copyright (c) 2023, Actions Semiconductor Co., Ltd
 * All rights reserved.
 *
 * SPDX-License-Identifier: BSD-3-Clause
 */

#ifndef ACTS_GPIO_H__
#define ACTS_GPIO_H__

#ifdef CONFIG_CSKY
#include <drivers/gpio/acts_gpio_eagle.h>
#else
#include <zephyr/irq.h>
#include <zephyr/arch/common/sys_io.h>
#include <soc.h>
#include <zephyr/devicetree.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GPIONODE(idx)	DT_NODELABEL(gpio##idx)

#define GPIO_CTL0				0x0
#define GPIO_ODAT0				0x200
#define GPIO_BSR0				0x210
#define GPIO_BRR0				0x220
#define GPIO_IDAT0				0x230
#define GPIO_IRQ_PD0			0x240

#define GPIO_REG_CTL(base, pin)			((base) + GPIO_CTL0 + (pin) * 4)
#define GPIO_REG_ODAT(base, pin)		((base) + GPIO_ODAT0 + (pin) / 32 * 4)
#define GPIO_REG_IDAT(base, pin)		((base) + GPIO_IDAT0 + (pin) / 32 * 4)
#define GPIO_REG_BSR(base, pin)			((base) + GPIO_BSR0 + (pin) / 32 * 4)
#define GPIO_REG_BRR(base, pin)			((base) + GPIO_BRR0 + (pin) / 32 * 4)
#define GPIO_REG_IRQ_PD(base, pin)		((base) + GPIO_IRQ_PD0 + (pin) / 32 * 4)
#define GPIO_BIT(pin)					(1 << ((pin) % 32))

#define GPION_CTL(n)					GPIO_REG_CTL(GPIO_REG_BASE,n)
#define GPION_ODAT(n)					GPIO_REG_ODAT(GPIO_REG_BASE,n)
#define GPION_IDAT(n)					GPIO_REG_IDAT(GPIO_REG_BASE,n)
#define GPION_BSR(n)					GPIO_REG_BSR(GPIO_REG_BASE,n)
#define GPION_BRR(n)					GPIO_REG_BRR(GPIO_REG_BASE,n)
#define GPION_IRQ_PD(n)					GPIO_REG_IRQ_PD(GPIO_REG_BASE,n)


#define GPIO_PIN_INTCMSK_Pos (25)
#define GPIO_PIN_INTCMSK_Msk (0x1UL << GPIO_PIN_INTCMSK_Pos)

#define GPIO_PIN_TRIGCTL_Pos (21)
#define GPIO_PIN_TRIGCTL_Msk (0x7UL << GPIO_PIN_TRIGCTL_Pos)

#define GPIO_PIN_INTCEN_Pos (20)
#define GPIO_PIN_INTCEN_Msk (0x1UL << GPIO_PIN_INTCEN_Pos)

#define GPIO_PIN_SMIT_Pos (17)
#define GPIO_PIN_SMIT_Msk (0x1UL << GPIO_PIN_SMIT_Pos)

#define GPIO_PIN_SR_Pos (15)
#define GPIO_PIN_SR_Msk (0x1UL << GPIO_PIN_SR_Pos)

#define GPIO_PIN_DRIVER_Pos (12)
#define GPIO_PIN_DRIVER_Msk (0x3UL << GPIO_PIN_DRIVER_Pos)

#define GPIO_PIN_PUPDEN_Pos (11)
#define GPIO_PIN_PUPDEN_Msk (0x1UL << GPIO_PIN_PUPDEN_Pos)

#define GPIO_PIN_PUPDSET_Pos (10)
#define GPIO_PIN_PUPDSET_Msk (0x1UL << GPIO_PIN_PUPDSET_Pos)

#define GPIO_PIN_PUSEL_Pos (9)
#define GPIO_PIN_PUSEL_Msk (0x1UL << GPIO_PIN_PUSEL_Pos)

#define GPIO_PIN_GPIOINEN_Pos (7)
#define GPIO_PIN_GPIOINEN_Msk (0x1UL << GPIO_PIN_GPIOINEN_Pos)

#define GPIO_PIN_GPIOOUTEN_Pos (6)
#define GPIO_PIN_GPIOOUTEN_Msk (0x1UL << GPIO_PIN_GPIOOUTEN_Pos)

#define GPIO_PIN_GPIOMFP_Pos (0)
#define GPIO_PIN_GPIOMFP_Msk (0x3FUL << GPIO_PIN_GPIOMFP_Pos)

#define GPIO_MFP_NOUPDATE (0xff)

#define WIO_DELAY_TIME    200

/** @brief GPIO INTC Mask definitions. */
typedef enum
{
    ACTS_GPIO_INTC_MASK = 0, ///< Don't Send interrupt to INTC.
    ACTS_GPIO_INTC_SEND = 1, ///< Send interrupt to INTC.
    ACTS_GPIO_INTC_NOUPDATE = 0xff, ///< Reg bit not update.
} acts_gpio_intc_mask_t;

/** @brief GPIO TRIG Control definitions. */
typedef enum
{
    ACTS_GPIO_TRIG_RISING = 0, ///< rising edge trigger irq.
    ACTS_GPIO_TRIG_FALLING = 1, ///< falling edge trigger irq.
    ACTS_GPIO_TRIG_DUAL = 2, ///< dual edge trigger irq.
    ACTS_GPIO_TRIG_HIGH = 3, ///< high level trigger irq.   
    ACTS_GPIO_TRIG_LOW = 4, ///< low level trigger irq. 
    ACTS_GPIO_TRIG_NOUPDATE = 0xff, ///< Reg bit not update. 
} acts_gpio_trig_ctl_t;

/** @brief GPIO INTC Enable definitions. */
typedef enum
{
    ACTS_GPIO_INTC_DISABLE = 0, ///< don't generate IRQ pending and don't send irq to INTC.
    ACTS_GPIO_INTC_ENABLE = 1, ///< generate IRQ pending When gpio trigger event detect. 
    ACTS_GPIO_INTCEN_NOUPDATE = 0xff, ///< Reg bit not update. 
} acts_gpio_intc_en_t;

/** @brief GPIO Schmitt Enable definitions. */
typedef enum
{
    ACTS_GPIO_SMIT_DISABLE = 0, ///< Pad Schmitt disable.
    ACTS_GPIO_SMIT_ENABLE = 1, ///< Pad Schmitt enable. 
    ACTS_GPIO_SMIT_NOUPDATE = 0xff, ///< Reg bit not update. 
} acts_gpio_smit_en_t;

/** @brief GPIO Slew Rate Control definitions. */
typedef enum
{
    ACTS_GPIO_SR_FAST = 0, ///< Fast Slew Rate.
    ACTS_GPIO_SR_SLOW = 1, ///< Slow Slew Rate. 
    ACTS_GPIO_SR_NOUPDATE = 0xff, ///< Reg bit not update. 
} acts_gpio_sr_cfg_t;

/** @brief Enumerator used for selecting output drive mode. */
typedef enum
{
    IO_DRIVE_LEVEL1 = 0, /* Level1 for GPIO, Level1 for WIO */
	IO_DRIVE_LEVEL2 = 1, /* Level2 for GPIO, Level2 for WIO */
	IO_DRIVE_LEVEL3 = 2, /* Level4 for GPIO, Level3 for WIO */
	IO_DRIVE_LEVEL4 = 3, /* Level6 for GPIO, Level4 for WIO */
	IO_DRIVE_NOUPDATE = 0xff, /* < Reg bit not update. */
} acts_gpio_pin_drive_t;

/** @brief Enumerator used for selecting pull mode. */
typedef enum
{
    IO_PUPD_DISABLE = 0, /* disable pull up & pull down */
	IO_PU_STRONG = 1, /* enable pull up and select strong */
	IO_PU_NORMAL = 2, /* enable pull up and select normal */
	IO_PD = 3, /* enable pull down */
	IO_PULL_NOUPDATE = 0xff, /* < Reg bit not update. */
} acts_gpio_pull_mode_t;

/** @brief GPIO Input Enable definitions. */
typedef enum
{
    ACTS_GPIO_INPUT_DISABLE = 0, ///< GPIO Input disable.
    ACTS_GPIO_INPUT_ENABLE = 1, ///< GPIO Input enable. 
    ACTS_GPIO_INPUT_NOUPDATE = 0xff, ////* < Reg bit not update. */
} acts_gpio_input_en_t;

/** @brief GPIO Output Enable definitions. */
typedef enum
{
    ACTS_GPIO_OUTPUT_DISABLE = 0, ///< GPIO Output disable.
    ACTS_GPIO_OUTPUT_ENABLE = 1, ///< GPIO Output enable. 
    ACTS_GPIO_OUTPUT_NOUPDATE = 0xff, /* < Reg bit not update. */
} acts_gpio_output_en_t;


__STATIC_INLINE void acts_gpio_cfg(
    uint32_t             pin_number,
    acts_gpio_intc_mask_t intc_mask,
    acts_gpio_trig_ctl_t trig,
    acts_gpio_intc_en_t intc_en,
    acts_gpio_smit_en_t smit_en,
    acts_gpio_sr_cfg_t sr_cfg,
    acts_gpio_pin_drive_t pin_drv,
    acts_gpio_pull_mode_t pull_mode,
    acts_gpio_input_en_t input_en,
    acts_gpio_output_en_t output_en,
    uint32_t pin_mfp
    )
{
    uint32_t ctl_reg, cnf, to_update = 0, to_set = 0;
	unsigned int key;
	
	//config intc mask bit
	if(intc_mask != ACTS_GPIO_INTC_NOUPDATE) {
		to_update |= GPIO_PIN_INTCMSK_Msk;
		to_set |= (intc_mask << GPIO_PIN_INTCMSK_Pos);
	}

    //config irq trigger bit
	if(trig != ACTS_GPIO_TRIG_NOUPDATE) {
		to_update |= GPIO_PIN_TRIGCTL_Msk;
		to_set |= (trig << GPIO_PIN_TRIGCTL_Pos);		
	}

	//config intc enable bit
	if(intc_en != ACTS_GPIO_INTCEN_NOUPDATE) {
		to_update |= GPIO_PIN_INTCEN_Msk;
		to_set |= (intc_en << GPIO_PIN_INTCEN_Pos);				
	}

	//config smit enable bit
	if(smit_en != ACTS_GPIO_SMIT_NOUPDATE) {
		to_update |= GPIO_PIN_SMIT_Msk;
		to_set |= (smit_en << GPIO_PIN_SMIT_Pos);						
	}

	//config slew rate bit
	if(sr_cfg != ACTS_GPIO_SR_NOUPDATE) {
		to_update |= GPIO_PIN_SR_Msk;
		to_set |= (sr_cfg << GPIO_PIN_SR_Pos);								
	}

	//config pin driver level
	if(pin_drv != IO_DRIVE_NOUPDATE) {
		to_update |= GPIO_PIN_DRIVER_Msk;
		to_set |= (pin_drv << GPIO_PIN_DRIVER_Pos);						
	}

	//config pin pull mode
	if(pull_mode != IO_PULL_NOUPDATE) {
		to_update |= (GPIO_PIN_PUPDEN_Msk | GPIO_PIN_PUPDSET_Msk | GPIO_PIN_PUSEL_Msk);
		if(pull_mode == IO_PU_STRONG) {
			to_set |= (1 << GPIO_PIN_PUPDEN_Pos);
		} else if(pull_mode == IO_PU_NORMAL) {
			to_set |= ((1 << GPIO_PIN_PUPDEN_Pos) | (1 << GPIO_PIN_PUSEL_Pos));
		} else if(pull_mode == IO_PD) {
			to_set |= ((1 << GPIO_PIN_PUPDEN_Pos) | (1 << GPIO_PIN_PUPDSET_Pos));
		} else {
			; //nothing to do 
		}
	}

	//config input enable
	if(input_en != ACTS_GPIO_INPUT_NOUPDATE) {
		to_update |= GPIO_PIN_GPIOINEN_Msk;
		to_set |= (input_en << GPIO_PIN_GPIOINEN_Pos);				
	}

	//config output enable
	if(output_en != ACTS_GPIO_OUTPUT_NOUPDATE) {
		to_update |= GPIO_PIN_GPIOOUTEN_Msk;
		to_set |= (output_en << GPIO_PIN_GPIOOUTEN_Pos);				
	}

	//config mfp
	if(pin_mfp != GPIO_MFP_NOUPDATE) {
		to_update |= GPIO_PIN_GPIOMFP_Msk;
		to_set |= (pin_mfp << GPIO_PIN_GPIOMFP_Pos);				
	}

    /* Clear fields that will be updated. */
	if((to_update != 0)) {
		if (pin_number < GPIO_MAX_PIN_NUM) {
			ctl_reg = GPIO_REG_CTL(GPIO_REG_BASE, pin_number);
		} else {
#if DT_NODE_HAS_STATUS(GPIONODE(4), okay) //wio
			ctl_reg = GPIO_REG_CTL(DT_REG_ADDR(GPIONODE(4)),
			                       pin_number - GPIO_MAX_PIN_NUM);
            //printk("ctl_reg: 0x%08x\n", ctl_reg);
#endif
		}

		key = irq_lock();
		cnf = sys_read32(ctl_reg); 
        cnf &= ~to_update;
        cnf |= to_set;
	    sys_write32(cnf, ctl_reg);
		irq_unlock(key);

#if DT_NODE_HAS_STATUS(GPIONODE(4), okay) //wio
		if (pin_number >= GPIO_MAX_PIN_NUM) {
			k_busy_wait(WIO_DELAY_TIME);
		}
#endif
		//printk("GPIO Cfg: (0x%x)=0x%x, 0x%x\n", ctl_reg, cnf, sys_read32(ctl_reg));
	}
}

#endif

#ifdef __cplusplus
}
#endif

#endif // ACTS_GPIO_H__
