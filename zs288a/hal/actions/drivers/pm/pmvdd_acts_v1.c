/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions PMU Module implementation
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include <soc_atp.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/pmu.h>
#include <drivers/dev_acts.h>

#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(pmuvdd, CONFIG_PMU_LOG_LEVEL);

extern char __common_ram1_bss_start[] __attribute__((weak));

#if 0
/* @brief dump pmu vdd controller register */
static void dump_register(const struct device *dev)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);

	LOG_INF("** pmuvdd contoller register **");
	LOG_INF("         BASE: %08x", (uint32_t)pmuvdd_reg);
	LOG_INF("         CTL0: %08x", pmuvdd_reg->vout_ctl0);
	LOG_INF("      CTL1_S1: %08x", pmuvdd_reg->vout_ctl1_s1);
	LOG_INF("     CTL1_S1M: %08x", pmuvdd_reg->vout_ctl1_s1m);
	LOG_INF("      CTL1_S3: %08x", pmuvdd_reg->vout_ctl1_s3);
	LOG_INF("      DC5VDET: %08x", pmuvdd_reg->pmu_dc5v_det);
	LOG_INF("      DC5VDET: %08x", pmuvdd_reg->pmu_intmask);
	LOG_INF("     VC18_CTL: %08x", pmuvdd_reg->dcdc_vc18_ctl);
	LOG_INF("      VDD_CTL: %08x", pmuvdd_reg->dcdc_vdd_ctl);
}
#endif

/********************************************************
*@brief: set vdd voltage
*@param: dev--pmuvdd device
*@param: vdd_mv--vdd voltage,unit is mv
*@return: 0--success, else fail
*@note:
*********************************************************
**/
static int set_vdd(const struct device *dev, uint32_t vdd_mv)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);
	unsigned int sel;

	if (vdd_mv < 550 || vdd_mv > 1300) {
		return -1;
	}

	sel = (vdd_mv - 550) / 50;
	sel = (sel << 4) | sel;  // set vdd s1 and s1ml
	/* VDD */
	pmuvdd_reg->vout_ctl1_s1m = (pmuvdd_reg->vout_ctl1_s1m & ~(0xff << 0)) | (sel << 0);

	k_busy_wait(33);

#if 0
	if(vdd_mv > 950) {
		sys_write32(0x0a403062, MEMORYCTL2);
	} else {
		sys_write32(0x0a403222, MEMORYCTL2);
	}
#endif

	return 0;
}

static int set_vd12(const struct device *dev, uint32_t vdd12_mv)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);
	unsigned int sel;

	if (vdd12_mv < 650 || vdd12_mv > 1400) {
		return -1;
	}

	sel = (vdd12_mv - 650) / 50;
	if (sel > 0xf)
		sel = 0xf;

	/* VD12 */
	pmuvdd_reg->vout_ctl1_s1m = (pmuvdd_reg->vout_ctl1_s1m & ~(0xf << 8)) | (sel << 8);

	k_busy_wait(33);

	return 0;
}

/********************************************************
*@brief: get current vdd voltage
*@param: dev--pmuvdd device
*@param: mode--vdd mode
*@return: vdd voltage by mode, unit is mv
*@note:
*********************************************************
**/
static uint32_t get_vdd(const struct device *dev, enum pmu_vdd_detect_mode mode)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);
	uint32_t sel, volt_mv = 0;

	if (mode == PMU_VDD_DET_SETBY_CPU) {
		//vdd set by cpu
		sel = pmuvdd_reg->vout_ctl1_s1m & VOUT_CTL1_S1M_VDD_SET_S1M_MASK;
		if (sel >= 0x0F) {
			sel = 0x0F;
		}

		volt_mv = 550 + sel * 50;
	} else {
		LOG_ERR("param error, not supported detect mode");
		return 0;
	}

	LOG_INF("get vdd is %dmv, mode(%d)", volt_mv, (int)mode);
	return volt_mv;
}

/********************************************************
*@brief: get dc5v plugin status
*@param: dev--pmuvdd device
*@return: true--dc5v is plugin; false--dc5v is plugout
*@note:
*********************************************************
**/
static bool get_dc5v_status(const struct device *dev)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);
	struct pmuvdd_drv_data *data = dev->data;
	int val;
	bool status;

	val = pmuvdd_reg->pmu_dc5v_det & PMU_DC5V_DET_DC5VIN_DET;
	if(val != 0) {
		status = true;
	} else {
		//status = false;
		status = data->dc5v_status;
	}

	return status;
}

static int set_dc5v_irq(const struct device *dev, bool enable)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);

	if (enable) {
		pmuvdd_reg->pmu_intmask |= PMU_INTMASK_DC5VIN_INTEN;
		pmuvdd_reg->pmu_intmask |= PMU_INTMASK_DC5VOUT_INTEN;
	} else {
		pmuvdd_reg->pmu_intmask &= ~PMU_INTMASK_DC5VIN_INTEN;
		pmuvdd_reg->pmu_intmask &= ~PMU_INTMASK_DC5VOUT_INTEN;
	}

	return 0;
}

static int set_dcdc_mode(const struct device *dev, bool dcdc_mode)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);

	if (dcdc_mode) {
		pmuvdd_reg->vout_ctl0 |= VOUT_CTL0_VD12_SW;
		pmuvdd_reg->vout_ctl0 |= VOUT_CTL0_VC18_SW;
	} else {
		pmuvdd_reg->vout_ctl0 &= ~VOUT_CTL0_VD12_SW;
		pmuvdd_reg->vout_ctl0 &= ~VOUT_CTL0_VC18_SW;
	}

	return 0;
}

static int set_segled(const struct device *dev, bool enable)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);

	if (enable) {
		pmuvdd_reg->vout_ctl0 |= VOUT_CTL0_SEG_LED_EN;
	} else {
		pmuvdd_reg->vout_ctl0 &= ~VOUT_CTL0_SEG_LED_EN;
	}

	return 0;
}

/********************************************************
*@brief: config pmu interrupt
*@param: dev--pmuvdd device
*@param: mask--interrupt mask
*@param: set_val--interrupt bitmap need to set
*@return: 0 -- success
*@note:
*********************************************************
**/
static int set_pmu_intmask(const struct device *dev, uint32_t mask, uint32_t set_val)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);
	struct pmuvdd_drv_data *data = dev->data;

	pmuvdd_reg->pmu_intmask = (pmuvdd_reg->pmu_intmask & ~mask) | set_val;
	LOG_INF("pmu intmask: 0x%08x\n", pmuvdd_reg->pmu_intmask);

	data->intmask_bitmap = pmuvdd_reg->pmu_intmask;

	return 0;
}


/********************************************************
*@brief: set powergate
*@param: dev--pmuvdd device
*@param: target--powergate target
*@param: mode--powergate mode
*@return: 0 -- success; others -- fail
*@note:
*********************************************************
**/
static int set_powergate(const struct device *dev, enum pwrgate_target target, uint8_t mode)
{
	struct acts_pwrgate_ram *pwrgate_reg = get_pwrgate_reg_base(dev);
	bool enable_flag = false, force_flag = false;

	if(mode & PWRGATE_ENABLE) {
		enable_flag = true;
	} else if(mode & PWRGATE_FORCE_EN) {
		force_flag = true;
	} else {
		; //empty
	}

	switch(target) {
		case PWRGATE_MAINCPU:
			if(enable_flag) {
				pwrgate_reg->pwrgate_dig |= PWRGATE_DIG_MAINCPU_PG;
				while(1) { //wait power ok
					if(pwrgate_reg->pwrgate_dig_ack & PWRGATE_DIG_ACK_MAINCPU_ACK) {
						break;
					}
				}
			} else {
				pwrgate_reg->pwrgate_dig &= ~PWRGATE_DIG_MAINCPU_PG;
			}
			break;

		default:
			break;
	}

	return 0;
}

/********************************************************
*@brief: get powergate
*@param: dev--pmuvdd device
*@param: target--powergate target
*@return: true -- powergate is enable; false -- disable
*@note:
*********************************************************
**/
static bool get_powergate(const struct device *dev, enum pwrgate_target target)
{
	bool result=false;
	struct acts_pwrgate_ram *pwrgate_reg = get_pwrgate_reg_base(dev);

	switch(target) {
		case PWRGATE_MAINCPU:
			if((pwrgate_reg->pwrgate_dig & PWRGATE_DIG_MAINCPU_PG) != 0) {
				result = true;
			}
			break;

		default:
			break;
	}

	return result;
}

/********************************************************
*@brief: shutdown special ram
*@param: dev--pmuvdd device
*@param: target_ram--ram to be shutdown
*@param mode 0--normal, 1--shutdown
*@return: 0 -- success; others -- fail
*@note:
*********************************************************
**/
static int shutdown_ram(const struct device *dev, enum ram_target target_ram, uint8_t mode)
{
	struct acts_pwrgate_ram *pwrgate_reg = get_pwrgate_reg_base(dev);

	pwrgate_reg->ram_shutdown0 |= (1<<target_ram);

	return 0;
}

/********************************************************
*@brief: retention special ram
*@param: dev--pmuvdd device
*@param: target_ram--ram to be retention
*@param: mode 0--normal; 1--retention mode
*@return: 0 -- success; others -- fail
*@note:
*********************************************************
**/
static int retention_ram(const struct device *dev, enum ram_target target_ram, uint8_t mode)
{
	return 0;
}

/* pmuvdd driver api */
static const struct pmuvdd_driver_api pmuvdd_driver_api = {
	.set_vdd_s1 = set_vdd,
	.get_vdd_s1 = get_vdd,
	.set_vd12_s1 = set_vd12,
	.get_dc5v_status = get_dc5v_status,
	.set_dc5v_irq    = set_dc5v_irq,
	.set_dcdc_mode   = set_dcdc_mode,
	.set_segled      = set_segled,
	.set_pmu_intmask = set_pmu_intmask,
	.set_powergate = set_powergate,
	.get_powergate = get_powergate,
	.shutdown_ram = shutdown_ram,
	.retention_ram = retention_ram,
};

static void _pmuvdd_init_memory_cfg(const struct device *dev)
{
	uint16_t i;
	uint32_t mem_shutdown_bitmap;
	uint32_t temp;
	uint32_t ram_shutdown_reg[2];
	uint32_t ram_clken_reg[2];

	struct acts_pwrgate_ram *pwrgate_reg = get_pwrgate_reg_base(dev);

	mem_shutdown_bitmap = 0;    //all ram not shutdown

	ram_shutdown_reg[0] = mem_shutdown_bitmap & 0x1FFFF;   //low 17 bits
	LOG_INF("ram shutdown reg: 0x%08x", ram_shutdown_reg[0]);

	pwrgate_reg->ram_shutdown0 = ram_shutdown_reg[0];

	memset(ram_clken_reg, 0, sizeof(ram_clken_reg));
	if(mem_shutdown_bitmap != 0) {
		for (i = 0; i < 32; i++) {
			if((mem_shutdown_bitmap & BIT(i)) == 0) { //ignore,no need shutdown
				continue;
			}

			if(i<8) {
				//RAM0~RAM7
				ram_clken_reg[0] |= BIT(1+i);
			} else if(i<14) {
				//RAM8~13
				ram_clken_reg[0] |= BIT(9+2*(i-8));
			} else if(i==14) {
				//SHARERAM
				ram_clken_reg[0] |= BIT(25);
			} else if(i==15) {
				//RAM_USB0
				ram_clken_reg[1] |= BIT(16);
			} else if(i==16) {
				//RAM_USB1
				ram_clken_reg[1] |= BIT(24);
			} else {
				; //empty
			}
		}
	}

#if 0 //TODO
	//ROM CLK
	ram_clken_reg[0] |= BIT(1);
	//SPI0CACHERAM CLK
	ram_clken_reg[0] |= BIT(30);
	//AUDDSP ROM CLK
	ram_clken_reg[1] |= BIT(0);
	//ASRCROM0 CLK
	ram_clken_reg[1] |= BIT(6);
	//ASRCROM1 CLK
	ram_clken_reg[1] |= BIT(7);
#endif

	temp = sys_read32(CMU_MEMCLKEN0);

	/* close ram clk */
	LOG_INF("ram_clken_reg: 0x%08x--0x%08x\n", ram_clken_reg[0], ram_clken_reg[1]);
	sys_write32(temp & ~ram_clken_reg[0], CMU_MEMCLKEN0);
	sys_write32(sys_read32(CMU_MEMCLKEN1)  & ~ram_clken_reg[1], CMU_MEMCLKEN1);

	/* choose BTRAMPRECLK as btram1 clk source if link.ld has define it */
	if ((uint32_t)__common_ram1_bss_start != 0) {
		sys_write32(sys_read32(CMU_MEMCLKSRC1) | BIT(14), CMU_MEMCLKSRC1);
		LOG_INF("btram1_bss_start=0x%08x\n", (uint32_t)__common_ram1_bss_start);
	}

	LOG_INF("shutdown reg: 0x%08x\n", pwrgate_reg->ram_shutdown0);

	LOG_INF("clken_reg: 0x%08x--0x%08x\n", sys_read32(CMU_MEMCLKEN0), sys_read32(CMU_MEMCLKEN1));
}

/********************************************************
*@brief: PMUVDD initialization
*@param: dev--pmuvdd device
*@return: 0 -- success
*@note:
*********************************************************
**/
static int pmuvdd_init(const struct device *dev)
{
	struct acts_pmu_vdd *pmuvdd_reg = get_pmuvdd_reg_base(dev);
	struct pmuvdd_drv_data *data = dev->data;
	int val;
	int opt = soc_dvfs_opt();

	pmuvdd_reg->dcdc_vdd_ctl = 0x754c04f0;
	pmuvdd_reg->vout_ctl0 &= ~VOUT_CTL0_VD12_SW;
	pmuvdd_reg->dcdc_vc18_ctl = 0xb5cc04f0;
	pmuvdd_reg->vout_ctl0 &= ~VOUT_CTL0_VC18_SW;
	pmuvdd_reg->vout_ctl0 |= VOUT_CTL0_VD12_25IN;
	LOG_INF("vd12/vc18 select ldo!\n");

#ifdef CONFIG_PMU_ONOFF_SHORT_DETECT
	pmuvdd_reg->pmu_intmask |= PMU_INTMASK_ONOFF_S_INTEN;
#endif

#ifdef CONFIG_PMU_ONOFF_USE_WIO0
	pmuvdd_reg->pmu_intmask |= PMU_INTMASK_WIO0LV_INTEN;
#endif

#ifdef CONFIG_WIO1_USE_GPIO
	sys_write32((sys_read32(WIO1_CTL) & (~0xf)), WIO1_CTL);
#ifdef CONFIG_WIO1_OUTPUT_HIGH
	sys_write32((sys_read32(WIO1_CTL) | (0x1<<6) | (0x1<<16)), WIO1_CTL);
#else
	sys_write32(((sys_read32(WIO1_CTL) | (0x1<<6)) & (~(0x1<<16))), WIO1_CTL);
#endif
#endif

	//pmuvdd_reg->vout_ctl1_s3 = 0x000640a3;  // vdd=0.6V, RF18 disable

	LOG_INF("vout_ctl0: 0x%08x", pmuvdd_reg->vout_ctl0);

	if (opt == 0){
		//vd12=1.4v vdd_s1m=1.3v vdd_s1ml=1.3v
		pmuvdd_reg->vout_ctl1_s1m = ((pmuvdd_reg->vout_ctl1_s1m & ~(0xfff << 0)) | (0xfff << 0));
	}else{
		//vd12=1.25v vdd_s1m=1.1v vdd_s1ml=1.1v
		pmuvdd_reg->vout_ctl1_s1m = ((pmuvdd_reg->vout_ctl1_s1m & ~(0xfff << 0)) | (0xcbb << 0));
	}
	LOG_INF("vout_ctl1_s1: 0x%08x, vout_ctl1_s1m: 0x%08x, vout_ctl1_s3: 0x%08x",
	        pmuvdd_reg->vout_ctl1_s1,
	        pmuvdd_reg->vout_ctl1_s1m,
	        pmuvdd_reg->vout_ctl1_s3);

	/* init shutdown all ram except cpu use ram */
	_pmuvdd_init_memory_cfg(dev);

#if 0 //TODO
	/* init powergate, close dsp/bt, only enable maincpu */
	pwrgate_reg->pwrgate_dig = PWRGATE_DIG_MAINCPU_PG;
#endif

	//init dc5v status
	val = pmuvdd_reg->pmu_dc5v_det & PMU_DC5V_DET_DC5VIN_DET;
	if(val != 0) {
		data->dc5v_status = true;
	} else {
		data->dc5v_status = false;
	}

#if 0
	//enable dv5vLV irq
	set_pmu_intmask(dev, PMU_INTMASK_DC5VLV_INTEN, PMU_INTMASK_DC5VLV_INTEN);
#endif

	LOG_INF("init dc5v status: %s", data->dc5v_status?"plug in!":"plug out!");

	return 0;
}


#ifdef CONFIG_PM_DEVICE
int pmuvdd_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;
	//const struct pmuvdd_config_data *cfg = device->config;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		LOG_INF("pmuvdd wakeup\n");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("pmuvdd sleep\n");
		break;

	default:
		ret = -EINVAL;
		break;
	}
	return 0;
}
#else
#define pmuvdd_pm_control 	NULL
#endif


/* pmuvdd driver data */
static struct pmuvdd_drv_data pmuvdd_drv_data0;

/* pmuvdd config data */
static const struct pmuvdd_config_data pmuvdd_config_data0 = {
	.reg_base = PMUVDD_REG_BASE,
	.pwrgate_reg_base = PWRGATE_REG_BASE,
};

#if DT_NODE_HAS_STATUS(PMUVDDNODE, okay)

/* PMUVDD pm device define */
PM_DEVICE_DT_DEFINE(PMUVDDNODE, pmuvdd_pm_control);
/* PMUVDD DT device define */
DEVICE_DT_DEFINE(PMUVDDNODE, &pmuvdd_init, PM_DEVICE_DT_GET(PMUVDDNODE),
	    &pmuvdd_drv_data0, &pmuvdd_config_data0,
	    PRE_KERNEL_1, 20, &pmuvdd_driver_api);

#endif

