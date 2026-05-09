/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @brief PWM controller driver for Actions SoC
 */

#define DT_DRV_COMPAT actions_acts_pwm

#include <zephyr/sys/__assert.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <zephyr/init.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/logging/log.h>
#include <drivers/pwm_acts.h>
#include <drivers/dma_acts.h>
#include <errno.h>
#include <stdbool.h>
#include <soc.h>
#include <soc_regs.h>
#include "pwm_context.h"
#include <soc.h>

LOG_MODULE_REGISTER(pwm, CONFIG_PWM_LOG_LEVEL);

#define PWMXNODE(N)                 DT_NODELABEL(pwm##N)
#define PWMXCLKNODE(N)              DT_NODELABEL(cmudpwm##N)
#define PWMNODE                     PWMXNODE(0)
#define PWMX_BASE(N)                DT_REG_ADDR(PWMXNODE(N))
#define PWM_BASE                    DT_REG_ADDR(PWMXNODE(0))

#define CMU_PWMCLK_CLKSEL_SHIFT		(9)
#define CMU_PWMCLK_CLKSEL_MASK		(0x3 << CMU_PWMCLK_CLKSEL_SHIFT)
#define CMU_PWMCLK_CLK_SEL(x)		((x) << CMU_PWMCLK_CLKSEL_SHIFT)
#define CMU_PWMCLK_CLKSEL_HOSC		CMU_PWMCLK_CLK_SEL(1)
#define CMU_PWMCLK_CLKSEL_CK64M		CMU_PWMCLK_CLK_SEL(2)
#define CMU_PWMCLK_CLKSEL_SPLL96M   CMU_PWMCLK_CLK_SEL(2)
#define CMU_PWMCLK_CLKSEL_32K       CMU_PWMCLK_CLK_SEL(0)

#define CMU_PWMCLK_CLKDIV_SHIFT		(0)
#define CMU_PWMCLK_CLKDIV(x)		((x) << CMU_PWMCLK_CLKDIV_SHIFT)
#define CMU_PWMCLK_CLKDIV_MASK		CMU_PWMCLK_CLKDIV(0x1FF)

#define DMA_IRQ_TC                  (0) /* DMA completion flag */
#define DMA_IRQ_HF                  (1) /* DMA half-full flag */

#define CLOCK_RC32K_HZ              32000
#define CLOCK_HOSC_HZ               (CONFIG_HOSC_CLK_MHZ * 1000000)
#define CLOCK_RC64M_HZ              64000000
#define CLOCK_SPLL96M_HZ            96000000

enum PWM_GROUP {
	PWM_GROUP0_REG,
	PWM_GROUP1_REG,
	PWM_GROUP2_REG,
	PWM_GROUP3_REG,
	PWM_GROUP4_REG,
	PWM_GROUP5_REG,
	PWM_GROUP_MAX,
};

#define PWM_FIFO_REG                (6)
#define PWM_IR_REG                  (7)
#define PWM_INTCTL_REG              (8)
#define PWM_PENDING_REG             (9)

enum PWM_MODE {
	PWM_DEFAULT_REG,
	PWM_FIX_INIT,
	PWM_BTH_INIT,
	PWM_PRG_INIT,
	PWM_IR_INIT,
	PWM_MODE_MAX,
};

enum UPDATE_FLAG {
	PWM_HW_UPDATE_NONE,   //no need instantly update, update pwm run param after transfer sequence.
	PWM_HW_UPDATE_ALL,    //instantly update counter, repeat, compare
	PWM_HW_UPDATE_COMPARE,//instantly update compare
};

enum PWM_MODE_SEL{
	PWM_MODE_SEL_DISABLE,
	PWM_MODE_SEL_NORMAL,
	PWM_MODE_SEL_PRG,
	PWM_MODE_SEL_BTH,
};

/* status: <bit0~2: mode bit> <bit3~12: chan enable bit> */
#define PWM_MODE_MASK                        (0x7)
#define PWM_chan(x)                          (1 << (3 + x))
#define PWM_chan_MASK                        (0x1ff8)

#define PWM_MODE_SEL_MASK			         (0x03)

struct pwm_acts_data {
	struct device *dma_dev;
	int dma_chan;
	int (*program_callback)(void *cb_data, u8_t reason);
	int (*repeat_callback)(void *cb_data, u8_t reason);
	void *cb_data;
	void *repeat_cb_data;
	u32_t freq;
	u16_t group_init_status;
};

struct pwm_acts_config {
	u32_t   base;
	u32_t   clock_base;
	const struct pinctrl_dev_config *pincfg;
	void (*irq_config_func)(void);
	const char *dma_dev_name;
	u32_t   frequency;
	u8_t	clock_src;
	u8_t	clock_id;
	u8_t	reset_id;
	u8_t    txdma_id;
	u8_t    dma_chan;
	u8_t    pwm;
	u8_t    chans;
	u8_t    flag_use_dma;
};

static const struct device *pwm_dev[PWM_GROUP_MAX] = {NULL};

/* check if @param period_cycles equals to the pwm reg(cnt_max)value or not */
static int check_period_cycles_equals_cntmax(u32_t base, u32_t period_cycles)
{
	struct acts_pwm_groupx *pwm = (struct acts_pwm_groupx *)base;

	if (pwm->cntmax == period_cycles)
		return 0;
	else
		return -ESRCH;
}

/*
 * Set the period and pulse width for a PWM pin.
 *
 * Parameters
 * base: the PWM groupx reg base.
 * period_cycles: Period (in timer count)
 * pulse_cycles: Pulse width (in timer count).
 * chan: PWM channel to set
 * function: instantly update PWM setting or not.
 * @param flags Flags for pin configuration (polarity).
 * return 0, or negative errno code
 */
static void pwm_acts_groupx_fix_init(u32_t base, u32_t period_cycles, u32_t pulse_cycles, u8_t chan, u8_t function, pwm_flags_t flags)
{
	struct acts_pwm_groupx *pwm = (struct acts_pwm_groupx *)base;
	u32_t pol_param;

	pwm->ctrl0 |= PWMx_CTRL_CHx_MODE_SEL(chan, PWM_MODE_SEL_NORMAL);

	if (chan < 4) {
		pol_param = PWMx_CH_CTL0_CHx_POL_SEL(chan);
		if (flags)
			pwm->ch_ctrl0 |= pol_param;
		else
			pwm->ch_ctrl0 = pwm->ch_ctrl0 & (~pol_param);

	} else if (chan < 8){
		pol_param = PWMx_CH_CTL1_CHx_POL_SEL(chan);
		if (flags)
			pwm->ch_ctrl1 |= pol_param;
		else
			pwm->ch_ctrl1 = pwm->ch_ctrl1 & (~pol_param);
	} else {
		pol_param = PWM1_CH_CTL2_CHx_POL_SEL(chan);
		if (flags)
			pwm->ch_ctrl2 |= pol_param;
		else
			pwm->ch_ctrl2 = pwm->ch_ctrl2 & (~pol_param);
	}

	if (function == PWM_HW_UPDATE_ALL) { //instantly update all: counter, repeat_cnt and comparex
		pwm->cntmax = period_cycles;
		pwm->cmp[chan] = pulse_cycles;

		if ((pwm->ctrl1 & PWMx_CTRL_HUA) == 0)
			pwm->ctrl1 |= PWMx_CTRL_HUA;
		else {
			k_usleep(30);
			pwm->ctrl1 |= PWMx_CTRL_HUA;
		}

		return;
	} else if (function == PWM_HW_UPDATE_COMPARE) {//only update comparex instantly
		pwm->cntmax = period_cycles;
		pwm->cmp[chan] = pulse_cycles;

		if ((pwm->ctrl1 & PWMx_CTRL_HUC(chan)) == 0)
			pwm->ctrl1 |= PWMx_CTRL_HUC(chan);
		else {
			k_usleep(30);
			pwm->ctrl1 |= PWMx_CTRL_HUC(chan);
		}

		return;
	}

	/* after update event comes(ie repeat_cnt == 0), the update will be effective */
	pwm->cntmax = period_cycles;
	pwm->cmp[chan] = pulse_cycles;

	pwm->ctrl0 |= PWMx_CTRL_CNT_EN;
}

static void pwm_acts_update_next_repeat(struct pwm_acts_data *data, const struct pwm_acts_config *cfg)
{
	uint8_t  chan_en_bit = 0;
	uint32_t origin_int_ctl_val;
	uint32_t changed_int_ctl_val;
	struct acts_pwm_groupx *pwm = (struct acts_pwm_groupx *)cfg->base;
	uint32_t group = cfg->pwm;
	pwm_repeat_cb_data_t *usr_data = data->repeat_cb_data;

	/* give callback to app programer to set repeat params, meet demand for sync setting repeat */
	data->repeat_callback(usr_data, 0);

	/* group0/1 respectively has 6/10 chan, chan0~5/chan0~9 */
	if ((group == PWM_GROUP0_REG) || (group == PWM_GROUP1_REG)){
		/* next repeat will be loaded, update the cnt_max/duty/repeat */
		if (usr_data->reload_flag){

			for (int i = 0; i < cfg->chans; i++){
				if (usr_data->ctrl.multi_ch_en & (0x01 << i)){
					pwm_acts_groupx_fix_init(cfg->base, \
											usr_data->ctrl.period_cycles, \
											usr_data->ctrl.pulse_cycles.multi_pulse_cycles[i], \
											i, \
											PWM_HW_UPDATE_NONE, \
											usr_data->ctrl.polarity);

					/* record which chan is used */
					chan_en_bit |= (1 << i);
				}
			}

			pwm_acts_groupx_fix_init(cfg->base, \
									usr_data->ctrl.period_cycles, \
									usr_data->ctrl.pulse_cycles.single_pulse_cycles, \
									usr_data->chan, \
									PWM_HW_UPDATE_NONE, \
									usr_data->ctrl.polarity);

			/* record which chan is used */
			chan_en_bit |= (1 << (usr_data->chan));

			/* clear unused chan */
			for (int i = 0; i < cfg->chans; i++){
				if ((chan_en_bit & (0x01 << i)) == 0x00){
					pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(i, PWM_MODE_SEL_MASK));
				}
			}

			pwm->ctrl1 |= PWMx_CTRL_CU;
		} else{
			/* if no demand for trans next repeat data, clear all chan */
			for (int i = 0; i < cfg->chans; i++)
				pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(i, PWM_MODE_SEL_MASK));

			/* close repeat_cnt==0 irq, due to disable chan mode will not influence the irq trig in IC */
			origin_int_ctl_val = sys_read32(PWM_INT_CTL(PWM_BASE));
			if (group == PWM_GROUP0_REG)
				changed_int_ctl_val = ~(PWM_INTCTL_G0REPEAT);
			else
				changed_int_ctl_val = ~(PWM_INTCTL_G1REPEAT);
			sys_write32(changed_int_ctl_val & origin_int_ctl_val, PWM_INT_CTL(PWM_BASE));
		}
	} else { /* group2~5 respectively has 1 chan, chan0 */
		/* next repeat will be effective, update the cnt_max/duty/repeat */
		if (usr_data->reload_flag){

			pwm_acts_groupx_fix_init(cfg->base, \
									usr_data->ctrl.period_cycles, \
									usr_data->ctrl.pulse_cycles.single_pulse_cycles, \
									0, \
									PWM_HW_UPDATE_NONE, \
									usr_data->ctrl.polarity);

			pwm->ctrl1 |= PWMx_CTRL_CU;
		} else {
			pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(0, PWM_MODE_SEL_MASK));
			/* close repeat_cnt==0 irq, due to disable chan mode will not influence the irq trig in IC */
			origin_int_ctl_val = sys_read32(PWM_INT_CTL(PWM_BASE));
			changed_int_ctl_val = ~((PWM_INTCTL_G2REPEAT) << ((cfg->chans + 1)*(group - PWM_GROUP2_REG)));
			sys_write32(changed_int_ctl_val & origin_int_ctl_val, PWM_INT_CTL(PWM_BASE));
		}
	}
}

void pwm_acts_repeat_event_process(u32_t pending, u32_t int_ctl)
{
	if (pending & PWM_PENDING_G0REPEAT) {
		sys_write32(PWM_PENDING_G0REPEAT, PWM_PENDING(PWM_BASE));
#if DT_NODE_HAS_STATUS(PWMXNODE(0), okay)
		/* if irq enable, we will do this */
		if (int_ctl & PWM_INTCTL_G0REPEAT) {
			struct device *pwm0_dev = (struct device *)DEVICE_DT_GET(PWMXNODE(0));
			pwm_acts_update_next_repeat(pwm0_dev->data, pwm0_dev->config);
		}
#endif
	}

	if (pending & PWM_PENDING_G1REPEAT) {
		sys_write32(PWM_PENDING_G1REPEAT, PWM_PENDING(PWM_BASE));
#if DT_NODE_HAS_STATUS(PWMXNODE(1), okay)
		/* if irq enable, we will do this */
		if (int_ctl & PWM_INTCTL_G1REPEAT) {
			struct device *pwm1_dev = (struct device *)DEVICE_DT_GET(PWMXNODE(1));
			pwm_acts_update_next_repeat(pwm1_dev->data, pwm1_dev->config);
		}
#endif
	}

	if (pending & PWM_PENDING_G2REPEAT) {
		sys_write32(PWM_PENDING_G2REPEAT, PWM_PENDING(PWM_BASE));
#if DT_NODE_HAS_STATUS(PWMXNODE(2), okay)
		/* if irq enable, we will do this */
		if (int_ctl & PWM_INTCTL_G2REPEAT) {
			struct device *pwm2_dev = (struct device *)DEVICE_DT_GET(PWMXNODE(2));
			pwm_acts_update_next_repeat(pwm2_dev->data, pwm2_dev->config);
		}
#endif
	}

	if (pending & PWM_PENDING_G3REPEAT) {
		sys_write32(PWM_PENDING_G3REPEAT, PWM_PENDING(PWM_BASE));
#if DT_NODE_HAS_STATUS(PWMXNODE(3), okay)
		/* if irq enable, we will do this */
		if (int_ctl & PWM_INTCTL_G3REPEAT) {
			struct device *pwm3_dev = (struct device *)DEVICE_DT_GET(PWMXNODE(3));
			pwm_acts_update_next_repeat(pwm3_dev->data, pwm3_dev->config);
		}
#endif
	}

	if (pending & PWM_PENDING_G4REPEAT) {
		sys_write32(PWM_PENDING_G4REPEAT, PWM_PENDING(PWM_BASE));
#if DT_NODE_HAS_STATUS(PWMXNODE(4), okay)
		/* if irq enable, we will do this */
		if (int_ctl & PWM_INTCTL_G4REPEAT) {
			struct device *pwm4_dev = (struct device *)DEVICE_DT_GET(PWMXNODE(4));
			pwm_acts_update_next_repeat(pwm4_dev->data, pwm4_dev->config);
		}
#endif
	}

	if (pending & PWM_PENDING_G5REPEAT) {
		sys_write32(PWM_PENDING_G5REPEAT, PWM_PENDING(PWM_BASE));
#if DT_NODE_HAS_STATUS(PWMXNODE(5), okay)
		/* if irq enable, we will do this */
		if (int_ctl & PWM_INTCTL_G5REPEAT) {
			struct device *pwm5_dev = (struct device *)DEVICE_DT_GET(PWMXNODE(5));
			pwm_acts_update_next_repeat(pwm5_dev->data, pwm5_dev->config);
		}
#endif
	}
}

void pwm_acts_isr(void *arg)
{
	/* clear ir fifo pending */
	if (PWM_PENDING_IR_FIFO_MASK & sys_read32(PWM_PENDING(PWM_BASE))) {
		sys_write32(PWM_PENDING_IR_FIFO_MASK, PWM_PENDING(PWM_BASE));
	}

	/* clear compare pending */
	if (PWM_PENDING_COMPARE_MASK & sys_read32(PWM_PENDING(PWM_BASE))) {
		sys_write32(PWM_PENDING_COMPARE_MASK, PWM_PENDING(PWM_BASE));
	}

	/* handle repeat pending */
	if (PWM_PENDING_REPEAT_MASK & sys_read32(PWM_PENDING(PWM_BASE))) {
		pwm_acts_repeat_event_process(sys_read32(PWM_PENDING(PWM_BASE)), sys_read32(PWM_INT_CTL(PWM_BASE)));
	}
}

static int pwm_acts_set_clk(const struct device *dev)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	u32_t freq_hz = cfg->frequency;
	u32_t clock_src_hz;
	u32_t div_mod;
	u16_t reg_div;
	bool  div_precise = true;

	if (!freq_hz) {
		LOG_ERR("pwm freqency is improperly configed");
		return -EINVAL;
	}

	/* get clock src freq */
	switch(cfg->clock_src) {
	case 0:
		clock_src_hz = CLOCK_RC32K_HZ;
		break;
	case 1:
		clock_src_hz = CLOCK_HOSC_HZ;
		break;
	case 2:
	#if defined CONFIG_SOC_FALCON
		clock_src_hz = CLOCK_RC64M_HZ;
	#elif defined CONFIG_SOC_EAGLE
		clock_src_hz = CLOCK_SPLL96M_HZ;
	#else
		clock_src_hz = CLOCK_RC64M_HZ;
	#endif
		break;
	default:
		LOG_ERR("unsupported pwm clk src");
		return -ENXIO;
	}

	reg_div = clock_src_hz / freq_hz;
	div_mod = clock_src_hz % freq_hz;

	/* Segmental calculate reg val according div factor */
	if (reg_div < 256) {
		if (div_mod)
			div_precise = false;
		data->freq = clock_src_hz / reg_div;
		reg_div -= 1;
	} else if ((reg_div >= 256) && (reg_div < 384)) {/* div: 256 */
		if ((reg_div != 256) || (div_mod))
			div_precise = false;
		data->freq = clock_src_hz / 256;
		reg_div = 255;
	} else if ((reg_div >= 384) && (reg_div < 768)) {/* div: 512 */
		if ((reg_div != 512) || (div_mod))
			div_precise = false;
		data->freq = clock_src_hz / 512;
		reg_div = 256;
	} else if ((reg_div >= 768) && (reg_div < 1536)) {/* div: 1024 */
		if ((reg_div != 1024) || (div_mod))
			div_precise = false;
		data->freq = clock_src_hz / 1024;
		reg_div = 257;
	} else if ((reg_div >= 1536) && (reg_div < 3072)) {/* div: 2048 */
		if ((reg_div != 2048) || (div_mod))
			div_precise = false;
		data->freq = clock_src_hz / 2048;
		reg_div = 258;
	} else if ((reg_div >= 3072) && (reg_div < 6144)) {/* div: 4096 */
		if ((reg_div != 4096) || (div_mod))
			div_precise = false;
		data->freq = clock_src_hz / 4096;
		reg_div = 259;
	} else if (reg_div >= 6144) {/* div: 8192 */
		if ((reg_div != 8192) || (div_mod))
			div_precise = false;
		data->freq = clock_src_hz / 8192;
		reg_div = 260;
	}

	/* init PWM clock */
	switch (cfg->clock_src) {
	case 0:
		sys_write32(CMU_PWMCLK_CLKSEL_32K   | CMU_PWMCLK_CLKDIV(reg_div), \
                    cfg->clock_base);
		break;
	case 1:
		sys_write32(CMU_PWMCLK_CLKSEL_HOSC  | CMU_PWMCLK_CLKDIV(reg_div), \
                    cfg->clock_base);
		break;
	case 2:
	#if defined CONFIG_SOC_FALCON
		sys_write32(CMU_PWMCLK_CLKSEL_CK64M | CMU_PWMCLK_CLKDIV(reg_div), \
                    cfg->clock_base);
	#elif defined CONFIG_SOC_EAGLE
		sys_write32(CMU_PWMCLK_CLKSEL_SPLL96M | CMU_PWMCLK_CLKDIV(reg_div), \
					cfg->clock_base);
	#else
		sys_write32(CMU_PWMCLK_CLKSEL_CK64M | CMU_PWMCLK_CLKDIV(reg_div), \
					cfg->clock_base);
	#endif
		break;
	default:
		LOG_ERR("unsupported pwm clk src");
		return -ENXIO;
	}

	if (div_precise) {
		LOG_INF("assign precise pwm cycles, baseclk=%d, demand_freq=%d, real_freq=%d",
				clock_src_hz, freq_hz, data->freq);
	} else {
		LOG_INF("cannot assign precise pwm cycles, baseclk=%d, demand_freq=%d, real_freq=%d",
				clock_src_hz, freq_hz, data->freq);
	}

	return 0;
}

static int pwm_acts_set_cycles(const struct device *dev, uint32_t channel,
				u32_t period_cycles, u32_t pulse_cycles, pwm_flags_t flags)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	u16_t status;

	status = data->group_init_status;

	LOG_INF("PWM@%d chan%d set period cycles %d, pulse cycles %d",
		cfg->pwm, channel, period_cycles, pulse_cycles);

	if (pulse_cycles > period_cycles) {
		LOG_ERR("pulse cycles %d is biger than period's %d", pulse_cycles, period_cycles);
		return -EINVAL;
	}

	if ((status&PWM_MODE_MASK) != PWM_DEFAULT_REG && (status&PWM_MODE_MASK) != PWM_FIX_INIT) {
		LOG_ERR("start a fix mode but have not stop this group before!");
		return -EINVAL;
	}

	if ((status & PWM_chan(channel)) == 0)//this group_chan have not initialized yet.
		pwm_acts_groupx_fix_init(cfg->base, period_cycles, pulse_cycles, channel, PWM_HW_UPDATE_NONE, flags);
	else if (!check_period_cycles_equals_cntmax(cfg->base, period_cycles))//cntmax == period_cycles, instantly update comparex
		pwm_acts_groupx_fix_init(cfg->base, period_cycles, pulse_cycles, channel, PWM_HW_UPDATE_COMPARE, flags);
	else //used before, but cntmax != period_cycles, should instantly update counter, comparex.
		pwm_acts_groupx_fix_init(cfg->base, period_cycles, pulse_cycles, channel, PWM_HW_UPDATE_ALL, flags);

	data->group_init_status = PWM_FIX_INIT | PWM_chan(channel) | status;


	int ret = pinctrl_apply_state(cfg->pincfg, PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		LOG_ERR("pinctrl_apply_state() => %d", ret);
		return ret;
	}

	return 0;
}

void pwm_acts_set_breath_reg(struct acts_pwm_breath_mode *breath, pwm_breath_ctrl_t *ctrl)
{
	if (ctrl->stage_a_step)
		breath->pwm_bth_a = PWMx_BTHxy_EN | PWMx_BTHxy_XS(ctrl->stage_a_pwm) | PWMx_BTHxy_REPEAT(ctrl->stage_a_repeat) | PWMx_BTHxy_STEP(ctrl->stage_a_step);
	else
		breath->pwm_bth_a &= (~PWMx_BTHxy_EN);

	if (ctrl->stage_b_step)
		breath->pwm_bth_b = PWMx_BTHxy_EN | PWMx_BTHxy_XS(ctrl->stage_b_pwm) | PWMx_BTHxy_REPEAT(ctrl->stage_b_repeat) | PWMx_BTHxy_STEP(ctrl->stage_b_step);
	else
		breath->pwm_bth_b &= (~PWMx_BTHxy_EN);

	if (ctrl->stage_c_step)
		breath->pwm_bth_c = PWMx_BTHxy_EN | PWMx_BTHxy_XS(ctrl->stage_c_pwm) | PWMx_BTHxy_REPEAT(ctrl->stage_c_repeat) | PWMx_BTHxy_STEP(ctrl->stage_c_step);
	else
		breath->pwm_bth_c &= (~PWMx_BTHxy_EN);

	if (ctrl->stage_d_step)
		breath->pwm_bth_d = PWMx_BTHxy_EN | PWMx_BTHxy_XS(ctrl->stage_d_pwm) | PWMx_BTHxy_REPEAT(ctrl->stage_d_repeat) | PWMx_BTHxy_STEP(ctrl->stage_d_step);
	else
		breath->pwm_bth_d &= (~PWMx_BTHxy_EN);

	if (ctrl->stage_e_step)
		breath->pwm_bth_e = PWMx_BTHxy_EN | PWMx_BTHxy_XS(ctrl->stage_e_pwm) | PWMx_BTHxy_REPEAT(ctrl->stage_e_repeat) | PWMx_BTHxy_STEP(ctrl->stage_e_step);
	else
		breath->pwm_bth_e &= (~PWMx_BTHxy_EN);

	if (ctrl->stage_f_step)
		breath->pwm_bth_f = PWMx_BTHxy_EN | PWMx_BTHxy_XS(ctrl->stage_f_pwm) | PWMx_BTHxy_REPEAT(ctrl->stage_f_repeat) | PWMx_BTHxy_STEP(ctrl->stage_f_step);
	else
		breath->pwm_bth_f &= (~PWMx_BTHxy_EN);

	if (ctrl->stage_low_wait)
		breath->pwm_bth_hl = PWMx_BTHx_HL_L(ctrl->stage_low_wait) | PWMx_BTHx_HL_LEN;
	else
		breath->pwm_bth_hl &= (~PWMx_BTHx_HL_LEN);

	if (ctrl->stage_high_wait)
		breath->pwm_bth_hl |= (PWMx_BTHx_HL_H(ctrl->stage_high_wait) | PWMx_BTHx_HL_HEN);
	else
		breath->pwm_bth_hl &= (~PWMx_BTHx_HL_HEN);

	if (ctrl->start_dir)
		breath->pwm_bth_st = PWMx_BTHx_ST_ST(ctrl->start_pwm) | PWMx_BTHx_ST_DIR;
	else
		breath->pwm_bth_st = PWMx_BTHx_ST_ST(ctrl->start_pwm);
}

/*
 * Set the period and pulse width for a PWM pin.
 *
 * Parameters
 * cfg: Pointer to PWM config structure
 * ctrl: breath mode control
 * return 0, or negative errno code
 */
static void pwm_acts_groupx_breath_init(const struct pwm_acts_config *cfg, u8_t chan, pwm_breath_ctrl_t *ctrl)
{
	struct acts_pwm_groupx *pwm = (struct acts_pwm_groupx *)cfg->base;
	struct acts_pwm_breath_mode *breath = (struct acts_pwm_breath_mode *)(PWM_BREATH(cfg->base) + chan * PWM_BREATH_REG_SIZE);

	pwm->cntmax = ctrl->pwm_count_max;
	pwm_acts_set_breath_reg(breath, ctrl);

	for (int i = 0; i < cfg->chans; i++) {
		if (ctrl->multi_ch_en & (0x01 << i)) {
			breath = (struct acts_pwm_breath_mode *)(PWM_BREATH(cfg->base) + i * PWM_BREATH_REG_SIZE);
			pwm_acts_set_breath_reg(breath, ctrl);
			if(ctrl->breath_en)
				pwm->ctrl0 |= PWMx_CTRL_CHx_MODE_SEL(i, PWM_MODE_SEL_BTH);
			else
				pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(i, PWM_MODE_SEL_BTH));
		}
	}

	if (ctrl->breath_en)
		pwm->ctrl0 |= PWMx_CTRL_CHx_MODE_SEL(chan, PWM_MODE_SEL_BTH) | PWMx_CTRL_CNT_EN;
	else
		pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(chan, PWM_MODE_SEL_BTH));
}

static int pwm_acts_set_breath_mode(const struct device *dev, uint32_t channel, pwm_breath_ctrl_t *ctrl)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	uint32_t group;
	u16_t status;

	group = cfg->pwm;
	status = data->group_init_status;

	if ((status & PWM_MODE_MASK) != PWM_BTH_INIT && (status & PWM_MODE_MASK)!= PWM_DEFAULT_REG) {
		LOG_ERR("start a breath mode but have not stop this group before!");
		return -EINVAL;
	}

	if (group == PWM_GROUP1_REG || group == PWM_GROUP2_REG || group == PWM_GROUP3_REG || group == PWM_GROUP4_REG)
		pwm_acts_groupx_breath_init(cfg, channel, ctrl);
	else {
		LOG_ERR("unsupported pwm@%d chan%d", cfg->pwm, channel);
		return -EINVAL;
	}

	data->group_init_status = PWM_BTH_INIT | PWM_chan(channel) | status;

	for (int i = 0; i < cfg->chans; i++) {
		if(ctrl->multi_ch_en & (0x01 << i))
			data->group_init_status |= PWM_chan(i);
	}

	return 0;
}

static void dma_done_callback(const struct device *dev, void *callback_data, uint32_t ch, int type)
{
	struct pwm_acts_data *data = (struct pwm_acts_data *)callback_data;
	int ret;

	LOG_DBG("pwm dma transfer is done");

	/* give app programer callback, they can continuously transfer next program buffer,
	meet demand for reloadding or continuingly-transferring */
	if (data->program_callback != NULL) {
		ret = data->program_callback(data->cb_data, PWM_PROGRAM_DMA_IRQ_TC);
		if (ret < 0)
			dma_stop(dev, data->dma_chan);
	}
}

static int pwm_acts_start_dma(const struct pwm_acts_config *cfg,
				  struct pwm_acts_data *data,
				  uint32_t dma_chan,
				  void *buf,
				  int32_t len,
				  bool is_tx,
				  u8_t trans_bitwidth,
				  void *callback)
{
	struct acts_pwm_fifo *pwm_fifo = (struct acts_pwm_fifo *)PWM_FIFO(PWM_BASE);
	struct dma_config dma_cfg = {0};
	struct dma_block_config dma_block_cfg = {0};

	if (callback) {
		dma_cfg.dma_callback = (dma_callback_t)callback;
		dma_cfg.user_data = data;
		dma_cfg.complete_callback_en = 1;
	}

	dma_cfg.block_count = 1;
	dma_cfg.head_block = &dma_block_cfg;
	dma_block_cfg.block_size = len;
	if (is_tx) {
		dma_cfg.dma_slot = cfg->txdma_id;
		dma_cfg.channel_direction = MEMORY_TO_PERIPHERAL;
		dma_block_cfg.source_address = (uint32_t)buf;
		dma_block_cfg.dest_address = (uint32_t)&pwm_fifo->fifodat;
		if (trans_bitwidth == PWM_DATA_BITW_8) {
			dma_cfg.dest_data_size = 1;
		} else if (trans_bitwidth == PWM_DATA_BITW_16) {
			dma_cfg.dest_data_size = 2;
		} else if ((trans_bitwidth == PWM_DATA_BITW_24) || (trans_bitwidth == PWM_DATA_BITW_32)) {
			dma_cfg.dest_data_size = 4;
		} else {
			LOG_WRN("unsupported pwm trans bitwidth");
		}
	} else {
		return -EINVAL;
	}

	dma_cfg.source_burst_length = 1;

	if (dma_config(data->dma_dev, dma_chan, &dma_cfg)) {
		LOG_ERR("dma%d config error", dma_chan);
		return -1;
	}

	if (dma_start(data->dma_dev, dma_chan)) {
		LOG_ERR("dma%d start error", dma_chan);
		return -1;
	}

	return 0;
}

static void pwm_acts_stop_dma(const struct pwm_acts_config *cfg,
					 struct pwm_acts_data *data,
					 uint32_t dma_chan)
{
	dma_stop(data->dma_dev, dma_chan);
}

static int pwm_acts_wait_fifo_status(struct acts_pwm_fifo *pwm_fifo, uint16_t timeout)
{
	int start_time;

	start_time = k_uptime_get_32();

	while(!(pwm_fifo->fifosta & (1 << PWM_FIFOSTA_EMPTY))) {
		if(k_uptime_get_32() - start_time > 500)
			return -EINVAL;
	}

	return 0;
}

/* dma transfers data to pwm fifo, make sure pwm fifo in every chans has data then enable count */
static int pwm_acts_wait_fifo_data(struct acts_pwm_fifo *pwm_fifo, uint8_t num_chan, uint16_t timeout)
{
	int start_time;

	start_time = k_uptime_get_32();

	/* make sure pwm fifo in every chans has data */
	while (((pwm_fifo->fifosta & PWM_FIFOSTA_LEVEL_MASK) >> PWM_FIFOSTA_LEVEL_SHIFT)
	         > (PWM_FIFOSTA_MAX_EMPTY_LEVEL - num_chan)) {
		if (k_uptime_get_32() - start_time > timeout) {
			LOG_WRN("pwm waits fifo data timeout, pwm may lose waveform");
			return -EINVAL;
		}
	}

	return 0;
}

static int pwm_acts_dma_transfer(const struct pwm_acts_config *cfg, struct pwm_acts_data *data, u8_t chan, pwm_program_ctrl_t *ctrl)
{
	struct acts_pwm_groupx *pwm = (struct acts_pwm_groupx *)cfg->base;
	struct acts_pwm_fifo *pwm_fifo = (struct acts_pwm_fifo *)PWM_FIFO(PWM_BASE);
	int ret;
	uint32_t fifoctl_val;
	uint8_t trans_bitwidth = PWM_DATA_BITW_DEFAULT;
	uint8_t num_chan = 1; // at least one channel is opened

	/* enable the chosed chan */
	pwm->ctrl0 |= PWMx_CTRL_CHx_MODE_SEL(chan, PWM_MODE_SEL_PRG);

	/* if yes or no use ram transfer cntmax*/
	if (!ctrl->use_cntmax_reg_subst_ram) {
		pwm->ctrl0 |= PWMx_CTRL_CM;
	} else {
		pwm->cntmax = ctrl->use_cntmax_reg_subst_ram;
		pwm->ctrl0 &= ~PWMx_CTRL_CM;
	}

	/* if yes or no use ram transfer repeat */
	if (!ctrl->use_repeat_reg_subst_ram) {
		pwm->ctrl0 |= PWMx_CTRL_RM;
	} else {
		pwm->repeat = ctrl->use_repeat_reg_subst_ram;
		pwm->ctrl0 &= ~PWMx_CTRL_RM;
	}

	/* if simultaneously used other chans in the same group, should enable */
	for (int i = 0; i < cfg->chans; i++) {
		if (ctrl->multi_ch_en & (0x01 << i)) {
			pwm->ctrl0 |= PWMx_CTRL_CHx_MODE_SEL(i, PWM_MODE_SEL_PRG);
			/* calulate how many chans will be used for program/duty bit mode */
			if (i != chan) {
				num_chan++;
			}
		}
	}

	if (pwm_acts_wait_fifo_status(pwm_fifo, 500)) {
		LOG_ERR("time out error, pwm fifo can not be empty!");
		return -EINVAL;
	}

	fifoctl_val = pwm_fifo->fifoctl;
	fifoctl_val &= ~PWM_FIFOCTL_PWM_SEL_MASK;
	fifoctl_val = PWM_FIFOCTL_PWM_SEL(cfg->pwm);

	if (ctrl->duty_bit_mode) {
		fifoctl_val &= ~PWM_FIFOCTL_MODE_MASK;
		if (ctrl->bitwidth == PWM_DATA_BITW_32) {
			fifoctl_val |= PWM_FIFOCTL_MODE_BIT32;
		} else if (ctrl->bitwidth == PWM_DATA_BITW_24) {
			fifoctl_val |= PWM_FIFOCTL_MODE_BIT24;
		} else if (ctrl->bitwidth == PWM_DATA_BITW_16) {
			fifoctl_val |= PWM_FIFOCTL_MODE_BIT16;
		} else {
			LOG_WRN("unsupported duty parsing bitwidth!");
		}
		fifoctl_val &= ~PWM_FIFOCTL_MODE_DUTY_CASE_MASK;
		fifoctl_val |= PWM_FIFOCTL_MODE_DUTY_CASE0(ctrl->duty_case0);
		fifoctl_val |= PWM_FIFOCTL_MODE_DUTY_CASE1(ctrl->duty_case1);
		trans_bitwidth = ctrl->bitwidth;
	}

	fifoctl_val |= PWM_FIFOCTL_START;
	pwm_fifo->fifoctl = fifoctl_val;

	/* close cnt_en then set dma to fix losing waveform in program or duty bit mode */
	pwm->ctrl0 &= ~PWMx_CTRL_CNT_EN;

	ret = pwm_acts_start_dma(cfg, data, data->dma_chan, ctrl->ram_buf, ctrl->ram_buf_len, 1, trans_bitwidth, dma_done_callback);

	if (ret) {
		LOG_ERR("failed to start dma chan 0x%x\n", data->dma_chan);
		goto out;
	}

	/* make sure pwm fifo has data to produce waveform */
	pwm_acts_wait_fifo_data(pwm_fifo, num_chan, 500);

	pwm->ctrl0 |= PWMx_CTRL_CNT_EN;

	return ret;

out:
	pwm_acts_stop_dma(cfg, data, data->dma_chan);

	if (pwm_acts_wait_fifo_status(pwm_fifo, 500)) {
		LOG_ERR("time out error, pwm fifo can not be empty!");
		return -EINVAL;
	}

	pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(chan, PWM_MODE_SEL_MASK) | PWMx_CTRL_CM | PWMx_CTRL_RM | PWMx_CTRL_CNT_EN);

	for (int i = 0; i < cfg->chans; i++){
		if (ctrl->multi_ch_en & (0x01 << i))
			pwm->ctrl0 &= ~(PWMx_CTRL_CHx_MODE_SEL(i, PWM_MODE_SEL_MASK));
	}

	pwm_fifo->fifoctl &= ~(PWM_FIFOCTL_START);

	return -EAGAIN;
}

static int pwm_acts_set_program_mode(const struct device *dev, uint32_t channel, pwm_program_ctrl_t *ctrl)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	uint32_t group;
	u16_t status;

	group  = cfg->pwm;
	status = data->group_init_status;

	if ((status & PWM_MODE_MASK) != PWM_PRG_INIT && (status & PWM_MODE_MASK)!= PWM_DEFAULT_REG) {
		LOG_ERR("this group has been used for other mode, please stop the old, then start the program mode!");
		return -EINVAL;
	}

	/* should not exist above two group in grogram mode, if already exits, return err */
	for (int i = 0; i < PWM_GROUP_MAX; i++){
		/* foreach every pwm group to check if other groups have used program mode or not */
		const struct device *pdev = pwm_dev[i];
		struct pwm_acts_data *pdata = pwm_dev[i]->data;
		if (pdev == NULL){
			continue ;
		}
		if (((pdata->group_init_status & 0x3) == PWM_PRG_INIT) \
			&& (i != group)){
			LOG_ERR("should not start the program mode in two groups, should stop that and start this group!");
			return -EINVAL;
		}
	}

	data->program_callback = ctrl->program_callback;

	if (group == PWM_GROUP0_REG || group == PWM_GROUP1_REG || group == PWM_GROUP2_REG || group == PWM_GROUP3_REG || group == PWM_GROUP4_REG) {
		pwm_acts_dma_transfer(cfg, data, channel, ctrl);
	} else {
		LOG_ERR("pwm@%d channel%d do not support program mode", group, channel);
		return -EINVAL;
	}

	data->group_init_status = PWM_PRG_INIT | PWM_chan(channel) | status;

	for (int i = 0; i < cfg->chans; i++){
		if (ctrl->multi_ch_en & (0x01 << i))
			data->group_init_status |= PWM_chan(i);
	}

	return 0;
}

static int pwm_acts_stop(const struct device *dev, uint32_t channel)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	struct acts_pwm_groupx *pwm = (struct acts_pwm_groupx *)cfg->base;
	unsigned int key;

	key = irq_lock();

	/* clear the pwm bit flag and the chan ctrl reg */
	data->group_init_status &= ~(PWM_chan(channel));
	pwm->ctrl0 &= ~PWMx_CTRL_CHx_MODE_SEL(channel, PWM_MODE_SEL_MASK);

	/* if all chan has been clear, should clear the mode status. */
	if (!(data->group_init_status & PWM_chan_MASK)) {
		pwm->ctrl0 &= ~PWMx_CTRL_CNT_EN;
		data->group_init_status = PWM_DEFAULT_REG;
	}

	irq_unlock(key);

	return 0;
}

static int pwm_acts_set_repeat_mode(const struct device *dev, uint32_t channel, pwm_repeat_ctrl_t *ctrl)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	struct acts_pwm_groupx *pwm;
	pwm_repeat_cb_data_t *cb_data;
	u16_t status;
	unsigned int key;

	if (ctrl->repeat == 0)
		return -EINVAL;

	key = irq_lock();

	status = data->group_init_status;
	pwm    = (struct acts_pwm_groupx *)(cfg->base);

	switch (cfg->pwm){
		case PWM_GROUP0_REG:
			sys_write32(PWM_INTCTL_G0REPEAT | sys_read32(PWM_INT_CTL(PWM_BASE)), PWM_INT_CTL(PWM_BASE));
			break;
		case PWM_GROUP1_REG:
			sys_write32(PWM_INTCTL_G1REPEAT | sys_read32(PWM_INT_CTL(PWM_BASE)), PWM_INT_CTL(PWM_BASE));
			break;
		case PWM_GROUP2_REG:
			sys_write32(PWM_INTCTL_G2REPEAT | sys_read32(PWM_INT_CTL(PWM_BASE)), PWM_INT_CTL(PWM_BASE));
			break;
		case PWM_GROUP3_REG:
			sys_write32(PWM_INTCTL_G3REPEAT | sys_read32(PWM_INT_CTL(PWM_BASE)), PWM_INT_CTL(PWM_BASE));
			break;
		case PWM_GROUP4_REG:
			sys_write32(PWM_INTCTL_G4REPEAT | sys_read32(PWM_INT_CTL(PWM_BASE)), PWM_INT_CTL(PWM_BASE));
			break;
		case PWM_GROUP5_REG:
			sys_write32(PWM_INTCTL_G5REPEAT | sys_read32(PWM_INT_CTL(PWM_BASE)), PWM_INT_CTL(PWM_BASE));
			break;
		default:
			return -EINVAL;
	}

	pwm->repeat = ctrl->repeat;
	pwm->ctrl1 |= PWMx_CTRL_HUA;
	pwm->ctrl1 |= PWMx_CTRL_CU;

	/* if other chans are simutaneously set to repeat mode, should enable */
	for (int i = 0; i < cfg->chans; i++) {
		if(ctrl->multi_ch_en & (0x01 << i)) {
			data->group_init_status |= PWM_chan(i);
			if((status & PWM_chan(i)) == 0)//this group_chan have not initialized yet.
				pwm_acts_groupx_fix_init(cfg->base, ctrl->period_cycles, ctrl->pulse_cycles.multi_pulse_cycles[i], i, PWM_HW_UPDATE_NONE, ctrl->polarity);
			else
				pwm_acts_groupx_fix_init(cfg->base, ctrl->period_cycles, ctrl->pulse_cycles.multi_pulse_cycles[i], i, PWM_HW_UPDATE_ALL, ctrl->polarity);		
		}
	}

	if ((status & PWM_chan(channel)) == 0)//this group_chan have not initialized yet.
		pwm_acts_groupx_fix_init(cfg->base, ctrl->period_cycles, ctrl->pulse_cycles.single_pulse_cycles, channel, PWM_HW_UPDATE_NONE, ctrl->polarity);
	else
		pwm_acts_groupx_fix_init(cfg->base, ctrl->period_cycles, ctrl->pulse_cycles.single_pulse_cycles, channel, PWM_HW_UPDATE_ALL, ctrl->polarity);

	data->group_init_status |= PWM_FIX_INIT | PWM_chan(channel);

	data->repeat_cb_data = ctrl->cb_data;
	cb_data          = (pwm_repeat_cb_data_t *)data->repeat_cb_data;
	cb_data->dev     = dev;
	cb_data->chan    = channel;

	data->repeat_callback = ctrl->repeat_callback;

	irq_unlock(key);

	return 0;
}

/*
 * Get the clock rate (cycles per second) for a PWM pin.
 *
 * Parameters
 * dev: Pointer to PWM device structure
 * channel: PWM channel number
 * cycles: Pointer to the memory to store clock rate (cycles per second)
 *
 * return 0, or negative errno code
 */
static int pwm_acts_get_cycles_per_sec(const struct device *dev, uint32_t channel,
					u64_t *cycles)
{
	struct pwm_acts_data *data = dev->data;

	/* pwm_acts_set_clk func in pwm_acts_init has stored frequency of pwm */
	*cycles = data->freq;

	return 0;
}

int pwm_acts_init(const struct device *dev)
{
	const struct pwm_acts_config *cfg = dev->config;
	struct pwm_acts_data *data = dev->data;
	int ret;

	/* reset pwm controller */
	acts_reset_peripheral(cfg->reset_id);

	/* enable pwm controller clock */
	acts_clock_peripheral_enable(cfg->clock_id);

	/* set pwm frequency according to dts */
	pwm_acts_set_clk(dev);

	/* Connect pins to the peripheral */
	ret = pinctrl_apply_state(cfg->pincfg, PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		LOG_ERR("pinctrl_apply_state() => %d", ret);
		return ret;
	}

	if (cfg->flag_use_dma) {
		data->dma_dev = (struct device *)device_get_binding(cfg->dma_dev_name);
		if (!data->dma_dev) {
			LOG_ERR("Bind DMA device %s error", cfg->dma_dev_name);
			return -ENOENT;
		}

		data->dma_chan = dma_request(data->dma_dev, cfg->dma_chan);
		if(data->dma_chan < 0){
			LOG_ERR("dma-dev rxchan config err chan=%d\n", data->dma_chan);
			return -ENODEV;
		}
		LOG_ERR("pwm dma chan=%d\n", data->dma_chan);
	}

	cfg->irq_config_func();

	data->group_init_status = 0;

	pwm_dev[cfg->pwm] = dev;

	return 0;
}

const struct pwm_driver_api pwm_acts_driver_api = {
	.set_cycles = pwm_acts_set_cycles,
	.set_repeat = pwm_acts_set_repeat_mode,
	.get_cycles_per_sec = pwm_acts_get_cycles_per_sec,
	.set_breath = pwm_acts_set_breath_mode,
	.set_program = pwm_acts_set_program_mode,
	.pwm_stop = pwm_acts_stop,
};

#ifdef CONFIG_PM_DEVICE

static int pwm_acts_resume(const struct device *dev)
{
	const struct pwm_acts_config *cfg = dev->config;

	pinctrl_apply_state(cfg->pincfg, PINCTRL_STATE_DEFAULT);

	acts_clock_peripheral_enable(cfg->clock_id);

	pwm_acts_set_clk(dev);

	return 0;
}

static int pwm_acts_suspend(const struct device *dev)
{
	struct pwm_acts_data *data = dev->data;
	const struct pwm_acts_config *cfg = dev->config;
	u16_t status;

	status = data->group_init_status & PWM_MODE_MASK;
	if((status != PWM_DEFAULT_REG) && (status != PWM_FIX_INIT)) {
		return -ESRCH;
	}
	status = data->group_init_status;
	if((PWM_FIX_INIT == (status & PWM_MODE_MASK))
		&& ((status & PWM_chan_MASK) != 0)) {
		return -ESRCH;
	}

	pinctrl_apply_state(cfg->pincfg, PINCTRL_STATE_SLEEP);

	acts_clock_peripheral_disable(cfg->clock_id);

	data->group_init_status = 0;

	return 0;
}

static int pwm_acts_pm_control(const struct device *dev,  enum pm_device_action action)
{
	int ret = 0;

	switch (action) {
		case PM_DEVICE_ACTION_SUSPEND:
			pwm_acts_suspend(dev);
			break;
		case PM_DEVICE_ACTION_RESUME:
			pwm_acts_resume(dev);
			break;
		default:
			break;
	}
	return ret;
}
#else
#define pwm_acts_pm_control 	NULL
#endif

static void pwm_acts_irq_config(void)
{
	IRQ_CONNECT(DT_IRQN(PWMNODE), DT_IRQ(PWMNODE, priority), \
				pwm_acts_isr, \
				NULL, 0);
	irq_enable(DT_IRQN(PWMNODE));
}

#define dma_use(N)  	(\
		.dma_dev_name =  DEVICE_DT_NAME(DT_NODELABEL(pdma0)), \
		.txdma_id = DT_PROP(PWMXNODE(N), dma_id),\
		.dma_chan = DT_PROP(PWMXNODE(N), dma_chan),\
		.flag_use_dma = 1,					\
		)

#define dma_not(N)	(\
		.flag_use_dma = 0, \
		 )

#define PWM_ACTS_DEFINE_CONFIG(N)                                 \
	PINCTRL_DT_DEFINE(PWMXNODE(N));                               \
	static const struct pwm_acts_config pwm##N##_acts_config = {  \
		.pwm      = N,                                            \
		.base	  = DT_REG_ADDR(PWMXNODE(N)),                     \
		.clock_base = DT_REG_ADDR(PWMXCLKNODE(N)),                \
		.clock_id = DT_PROP(PWMXNODE(N), clock_id),               \
		.reset_id = DT_PROP(PWMXNODE(N), reset_id),               \
		.clock_src = DT_PROP(PWMXNODE(N), clock_source),          \
		.frequency = DT_PROP(PWMXNODE(N), frequency),             \
		.chans     = DT_PROP(PWMXNODE(N), channels),              \
		.pincfg    = PINCTRL_DT_DEV_CONFIG_GET(PWMXNODE(N)),      \
		.irq_config_func = pwm_acts_irq_config,                   \
		COND_CODE_1(DT_PROP(PWMXNODE(N), use_program_mode), dma_use(N), dma_not(N))\
	}

#define PWM_ACTS_INIT(N) \
	PWM_ACTS_DEFINE_CONFIG(N); \
	PM_DEVICE_DT_DEFINE(PWMXNODE(N), pwm_acts_pm_control); \
	static struct pwm_acts_data pwm##N##_acts_data = {0}; \
	DEVICE_DT_DEFINE(PWMXNODE(N), \
				&pwm_acts_init, \
				PM_DEVICE_DT_GET(PWMXNODE(N)), \
				&pwm##N##_acts_data, &pwm##N##_acts_config, \
				POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE, \
				&pwm_acts_driver_api);

#if DT_NODE_HAS_STATUS(PWMXNODE(0), okay)
    PWM_ACTS_INIT(0)
#endif
#if DT_NODE_HAS_STATUS(PWMXNODE(1), okay)
    PWM_ACTS_INIT(1)
#endif
#if DT_NODE_HAS_STATUS(PWMXNODE(2), okay)
    PWM_ACTS_INIT(2)
#endif
#if DT_NODE_HAS_STATUS(PWMXNODE(3), okay)
    PWM_ACTS_INIT(3)
#endif
#if DT_NODE_HAS_STATUS(PWMXNODE(4), okay)
    PWM_ACTS_INIT(4)
#endif
#if DT_NODE_HAS_STATUS(PWMXNODE(5), okay)
    PWM_ACTS_INIT(5)
#endif
