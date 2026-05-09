/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * nRF SoC specific helpers for pinctrl driver
 */

#ifndef ZEPHYR_SOC_ARM_ACTS_EAGLE_COMMON_PINCTRL_SOC_H_
#define ZEPHYR_SOC_ARM_ACTS_EAGLE_COMMON_PINCTRL_SOC_H_

#include <zephyr/devicetree.h>
#include <zephyr/dt-bindings/pinctrl/eagle-pinctrl.h>
#include <zephyr/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @cond INTERNAL_HIDDEN */

/** Type for Falcon pin. */
typedef uint32_t pinctrl_soc_pin_t;

/**
 * @brief Utility macro to initialize each pin.
 *
 * @param node_id Node identifier.
 * @param prop Property name.
 * @param idx Property entry index.
 */

#define Z_PINCTRL_STATE_PIN_INIT(node_id, prop, idx)			       \
	(DT_PROP_BY_IDX(node_id, prop, idx) |				       \
	 (DT_PROP(node_id, acts_drive_mode) << GPIO_DRIVE_POS) |    \
	 (DT_PROP(node_id, acts_pull_mode) << GPIO_PULL_POS) \
	),

/**
 * @brief Utility macro to initialize state pins contained in a given property.
 *
 * @param node_id Node identifier.
 * @param prop Property name describing state pins.
 */
#define Z_PINCTRL_STATE_PINS_INIT(node_id, prop)			       \
	{DT_FOREACH_CHILD_VARGS(DT_PHANDLE(node_id, prop),		       \
				DT_FOREACH_PROP_ELEM, psels,		       \
				Z_PINCTRL_STATE_PIN_INIT)}

/**
 * @brief Utility macro to obtain pin function.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_MFP(pincfg) (((pincfg) >> GPIO_MFP_POS) & GPIO_MFP_MSK)

/**
 * @brief Utility macro to obtain pin output enable flag.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_OUTPUT(pincfg) (((pincfg) >> GPIO_OUTPUT_POS) & GPIO_OUTPUT_MSK)

/**
 * @brief Utility macro to obtain pin input enable flag.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_INPUT(pincfg) (((pincfg) >> GPIO_INPUT_POS) & GPIO_INPUT_MSK)


/**
 * @brief Utility macro to obtain pin intc enable flag.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_INTCEN(pincfg) (((pincfg) >> GPIO_INTC_EN_POS) & GPIO_INTC_EN_MSK)


/**
 * @brief Utility macro to obtain pin intc mask flag.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_INTCMSK(pincfg) (((pincfg) >> GPIO_INTC_MSK_POS) & GPIO_INTC_MSK_MSK)


/**
 * @brief Utility macro to obtain pin intc trigger flag.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_INTCTRIG(pincfg) (((pincfg) >> GPIO_INTC_TRIG_POS) & GPIO_INTC_TRIG_MSK)


/**
 * @brief Utility macro to obtain pin SMIT config.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_SMIT(pincfg) (((pincfg) >> GPIO_SMIT_POS) & GPIO_SMIT_MSK)

/**
 * @brief Utility macro to obtain pin Slew Rate config.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_SR(pincfg) (((pincfg) >> GPIO_SR_POS) & GPIO_SR_MSK)


/**
 * @brief Utility macro to obtain pin drive mode.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_DRIVE(pincfg) (((pincfg) >> GPIO_DRIVE_POS) & GPIO_DRIVE_MSK)

/**
 * @brief Utility macro to obtain pin pull configuration.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_PULL(pincfg) (((pincfg) >> GPIO_PULL_POS) & GPIO_PULL_MSK)

/**
 * @brief Utility macro to obtain port and pin combination.
 *
 * @param pincfg Pin configuration bit field.
 *
 */
#define SOC_GPIO_GET_PIN(pincfg) (((pincfg) >> GPIO_PIN_POS) & GPIO_PIN_MSK)

/** @endcond */

#ifdef __cplusplus
}
#endif

#endif /* ZEPHYR_SOC_ARM_ACTS_EAGLE_COMMON_PINCTRL_SOC_H_ */
