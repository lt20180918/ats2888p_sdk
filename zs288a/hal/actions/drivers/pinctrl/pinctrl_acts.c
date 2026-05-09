/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/drivers/pinctrl.h>

#include <drivers/gpio/acts_gpio.h>


/* value to indicate pin level doesn't need initialization */
#define NO_WRITE UINT32_MAX

#define PSEL_DISCONNECTED 0xFFFFFFFFUL


/* Pinctrl config pins */
int pinctrl_configure_pins(const pinctrl_soc_pin_t *pins, uint8_t pin_cnt,
			   uintptr_t reg)
{
	uint32_t pin_num;
	acts_gpio_intc_mask_t pin_intc_msk;
	acts_gpio_trig_ctl_t pin_intc_trig;
	acts_gpio_intc_en_t pin_intc_en;
	acts_gpio_smit_en_t pin_smit_en;
	acts_gpio_sr_cfg_t pin_sr_cfg;
	acts_gpio_pin_drive_t pin_drive;
	acts_gpio_pull_mode_t pin_pull_mode;
	acts_gpio_input_en_t pin_input_en;
	acts_gpio_output_en_t pin_output_en;
	uint32_t pin_mfp;

	ARG_UNUSED(reg);

	for (uint8_t i = 0U; i < pin_cnt; i++) {
		pin_num = SOC_GPIO_GET_PIN(pins[i]);
		pin_mfp = SOC_GPIO_GET_MFP(pins[i]);		
		pin_drive = SOC_GPIO_GET_DRIVE(pins[i]);
		pin_pull_mode = SOC_GPIO_GET_PULL(pins[i]);

		if(pin_mfp != 0) {
			//MFP function
			pin_intc_msk = ACTS_GPIO_INTC_MASK;
			pin_intc_trig = ACTS_GPIO_TRIG_NOUPDATE;
			pin_intc_en = ACTS_GPIO_INTC_DISABLE;
			pin_smit_en = ACTS_GPIO_SMIT_ENABLE;
			pin_sr_cfg = ACTS_GPIO_SR_FAST;
			pin_input_en = ACTS_GPIO_INPUT_DISABLE;
			pin_output_en = ACTS_GPIO_OUTPUT_DISABLE;
		} else {
			//IO function
			pin_intc_msk = SOC_GPIO_GET_INTCMSK(pins[i]);
			pin_intc_trig = SOC_GPIO_GET_INTCTRIG(pins[i]);
			pin_intc_en = SOC_GPIO_GET_INTCEN(pins[i]);
			pin_smit_en = ACTS_GPIO_SMIT_DISABLE;
			pin_sr_cfg = ACTS_GPIO_SR_FAST;
			pin_input_en = SOC_GPIO_GET_INPUT(pins[i]);
			pin_output_en = SOC_GPIO_GET_OUTPUT(pins[i]);			
		}

		acts_gpio_cfg(pin_num, pin_intc_msk, pin_intc_trig, pin_intc_en, pin_smit_en,\
			pin_sr_cfg, pin_drive, pin_pull_mode, pin_input_en, pin_output_en, pin_mfp);
	}

	return 0;
}
