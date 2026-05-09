/**
 * @file
 * @brief ADC public API header file.
 */

/*
 * Copyright (c) 2018 Nordic Semiconductor ASA
 * Copyright (c) 2015 Intel Corporation
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ZEPHYR_INCLUDE_DRIVERS_PMU_H_
#define ZEPHYR_INCLUDE_DRIVERS_PMU_H_

#include <zephyr/kernel.h>
#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

/* DTS config for PMUVDD */
#define PMUVDDNODE	DT_NODELABEL(pmuvdd)
#define PMUVDDPROP(prop)	DT_PROP(PMUVDDNODE, prop)
#define PMUVDD_HAS_PROP(prop)	DT_NODE_HAS_PROP(PMUVDDNODE, prop)

//#define PMUVDD_REG_BASE DT_REG_ADDR(PMUVDDNODE)
#define PMUVDD_REG_BASE DT_REG_ADDR_BY_IDX(PMUVDDNODE, 0)
#define PWRGATE_REG_BASE DT_REG_ADDR_BY_IDX(PMUVDDNODE, 1)


/* DTS config for PMUSVCC */
#define PMUSVCCNODE	DT_NODELABEL(pmusvcc)
#define PMUSVCCPROP(prop)	DT_PROP(PMUSVCCNODE, prop)
#define PMUSVCC_HAS_PROP(prop)	DT_NODE_HAS_PROP(PMUSVCCNODE, prop)

#define PMUSVCC_REG_BASE DT_REG_ADDR(PMUSVCCNODE)

#if 0
/******************************************************************************************
*		PMUSVCC Register Define 
*******************************************************************************************
**/

/* ONOFF_OV_SPD */
#define ONOFF_OV_SPD_SYSPSPD                                  BIT(25)
#define ONOFF_OV_SPD_VCCSPD                                   BIT(24)
#define ONOFF_OV_SPD_VC18SPD                                  BIT(23)
#define ONOFF_OV_SPD_RF18SPD                                  BIT(22)
#define ONOFF_OV_SPD_VD105SPD                                 BIT(21)
#define ONOFF_OV_SPD_VDDSPD                                   BIT(20)
#define ONOFF_OV_SPD_ONOFF0RST_EN                             BIT(10)
#define ONOFF_OV_SPD_ONOFF0RST_EN_SHIFT                (10)
#define ONOFF_OV_SPD_ONOFF0RST_EN_MASK                 (1 << ONOFF_OV_SPD_ONOFF0RST_EN_SHIFT)
#define ONOFF_OV_SPD_ONOFF0RST_EN_SET(x)              ((x) << ONOFF_OV_SPD_ONOFF0RST_EN_SHIFT)
#define ONOFF_OV_SPD_ONOFF0RST_SEL                            BIT(9)
#define ONOFF_OV_SPD_ONOFF0RST_SEL_SHIFT                (9)
#define ONOFF_OV_SPD_ONOFF0RST_SEL_MASK                 (1 << ONOFF_OV_SPD_ONOFF0RST_SEL_SHIFT)
#define ONOFF_OV_SPD_ONOFF0RST_SEL_SET(x)              ((x) << ONOFF_OV_SPD_ONOFF0RST_SEL_SHIFT)
#define ONOFF_OV_SPD_ONOFF1RST_EN                             BIT(8)
#define ONOFF_OV_SPD_ONOFF1RST_EN_SHIFT                (8)
#define ONOFF_OV_SPD_ONOFF1RST_EN_MASK                 (1 << ONOFF_OV_SPD_ONOFF1RST_EN_SHIFT)
#define ONOFF_OV_SPD_ONOFF1RST_EN_SET(x)              ((x) << ONOFF_OV_SPD_ONOFF1RST_EN_SHIFT)
#define ONOFF_OV_SPD_ONOFF1RST_T                              BIT(7)
#define ONOFF_OV_SPD_ONOFF1RST_SEL                            BIT(6)
#define ONOFF_OV_SPD_ONOFF1RST_SEL_SHIFT                (6)
#define ONOFF_OV_SPD_ONOFF1RST_SEL_MASK                 (1 << ONOFF_OV_SPD_ONOFF1RST_SEL_SHIFT)
#define ONOFF_OV_SPD_ONOFF1RST_SEL_SET(x)              ((x) << ONOFF_OV_SPD_ONOFF1RST_SEL_SHIFT)
#define ONOFF_OV_SPD_ONOFFRST_LIFT                            BIT(5)
#define ONOFF_OV_SPD_ONOFF1_PRESS_TIME_SHIFT                     (2)
#define ONOFF_OV_SPD_ONOFF1_PRESS_TIME_MASK                      (0x7 << ONOFF_OV_SPD_ONOFF1_PRESS_TIME_SHIFT)
#define ONOFF_OV_SPD_ONOFF1                                   BIT(1)
#define ONOFF_OV_SPD_ONOFF0                                   BIT(0)

/* BDG_SVCC_IADC */
#define BDG_SVCC_IADC_SYSPI_SET_SHIFT (16)
#define BDG_SVCC_IADC_SYSPI_SET_MASK (0x1F << BDG_SVCC_IADC_SYSPI_SET_SHIFT)
#define BDG_SVCC_IADC_SVCC_INC                                BIT(15)
#define BDG_SVCC_IADC_SVCC_DEC                                BIT(14)
#define BDG_SVCC_IADC_SVCC_CAL_SHIFT (8)
#define BDG_SVCC_IADC_SVCC_CAL_MASK (0x3F << BDG_SVCC_IADC_SVCC_CAL_SHIFT)
#define BDG_SVCC_IADC_SH_BUF                                  BIT(5)
#define BDG_SVCC_IADC_BDG_VOL_SHIFT                           (0)
#define BDG_SVCC_IADC_BDG_VOL_MASK                           (0x1F << BDG_SVCC_IADC_BDG_VOL_SHIFT)

/* SYSTEM_SET */
#define SYSTEM_SET_DC5VON_SEL                                  BIT(23)
#define SYSTEM_SET_BATYOC_EN                                   BIT(22)
#define SYSTEM_SET_BATOC_SET_SHIFT                             (20)
#define SYSTEM_SET_BATOC_SET_MASK (0x3 << SYSTEM_SET_BATOC_SET_SHIFT)
#define SYSTEM_SET_DC5VIN_DB_SHIFT                             (18)
#define SYSTEM_SET_DC5VIN_DB_MASK (0x3 << SYSTEM_SET_DC5VIN_DB_SHIFT)
#define SYSTEM_SET_DC5VPD_EN                                   BIT(17)
#define SYSTEM_SET_DC5V_PD_SHIFT                               (14)
#define SYSTEM_SET_DC5V_PD_MASK (0x7 << SYSTEM_SET_DC5V_PD_SHIFT)
#define SYSTEM_SET_BAT_PD                                      BIT(13)
#define SYSTEM_SET_SMBIAS_SEL_SHIFT                            (11)
#define SYSTEM_SET_SMBIAS_SEL_MASK (0x3 << SYSTEM_SET_SMBIAS_SEL_SHIFT)
#define SYSTEM_SET_LGBIAS_SEL                                   BIT(10)
#define SYSTEM_SET_SYSPOC_EN                                    BIT(9)
#define SYSTEM_SET_SYSPOC_SET_SHIFT                            (7)
#define SYSTEM_SET_SYSPOC_SET_MASK (0x3 << SYSTEM_SET_SYSPOC_SET_SHIFT)
#define SYSTEM_SET_LB_EN                                        BIT(6)
#define SYSTEM_SET_LB_VOL_SHIFT                                (4)
#define SYSTEM_SET_LB_VOL_MASK (0x3 << SYSTEM_SET_LB_VOL_SHIFT)
#define SYSTEM_SET_OC_EN                                        BIT(3)
#define SYSTEM_SET_VCC_OC_SET_SHIFT                             (1)
#define SYSTEM_SET_VCC_OC_SET_MASK (0x3 << SYSTEM_SET_VCC_OC_SET_SHIFT)
#define SYSTEM_SET_LVPRO_EN                                     BIT(0)

/* POWER_CTL */
#define POWER_CTL_SIM_A_EN                                     BIT(3)
#define POWER_CTL_S4CLK_SEL                                    BIT(2)
#define POWER_CTL_EN_S4                            		       BIT(1)
#define POWER_CTL_EN_S1                                        BIT(0)

/* WAKE_CTL */
#define WAKE_CTL_BATLV_VOL_SHIFT                             (29)
#define WAKE_CTL_BATLV_VOL_MASK (0x7 << WAKE_CTL_BATLV_VOL_SHIFT)
#define WAKE_CTL_DC5VLV_VOL_SHIFT                            (26)
#define WAKE_CTL_DC5VLV_VOL_MASK (0x7 << WAKE_CTL_DC5VLV_VOL_SHIFT)
#define WAKE_CTL_TIMER_CNT_SHIFT                             (17)
#define WAKE_CTL_TIMER_CNT_MASK (0x1FF << WAKE_CTL_TIMER_CNT_SHIFT)
#define WAKE_CTL_DC5VIN_DETECTEN                               BIT(14)
#define WAKE_CTL_DC5VIN_AUTOSET                                BIT(13)

#ifdef CONFIG_SOC_SERIES_FALCON
#define WAKE_CTL_ALARM8HZ_WKEN                                 BIT(12)
#elif defined CONFIG_SOC_SERIES_EAGLE
#define WAKE_CTL_ALARM8HZ_WKEN                                 BIT(4)
#endif

#define WAKE_CTL_BAT_WKEN                                      BIT(11)
#define WAKE_CTL_TIMER_WKEN                                    BIT(10)
#define WAKE_CTL_WIO2_WKEN                                     BIT(9)
#define WAKE_CTL_WIO1_WKEN                                     BIT(8)
#define WAKE_CTL_WIO0_WKEN                                     BIT(7)
#define WAKE_CTL_REMOTE_WKEN                                   BIT(6)
#define WAKE_CTL_BATLV_WKEN                                    BIT(5)
#define WAKE_CTL_DC5VLV_WKEN                                   BIT(4)
#define WAKE_CTL_DC5VOUT_WKEN                                  BIT(3)
#define WAKE_CTL_DC5VIN_WKEN                                   BIT(2)
#define WAKE_CTL_SHORT_WKEN                                    BIT(1)
#define WAKE_CTL_LONG_WKEN                                     BIT(0)

/* WAKE_PD */
#define WAKE_PD_REG_SVCC_SHIFT                             (23)
#define WAKE_PD_REG_SVCC_MASK (0x1FF << WAKE_PD_REG_SVCC_SHIFT)
#define WAKE_PD_DC5VIN_RST_PD                                  BIT(22)
#define WAKE_PD_ONOFF_RESET                                    BIT(21)
#define WAKE_PD_WD_RST_PD                                      BIT(20)
#define WAKE_PD_PRST_PD                                        BIT(19)
#define WAKE_PD_POWEROK_PD                                     BIT(18)
#define WAKE_PD_BATLOWn_PD                                     BIT(17)
#define WAKE_PD_OC_PD                                          BIT(16)
#define WAKE_PD_LVPRO_PD                                       BIT(15)
#define WAKE_PD_VDDOKA_PD                                      BIT(14)
#define WAKE_PD_RESTART_PD                                     BIT(13)

#ifdef CONFIG_SOC_SERIES_FALCON
#define WAKE_PD_ALARM8HZ_PD                                    BIT(12)
#elif defined CONFIG_SOC_SERIES_EAGLE
#define WAKE_PD_ALARM8HZ_PD                                    BIT(4)
#endif

#define WAKE_PD_BATWK_PD                                       BIT(11)
#define WAKE_PD_TIMER_PD                                       BIT(10)
#define WAKE_PD_WIO2_PD                                        BIT(9)
#define WAKE_PD_WIO1_PD                                        BIT(8)
#define WAKE_PD_WIO0_PD                                        BIT(7)
#define WAKE_PD_REMOTE_PD                                      BIT(6)
#define WAKE_PD_BATLV_PD                                       BIT(5)
#define WAKE_PD_DC5VLV_PD                                      BIT(4)
#define WAKE_PD_DC5VOUT_PD                                     BIT(3)
#define WAKE_PD_DC5VIN_PD                                      BIT(2)
#define WAKE_PD_ONOFF_S_PD                                     BIT(1)
#define WAKE_PD_ONOFF_L_PD                                     BIT(0)

/* COUNTER8HZ */
#define COUNTER8HZ_CLK_SEL                                     BIT(27)  
#define COUNTER8HZ_COUNTER_EN                                  BIT(26)  
#define COUNTER8HZ_COUNTER_VAL_SHIFT                             (0)
#define COUNTER8HZ_COUNTER_VAL_MASK (0x3FFFFFF << COUNTER8HZ_COUNTER_VAL_SHIFT)
#define COUNTER8HZ_VAL_MAX									(0x3FFFFFF)

/* ALARM8HZ */
#define ALARM8HZ_ALARM8HZ_PD                                   BIT(26) 
#define ALARM8HZ_ALARM_VAL_SHIFT                             (0)
#define ALARM8HZ_ALARM_VAL_MASK (0x3FFFFFF << ALARM8HZ_ALARM_VAL_SHIFT)
#define ALARM8HZ_VAL_MAX									(0x3FFFFFF)


/* LRADCRES_SET */
#define LRADCRES_SET_LRRES_IG                                  BIT(6)  
#define LRADCRES_SET_R_SEL                                     BIT(5) 
#define LRADCRES_SET_RVALUE_SET_SHIFT (0)
#define LRADCRES_SET_RVALUE_SET_MASK (0x1F << LRADCRES_SET_RVALUE_SET_SHIFT)
/*********************************Register Define End************************************************/
#endif

/*
 * @struct acts_pmu_vdd
 * @brief Actions PMU VDD controller hardware register
 */
#if defined CONFIG_SOC_FALCON
struct acts_pmu_vdd {
	volatile uint32_t vout_ctl0; /* PMU control register */
	volatile uint32_t vout_ctl1_s1; /* PMU control under s1 */
	volatile uint32_t backup_reg1; /* reserved for future */
	volatile uint32_t vout_ctl1_s3; /* PMU control under s3 */
	volatile uint32_t pmu_dc5v_det; /* PMU DC5V status/function register */
	volatile uint32_t backup_reg2; /* reserved for future */
	volatile uint32_t dcdc_vc18_ctl; /* VC18 DCDC control */
	volatile uint32_t dcdc_rf18_ctl; /* RF18 DCDC control */
	volatile uint32_t dcdc_vd105_ctl; /* VD105 DCDC control */
	volatile uint32_t dcdc_vdd_ctl; /* VDD DCDC control */
	volatile uint32_t pmu_intmask; /* PMU interrupt set */
	volatile uint32_t vdd_det; /* VDD voltage read only */
};
#elif defined CONFIG_SOC_EAGLE
struct acts_pmu_vdd {
	volatile uint32_t vout_ctl0; /* PMU control register */
	volatile uint32_t vout_ctl1_s1; /* PMU control under s1 */
	volatile uint32_t vout_ctl1_s1m; /* PMU control under s1m */
	volatile uint32_t vout_ctl1_s3; /* PMU control under s3 */
	volatile uint32_t pmu_dc5v_det; /* PMU DC5V status/function register */
	volatile uint32_t pmu_intmask; /* PMU interrupt set */
	volatile uint32_t reserved[2]; /* reserved for future */
	volatile uint32_t dcdc_vc18_ctl; /* VC18 DCDC control */
	volatile uint32_t dcdc_vdd_ctl; /* VDD DCDC control */
};
#endif

/*
 * @struct acts_pwrgate_ram
 * @brief Actions Powergate & Ram SD/RT controller hardware register
 */
struct acts_pwrgate_ram {
	volatile uint32_t pwrgate_dig; /* powergate_dig register */
	volatile uint32_t pwrgate_dig_ack; /* powergate_dig_ack register */
	volatile uint32_t ram_shutdown0; /* ram shutdown 0 register */
#ifdef CONFIG_SOC_FALCON
	volatile uint32_t ram_shutdown1; /* ram shutdown 1 register */
	volatile uint32_t ram_retention0; /* ram retention 0 register */
	volatile uint32_t ram_retention1; /* ram retention 1 register */
	volatile uint32_t ram_shutdown_ack0; /* ram shutdown ack 0 register */
	volatile uint32_t ram_shutdown_ack1; /* ram shutdown ack 1 register */
	volatile uint32_t ram_retention_ack0; /* ram retention ack 0 register */
	volatile uint32_t ram_retention_ack1; /* ram retention ack 1 register */
#endif
};


/**
 * struct pmuvdd_drv_data
 * @brief The meta data which related to Actions PMUVDD.
 */
struct pmuvdd_drv_data {
	uint32_t intmask_bitmap;
	bool dc5v_status;
};

/**
 * struct pmuvdd_config_data
 * @brief The hardware data that related to Actions PMUVDD
 */
struct pmuvdd_config_data {
	uint32_t reg_base; /* PMUVDD controller register base address */
	uint32_t pwrgate_reg_base; /* POWERGATE register base address */
};

/* @brief get the base address of PMU VDD register */
static inline struct acts_pmu_vdd *get_pmuvdd_reg_base(const struct device *dev)
{
	const struct pmuvdd_config_data *cfg = (const struct pmuvdd_config_data *)dev->config;
	return (struct acts_pmu_vdd *)cfg->reg_base;
}

/* @brief get the base address of POWERGATE register */
static inline struct acts_pwrgate_ram *get_pwrgate_reg_base(const struct device *dev)
{
	const struct pmuvdd_config_data *cfg = (const struct pmuvdd_config_data *)dev->config;
	return (struct acts_pwrgate_ram *)cfg->pwrgate_reg_base;
}

/*
 * @struct acts_pmu_svcc
 * @brief Actions PMU SVCC controller hardware register
 */
#if defined CONFIG_SOC_FALCON
struct acts_pmu_svcc {
	volatile uint32_t onoff_ov_spd; /* onoff/ov/spd control */
	volatile uint32_t bdg_svcc_iadc; /* BANDGAP/svcc/IADC control */
	volatile uint32_t system_set; /* power system control */
	volatile uint32_t power_ctl; /* poweroff control */
	volatile uint32_t wake_ctl; /* wakeup source control */
	volatile uint32_t wake_pd; /* wakeup interrupt pending */
	volatile uint32_t counter8hz; /* 8hz counter */
	volatile uint32_t alarm8hz; /* alarm */
	volatile uint32_t lradcres_set; /* LRADC1 pullup resistor set */
};
#elif defined CONFIG_SOC_EAGLE
struct acts_pmu_svcc {
	volatile uint32_t reserved;
	volatile uint32_t bdg_ctl; /* bdg control */
	volatile uint32_t system_set; /* power system control */
	volatile uint32_t power_ctl; /* poweroff control */
	volatile uint32_t wake_ctl; /* wakeup source control */
	volatile uint32_t wake_pd; /* wakeup interrupt pending */
	volatile uint32_t counter8hz; /* 8hz counter */
	volatile uint32_t alarm8hz; /* alarm */
	volatile uint32_t reg_bkup; /* reg backup*/
};
#endif

/* Macro of peripheral devices that PMU supervise the devices voltage level change.*/
#define PMU_DETECT_DEV_DC5V										(1)
#define PMU_DETECT_DEV_REMOTE									(2)
#define PMU_DETECT_DEV_ONOFF									(3)
#define PMU_DETECT_DEV_COUNTER8HZ   							(4)
#define PMU_DETECT_DEV_ALARM8HZ     							(5)
#define PMU_DETECT_MAX_DEV										(5)


/**
 * enum Powergate target
**/
enum pwrgate_target {
	PWRGATE_MAINCPU = 0,
	PWRGATE_BT0,
	PWRGATE_DSP,
	PWRGATE_DSP_MEMCTL,
	PWRGATE_BT1,
	PWRGATE_CIM,
	PWRGATE_CIM_MEMCTL,
};


/**
 * enum Powergate mode
**/
enum pwrgate_mode {
	PWRGATE_DISABLE = (0<<0),
	PWRGATE_ENABLE = (1<<0),
	PWRGATE_FORCE_EN = (1<<1),
};

/**
 * enum Shutdown/Retention RAM 
**/
enum ram_target {
	TARGET_RAM0 = 0,
	TARGET_RAM1,
	TARGET_RAM2,
	TARGET_RAM3,
	TARGET_RAM4,
	TARGET_RAM5,
	TARGET_RAM6,
	TARGET_RAM7_0,
	TARGET_RAM7_1234,
	TARGET_RAM8,
	TARGET_RAM9,
	TARGET_RAM10,
	TARGET_RAM11,
	TARGET_RAM12,
	TARGET_RAM13,
	TARGET_RAM14,
	TARGET_RAM15,
	TARGET_RAM16,
	TARGET_RAM17,
	TARGET_RAM18,
	TARGET_RAM19,
	TARGET_RAM20,
	TARGET_RAM21,
	TARGET_RAM22,
	TARGET_BT0_RAM0,
	TARGET_BT0_RAM1,
	TARGET_BT0_RAM2,
	TARGET_SHARERAM0,
	TARGET_BT1_RAM0,
	TARGET_BT1_RAM1,
	TARGET_BT1_RAM2,
	TARGET_SHARERAM1,
};


/**
 * enum pmu vdd detect mode
**/
enum pmu_vdd_detect_mode {
	PMU_VDD_DET_TO_ANALOG = 0,
	PMU_VDD_DET_SETBY_CPU,
	PMU_VDD_DET_SETBY_DSP,
	PMU_VDD_DET_SETBY_S1BT1,
	PMU_VDD_DET_SETBY_S1BT2
};

/**
 * enum pmu_hotplug_state
 * @brief Hotplug devices (e.g. DV5V) state change which detected by PMU.
 */
enum pmu_notify_state {
	PMU_NOTIFY_STATE_OUT = 0,
	PMU_NOTIFY_STATE_IN,
	PMU_NOTIFY_STATE_PRESSED,
	PMU_NOTIFY_STATE_LONG_PRESSED,
	PMU_NOTIFY_STATE_TIME_ON
};

typedef void (*pmu_notify_t)(void *cb_data, int state);

/**
 * struct notify_param_t
 * @brief Parameters for PMU notify register.
 */
struct detect_param_t {
	uint8_t detect_dev;
	pmu_notify_t notify;
	void *cb_data;
};

/**
 * struct pmusvcc_drv_data
 * @brief The meta data which related to Actions PMUSVCC.
 */
struct pmusvcc_drv_data {
	struct detect_param_t detect_devs[PMU_DETECT_MAX_DEV];
	struct device *pmuvdd_dev;
};

/**
 * struct pmusvcc_config_data
 * @brief The hardware data that related to Actions PMUSVCC
 */
struct pmusvcc_config_data {
	uint32_t reg_base; /* PMUSVCC controller register base address */
	void (*irq_config)(void); /* IRQ configuration function */
};

/* @brief get the base address of PMU SVCC register */
static inline struct acts_pmu_svcc *get_pmusvcc_reg_base(const struct device *dev)
{
	const struct pmusvcc_config_data *cfg = (const struct pmusvcc_config_data *)dev->config;
	return (struct acts_pmu_svcc *)cfg->reg_base;
}


/* Wakeup source bitmap under S4 
*  The same to WAKE_CTL register
*/
enum pmu_wakeup_src_s4 {
#if defined CONFIG_SOC_FALCON
	PMU_WKSRC_S4_ONOFF_LONG      					= (1<<0),
	PMU_WKSRC_S4_ONOFF_SHORT						= (1<<1),
	PMU_WKSRC_S4_DC5VIN 							= (1<<2),
	PMU_WKSRC_S4_DC5VOUT							= (1<<3),
	PMU_WKSRC_S4_DC5VLV								= (1<<4),
	PMU_WKSRC_S4_BATLV								= (1<<5),
	PMU_WKSRC_S4_REMOTE								= (1<<6),
	PMU_WKSRC_S4_WIO0								= (1<<7),
	PMU_WKSRC_S4_WIO1								= (1<<8),
	PMU_WKSRC_S4_WIO2								= (1<<9),
	PMU_WKSRC_S4_TIMER								= (1<<10),
	PMU_WKSRC_S4_BATWK								= (1<<11),
	PMU_WKSRC_S4_ALARM8HZ							= (1<<12),
#elif defined CONFIG_SOC_EAGLE
	PMU_WKSRC_S4_ONOFF_LONG      					= (1<<0),
	PMU_WKSRC_S4_ONOFF_SHORT						= (1<<1),
	PMU_WKSRC_S4_DC5VIN 							= (1<<2),
	PMU_WKSRC_S4_DC5VOUT							= (1<<3),
	PMU_WKSRC_S4_ALARM8HZ							= (1<<4),
	PMU_WKSRC_S4_WIO								= (1<<5),
	PMU_WKSRC_S4_WIO0LV								= (1<<6),
	PMU_WKSRC_S4_WIO0LV_DETEN					    = (1<<8),
	PMU_WKSRC_S4_DC5VCMP							= (1<<10),
	PMU_WKSRC_S4_REMOTE								= (1<<11),
	PMU_WKSRC_S4_REMOTE2							= (1<<12),
	PMU_WKSRC_S4_BATWK								= (1<<13),
#endif
};

/**
 * @brief PMU driver APIs
 * @defgroup pmu_interface PMU driver APIs
 * @ingroup io_interfaces
 * @{
 */

/**
 * @brief Type definition of PMUVDD API function for configuring vdd.
 * See pmuvdd_set_vdd() for argument descriptions.
 */
typedef int (*pmuvdd_api_set_vdd)(const struct device *dev, uint32_t vdd_mv);

/**
 * @brief Type definition of PMUVDD API function for get vdd.
 * See pmuvdd_get_vdd() for argument descriptions.
 */
typedef uint32_t (*pmuvdd_api_get_vdd)(const struct device *dev, enum pmu_vdd_detect_mode mode);

typedef int (*pmuvdd_api_set_vd12)(const struct device *dev, uint32_t vd12_mv);

/**
 * @brief Type definition of PMUVDD API function for get dc5v status.
 * See pmuvdd_get_dc5v_status() for argument descriptions.
 */
typedef bool (*pmuvdd_api_get_dc5v_status)(const struct device *dev);

typedef int (*pmuvdd_api_set_dc5v_irq)(const struct device *dev, bool enable);

typedef int (*pmuvdd_api_set_dcdc_mode)(const struct device *dev, bool dcdc_mode);

typedef int (*pmuvdd_api_set_segled)(const struct device *dev, bool enable);

/**
 * @brief Type definition of PMUVDD API function for set pmu intmask.
 * See pmuvdd_set_intmask() for argument descriptions.
 */
typedef int (*pmuvdd_api_set_intmask)(const struct device *dev, uint32_t mask, uint32_t set_val);


/**
 * @brief Type definition of PMUVDD API function for set powergate.
 * See pwrgate_set_pg() for argument descriptions.
 */
typedef int (*pwrgate_api_set_pg)(const struct device *dev, enum pwrgate_target target, uint8_t mode);


/**
 * @brief Type definition of PMUVDD API function for get powergate status.
 * See pwrgate_get_pg() for argument descriptions.
 */
typedef bool (*pwrgate_api_get_pg)(const struct device *dev, enum pwrgate_target target);


/**
 * @brief Type definition of PMUVDD API function for shutdown ram.
 * See pwrgate_shutdown_ram() for argument descriptions.
 */
typedef int (*pwrgate_api_set_ram_shutdown)(const struct device *dev, enum ram_target target_ram, uint8_t mode);


/**
 * @brief Type definition of PMUVDD API function for retention ram.
 * See pwrgate_retention_ram() for argument descriptions.
 */
typedef int (*pwrgate_api_set_ram_retention)(const struct device *dev, enum ram_target target_ram, uint8_t mode);

/**
 * @brief PMUADD driver API
 *
 * This is the mandatory API any PMUADD driver needs to expose.
 */
__subsystem struct pmuvdd_driver_api {
	pmuvdd_api_set_vdd set_vdd_s1;
	pmuvdd_api_get_vdd get_vdd_s1;
	pmuvdd_api_set_vd12 set_vd12_s1;
	pmuvdd_api_get_dc5v_status get_dc5v_status;
	pmuvdd_api_set_dc5v_irq set_dc5v_irq;
	pmuvdd_api_set_dcdc_mode set_dcdc_mode;
	pmuvdd_api_set_segled set_segled;
	pmuvdd_api_set_intmask set_pmu_intmask;
	pwrgate_api_set_pg set_powergate;
	pwrgate_api_get_pg get_powergate;
	pwrgate_api_set_ram_shutdown shutdown_ram;
	pwrgate_api_set_ram_retention retention_ram;
};

/**
 * @brief Configure VDD Voltage in S1.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param vdd_mv  vdd voltage mv value.
 *
 * @retval 0       On success.
 * @retval -EINVAL If a parameter with an invalid value has been provided.
 */
//__syscall int pmuvdd_set_vdd(const struct device *dev, uint32_t vdd_mv);

//static inline int z_impl_pmuvdd_set_vdd(const struct device *dev, uint32_t vdd_mv)
static inline int pmuvdd_set_vdd(const struct device *dev, uint32_t vdd_mv)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->set_vdd_s1(dev, vdd_mv);
}

/**
 * @brief Read Current VDD Voltage in S1.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval VDD Voltage in mV.
 */
//__syscall uint32_t pmuvdd_get_vdd(const struct device *dev, enum pmu_vdd_detect_mode mode);

//static inline uint32_t z_impl_pmuvdd_get_vdd(const struct device *dev, enum pmu_vdd_detect_mode mode)
static inline uint32_t pmuvdd_get_vdd(const struct device *dev, enum pmu_vdd_detect_mode mode)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->get_vdd_s1(dev, mode);
}

static inline int pmuvdd_set_vd12(const struct device *dev, uint32_t vd12_mv)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->set_vd12_s1(dev, vd12_mv);
}

/**
 * @brief Get DC5V Status.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 * @returns true means DC5V is plugin, false means DC5V is plugout.
 *
 */
//__syscall bool pmuvdd_get_dc5v_status(const struct device *dev);

//static inline bool z_impl_pmuvdd_get_dc5v_status(const struct device *dev)
static inline bool pmuvdd_get_dc5v_status(const struct device *dev)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->get_dc5v_status(dev);
}

static inline int pmuvdd_set_dc5v_irq(const struct device *dev, bool enable)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->set_dc5v_irq(dev, enable);
}

static inline int pmuvdd_set_dcdc_mode(const struct device *dev, bool dcdc_mode)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->set_dcdc_mode(dev, dcdc_mode);
}

/**
 * @brief Set PMU INTMASK.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param mask mask for every interrupt source that need set
 *
 * @param set_val set bit for every interrupt source need enable
 *
 * @retval 0 success.
 */
//__syscall int pmuvdd_set_intmask(const struct device *dev, uint32_t mask, uint32_t set_val);

//static inline int z_impl_pmuvdd_set_intmask(const struct device *dev, uint32_t mask, uint32_t set_val)
static inline int pmuvdd_set_intmask(const struct device *dev, uint32_t mask, uint32_t set_val)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->set_pmu_intmask(dev, mask, set_val);
}


/**
 * @brief Set Powergate for target.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param target  powergate target.
 * @param mode  powergate mode
 *
 * @retval 0       On success.
 */
static inline int pwrgate_set_pg(const struct device *dev, enum pwrgate_target target, uint8_t mode)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->set_powergate(dev, target, mode);
}

/**
 * @brief Get Powergate status for target.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param target  powergate target.
 *
 * @retval true -- powergate is enable; false -- disable.
 */
static inline bool pwrgate_get_pg(const struct device *dev, enum pwrgate_target target)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->get_powergate(dev, target);
}

/**
 * @brief Shutdown RAM.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param target_ram  RAM to be shutdown.
 * @param mode 0--normal, 1--shutdown
 * @retval 0       On success.
 */
static inline int pwrgate_shutdown_ram(const struct device *dev, enum ram_target target_ram, uint8_t mode)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->shutdown_ram(dev, target_ram, mode);
}

/**
 * @brief Retention RAM.
 *
 * @param dev          Pointer to the device structure for the driver instance.
 * @param target_ram  RAM to be retention.
 * @param mode 0--normal; 1--retention mode
 * @retval 0       On success.
 */
static inline int pwrgate_retention_ram(const struct device *dev, enum ram_target target_ram, uint8_t mode)
{
	const struct pmuvdd_driver_api *api =
				(const struct pmuvdd_driver_api *)dev->api;

	return api->retention_ram(dev, target_ram, mode);
}


/**
 * @brief Type definition of PMUSVCC API function for get wakeup source.
 * See pmusvcc_get_wakeup_source() for argument descriptions.
 */
typedef uint32_t (*pmusvcc_api_get_wakeup_source)(const struct device *dev);


/**
 * @brief Type definition of PMUSVCC API function for get wakeup setting.
 * See pmusvcc_get_wakeup_setting() for argument descriptions.
 */
typedef uint32_t (*pmusvcc_api_get_wakeup_setting)(const struct device *dev);


/**
 * @brief Type definition of PMUSVCC API function for set wakeup source under S4.
 * See pmusvcc_set_wakeup_source_s4() for argument descriptions.
 */
typedef int (*pmusvcc_api_set_wakeup_source_s4)(const struct device *dev, uint32_t wksrc_bitmap);

/**
 * @brief Type definition of PMUSVCC API function for check alarm wakeup.
 * See pmusvcc_check_alarm_wakeup() for argument descriptions.
 */
typedef bool (*pmusvcc_api_check_alarm_wakeup)(const struct device *dev);

/**
 * @brief Type definition of PMUSVCC API function for set onoff voltage threthold.
 * See pmusvcc_config_onoff_volt_threthold() for argument descriptions.
 */
typedef int (*pmusvcc_api_config_onoff_volt_threthold)(const struct device *dev, uint8_t th_lev);

/**
 * @brief Type definition of PMUSVCC API function for set onoff press time.
 * See pmusvcc_config_onoff_time() for argument descriptions.
 */
typedef int (*pmusvcc_api_config_onoff_time)(const struct device *dev, uint8_t val);


/**
 * @brief Type definition of PMUSVCC API function for set onoff press reset time.
 * See pmusvcc_config_onoff_rst_time() for argument descriptions.
 */
typedef int (*pmusvcc_api_config_onoff_rst_time)(const struct device *dev, uint8_t val);


/**
 * @brief Type definition of PMUSVCC API function for set onoff press function.
 * See pmusvcc_config_onoff_function() for argument descriptions.
 */
typedef int (*pmusvcc_api_config_onoff_function)(const struct device *dev, uint8_t val, uint8_t low_high);


/**
 * @brief Type definition of PMUSVCC API function for get onoff press function.
 * See pmusvcc_get_onoff_function() for argument descriptions.
 */
typedef uint8_t (*pmusvcc_api_get_onoff_function)(const struct device *dev, uint8_t low_high);


/**
 * @brief Type definition of PMUSVCC API function for get onoff press status.
 * See pmusvcc_get_onoff_status() for argument descriptions.
 */
typedef bool (*pmusvcc_api_get_onoff_status)(const struct device *dev, uint8_t low_high);


/**
 * @brief Type definition of PMUSVCC API function for register notify for detect device.
 * See pmusvcc_register_notify() for argument descriptions.
 */
typedef int (*pmusvcc_api_register_notify)(const struct device *dev, struct detect_param_t *param);


/**
 * @brief Type definition of PMUSVCC API function for unregister notify for detect device.
 * See pmusvcc_unregister_notify() for argument descriptions.
 */
typedef int (*pmusvcc_api_unregister_notify)(const struct device *dev, uint8_t detect_dev);


/**
 * @brief Type definition of PMUSVCC API function for enable counter8hz.
 * See pmusvcc_enable_counter8hz() for argument descriptions.
 */
typedef int (*pmusvcc_api_enable_counter8hz)(const struct device *dev);


/**
 * @brief Type definition of PMUSVCC API function for get counter8hz cycles.
 * See pmusvcc_get_counter8hz_cycle() for argument descriptions.
 */
typedef int (*pmusvcc_api_get_counter8hz_cycle)(const struct device *dev, bool is_sync);


/**
 * @brief Type definition of PMUSVCC API function for enable alarm8hz.
 * See pmusvcc_enable_alarm8hz() for argument descriptions.
 */
typedef int (*pmusvcc_api_enable_alarm8hz)(const struct device *dev, uint32_t alarm_msec);


/**
 * @brief Type definition of PMUSVCC API function for disable alarm8hz.
 * See pmusvcc_disable_alarm8hz() for argument descriptions.
 */
typedef int (*pmusvcc_api_disable_alarm8hz)(const struct device *dev);


/**
 * @brief Type definition of PMUSVCC API function for get alarm8hz cycles.
 * See pmusvcc_get_alarm8hz_cycle() for argument descriptions.
 */
typedef int (*pmusvcc_api_get_alarm8hz_cycle)(const struct device *dev);



/**
 * @brief PMUSVCC driver API
 *
 * This is the mandatory API any PMUSVCC driver needs to expose.
 */
__subsystem struct pmusvcc_driver_api {
	pmusvcc_api_get_wakeup_source get_wk_source;
	pmusvcc_api_get_wakeup_setting get_wk_setting;
	pmusvcc_api_set_wakeup_source_s4 set_wk_source_s4;
	pmusvcc_api_check_alarm_wakeup check_alarm_wakeup;
	pmusvcc_api_config_onoff_time config_onoff_volt_threshold;
	pmusvcc_api_config_onoff_time config_onoff_time;
	pmusvcc_api_config_onoff_rst_time config_onoff_rst_time;
	pmusvcc_api_config_onoff_function config_onoff_function;
	pmusvcc_api_get_onoff_function get_onoff_function;
	pmusvcc_api_get_onoff_status get_onoff_status;
	pmusvcc_api_register_notify register_notify;
	pmusvcc_api_unregister_notify unregister_notify;
	pmusvcc_api_enable_counter8hz enable_counter8hz;
	pmusvcc_api_get_counter8hz_cycle get_counter8hz_cycle;
	pmusvcc_api_enable_alarm8hz enable_alarm8hz;
	pmusvcc_api_disable_alarm8hz disable_alarm8hz;
	pmusvcc_api_get_alarm8hz_cycle get_alarm8hz_cycle;
};


/**
 * @brief Get wakeup source.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval wakeup source value.
 */
//__syscall uint32_t pmusvcc_get_wakeup_source(const struct device *dev);

//static inline uint32_t z_impl_pmusvcc_get_wakeup_source(const struct device *dev)
static inline uint32_t pmusvcc_get_wakeup_source(const struct device *dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->get_wk_source(dev);
}

/**
 * @brief Get wakeup setting.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval wakeup control setting.
 */
//__syscall uint32_t pmusvcc_get_wakeup_setting(const struct device *dev);

//static inline uint32_t z_impl_pmusvcc_get_wakeup_setting(const struct device *dev)
static inline uint32_t pmusvcc_get_wakeup_setting(const struct device *dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->get_wk_setting(dev);
}

/**
 * @brief Get wakeup setting.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval wakeup control setting.
 */
//__syscall int pmusvcc_set_wakeup_source_s4(const struct device *dev, uint32_t wksrc_bitmap);

//static inline int z_impl_pmusvcc_set_wakeup_source_s4(const struct device *dev, uint32_t wksrc_bitmap)
static inline int pmusvcc_set_wakeup_source_s4(const struct device *dev, uint32_t wksrc_bitmap)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->set_wk_source_s4(dev, wksrc_bitmap);
}

/**
 * @brief Check alarm wakeup.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval alarm wakeup or not.
 */
//__syscall bool pmusvcc_check_alarm_wakeup(const struct device *dev);

//static inline bool z_impl_pmusvcc_check_alarm_wakeup(const struct device *dev)
static inline bool pmusvcc_check_alarm_wakeup(const struct device *dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->check_alarm_wakeup(dev);
}

/**
 * @brief Config onoff voltage threshold.
 *
 * @param dev Pointer to the device structure for the driver instance.
 *
 * @param val Config register value.
 *        0: <0.45V
 *        1: <1.1V
 *        2: <1.25V
 *        3: <1.5V
 *
 * @retval 0
 */
static inline int pmusvcc_config_onoff_volt_threshold(const struct device *dev, uint8_t th_lev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->config_onoff_volt_threshold(dev, th_lev);
}

/**
 * @brief Config onoff press time.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param valConfig register value.
 *        0: 50ms<t<0.125S short press;  t>=0.125S long press
 *        1: 50ms<t<0.125S short press;  t>=0.125S long press 
 *        2: 50ms<t<0.5S short press;  t>=0.5S long press
 *        3: 50ms<t<1S short press;  t>=1S long press
 *        4: 50ms<t<1.5S short press;  t>=1.5S long press
 *        5: 50ms<t<2S short press;  t>=2S long press
 *        6: 50ms<t<3S short press;  t>=3S long press
 *        7: 50ms<t<4S short press;  t>=4S long press
 *
 * @retval 0
 */
//__syscall int pmusvcc_config_onoff_time(const struct device *dev, uint8_t val);

//static inline int z_impl_pmusvcc_config_onoff_time(const struct device *dev, uint8_t val)
static inline int pmusvcc_config_onoff_time(const struct device *dev, uint8_t val)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->config_onoff_time(dev, val);
}

/**
 * @brief Config onoff press reset time.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param valConfig register value.
 *        0: onoff1 long press 8S to reset/restart
 *        1: onoff1 long press 16S to reset/restart 
 *
 * @retval
 */
//__syscall int pmusvcc_config_onoff_rst_time(const struct device *dev, uint8_t val);

//static inline int z_impl_pmusvcc_config_onoff_rst_time(const struct device *dev, uint8_t val)
static inline int pmusvcc_config_onoff_rst_time(const struct device *dev, uint8_t val)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->config_onoff_rst_time(dev, val);
}


/**
 * @brief Config onoff key function.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param val       function value. 0: reset; 1: restart; 0xff: disable
 *
 * @param low_highOnoff key type. 0: onoff0 key; 1: onoff1 key 
 *
 * @retval 0: success; -1: fail
 */
//__syscall int pmusvcc_config_onoff_function(const struct device *dev, uint8_t val, uint8_t low_high);

//static inline int z_impl_pmusvcc_config_onoff_function(const struct device *dev, uint8_t val, uint8_t low_high)
static inline int pmusvcc_config_onoff_function(const struct device *dev, uint8_t val, uint8_t low_high)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->config_onoff_function(dev, val, low_high);
}


/**
 * @brief Get onoff key function.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param low_highOnoff key type. 0: onoff0 key; 1: onoff1 key 
 *
 * @retval function value. 0: reset; 1: restart; 0xff: disable
 */
//__syscall uint8_t pmusvcc_get_onoff_function(const struct device *dev, uint8_t low_high);

//static inline uint8_t z_impl_pmusvcc_get_onoff_function(const struct device *dev, uint8_t low_high)
static inline uint8_t pmusvcc_get_onoff_function(const struct device *dev, uint8_t low_high)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->get_onoff_function(dev, low_high);
}


/**
 * @brief Get onoff key status.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param low_highOnoff key type. 0: onoff0 key; 1: onoff1 key 
 *
 * @retval key press status. false: no press; true: is pressed
 */
//__syscall bool pmusvcc_get_onoff_status(const struct device *dev, uint8_t low_high);

//static inline bool z_impl_pmusvcc_get_onoff_status(const struct device *dev, uint8_t low_high)
static inline bool pmusvcc_get_onoff_status(const struct device *dev, uint8_t low_high)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->get_onoff_status(dev, low_high);
}


/**
 * @brief Register notify for detect device.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param param detect param 
 *
 * @retval 0 success; else fail
 */
//__syscall int pmusvcc_register_notify(const struct device *dev, struct detect_param_t *param);

//static inline int z_impl_pmusvcc_register_notify(const struct device *dev, struct detect_param_t *param)
static inline int pmusvcc_register_notify(const struct device *dev, struct detect_param_t *param)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->register_notify(dev, param);
}

/**
 * @brief UnRegister notify for detect device.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param detect_dev detect device index 
 *
 * @retval 0: success; else fail
 */
//__syscall int pmusvcc_unregister_notify(const struct device *dev, uint8_t detect_dev);

//static inline int z_impl_pmusvcc_unregister_notify(const struct device *dev, uint8_t detect_dev)
static inline int pmusvcc_unregister_notify(const struct device *dev, uint8_t detect_dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->unregister_notify(dev, detect_dev);
}


/**
 * @brief Enable counter8hz.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval none
 */
//__syscall int pmusvcc_enable_counter8hz(const struct device *dev);

//static inline int z_impl_pmusvcc_enable_counter8hz(const struct device *dev)
static inline int pmusvcc_enable_counter8hz(const struct device *dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->enable_counter8hz(dev);
}


/**
 * @brief Get counter8hz cycles.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param is_sync need sync get new counter8hz pending?
 *
 * @retval 8hz counter value
 */
//__syscall int pmusvcc_get_counter8hz_cycle(const struct device *dev, bool is_sync);

//static inline int z_impl_pmusvcc_get_counter8hz_cycle(const struct device *dev, bool is_sync)
static inline int pmusvcc_get_counter8hz_cycle(const struct device *dev, bool is_sync)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->get_counter8hz_cycle(dev, is_sync);
}


/**
 * @brief Enable alarm8hz.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @param alarm_msec alarm time in ms
 *
 * @retval 0 success; others fail
 */
//__syscall int pmusvcc_enable_alarm8hz(const struct device *dev, uint32_t alarm_msec);

//static inline int z_impl_pmusvcc_enable_alarm8hz(const struct device *dev, uint32_t alarm_msec)
static inline int pmusvcc_enable_alarm8hz(const struct device *dev, uint32_t alarm_msec)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->enable_alarm8hz(dev, alarm_msec);
}


/**
 * @brief Disable alarm8hz.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval 0
 */
//__syscall int pmusvcc_disable_alarm8hz(const struct device *dev);

//static inline int z_impl_pmusvcc_disable_alarm8hz(const struct device *dev)
static inline int pmusvcc_disable_alarm8hz(const struct device *dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->disable_alarm8hz(dev);
}


/**
 * @brief Get alarm8hz cycles.
 *
 * @param dev       Pointer to the device structure for the driver instance.
 *
 * @retval alarm8hz counter value
 */
//__syscall int pmusvcc_get_alarm8hz_cycle(const struct device *dev);

//static inline int z_impl_pmusvcc_get_alarm8hz_cycle(const struct device *dev)
static inline int pmusvcc_get_alarm8hz_cycle(const struct device *dev)
{
	const struct pmusvcc_driver_api *api =
				(const struct pmusvcc_driver_api *)dev->api;

	return api->get_alarm8hz_cycle(dev);
}


/**
 * @}
 */

#ifdef __cplusplus
}
#endif

//#include <syscalls/pmu.h>

#endif  /* ZEPHYR_INCLUDE_DRIVERS_PMU_H_ */
