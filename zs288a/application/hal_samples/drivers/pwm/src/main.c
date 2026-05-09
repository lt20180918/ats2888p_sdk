/*
 * Copyright (c) 2018 Actions (Zhuhai) Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/sys/printk.h>
#include <drivers/pwm_acts.h>

#define TEST_FOR_FIXED_MODE      1
//#define TEST_FOR_BREATH_MODE     1
//#define TEST_FOR_REPEAT_MODE     1
//#define TEST_FOR_PROGRAM_MODE  1
//#define TEST_FOR_PROGRAM_DUTY_BIT_MODE 1

#if defined CONFIG_SOC_FALCON
#define DEV_PWM_FIXED            pwm0
#define CHAN_PWM_FIXED           3
#define DEV_PWM_BREATH           pwm1
#define CHAN_PWM_BREATH          0
#define DEV_PWM_REPEAT           pwm0
#define CHAN_PWM_REPEAT          3
#define DEV_PWM_PROGRAM          pwm0
#define CHAN_PWM_PROGRAM         3

#elif (defined CONFIG_HAL_BOARD_EAGLE_FPGA) || (defined CONFIG_HAL_BOARD_EAGLE_FPGA_HOSC24M)
#define DEV_PWM_FIXED            pwm0
#define CHAN_PWM_FIXED           3
#define DEV_PWM_BREATH           pwm2
#define CHAN_PWM_BREATH          0
#define DEV_PWM_REPEAT           pwm0
#define CHAN_PWM_REPEAT          3
#define DEV_PWM_PROGRAM          pwm0
#define CHAN_PWM_PROGRAM         3

#elif (defined CONFIG_HAL_BOARD_ATS2888_DVB) || (defined CONFIG_HAL_BOARD_ATS2888_DVB_V2) || (defined CONFIG_HAL_BOARD_ATS2935_DVB)
#define DEV_PWM_FIXED            pwm3
#define CHAN_PWM_FIXED           0
#define DEV_PWM_BREATH           pwm2
#define CHAN_PWM_BREATH          0
#define DEV_PWM_REPEAT           pwm1
#define CHAN_PWM_REPEAT          0
#define DEV_PWM_PROGRAM          pwm1
#define CHAN_PWM_PROGRAM         0

#elif (defined CONFIG_HAL_BOARD_ATS2887_DVB)
#define DEV_PWM_FIXED            pwm0
#define CHAN_PWM_FIXED           1
#define DEV_PWM_BREATH           pwm1
#define CHAN_PWM_BREATH          0
#define DEV_PWM_REPEAT           pwm0
#define CHAN_PWM_REPEAT          1
#define DEV_PWM_PROGRAM          pwm0
#define CHAN_PWM_PROGRAM         1

#elif (defined CONFIG_HAL_TCC2700A_DVB_NOR)
#define DEV_PWM_FIXED            pwm0
#define CHAN_PWM_FIXED           1
#define DEV_PWM_BREATH           pwm2
#define CHAN_PWM_BREATH          0
#define DEV_PWM_REPEAT           pwm0
#define CHAN_PWM_REPEAT          1
#define DEV_PWM_PROGRAM          pwm0
#define CHAN_PWM_PROGRAM         1

#else
#define DEV_PWM_FIXED            pwm0
#define CHAN_PWM_FIXED           3
#define DEV_PWM_BREATH           pwm1
#define CHAN_PWM_BREATH          0
#define DEV_PWM_REPEAT           pwm0
#define CHAN_PWM_REPEAT          3
#define DEV_PWM_PROGRAM          pwm0
#define CHAN_PWM_PROGRAM         3
#endif

void pwm_fixed_mode(void)
{
	const struct device *pwm = NULL;
	pwm = DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_FIXED));

	printk("go to pwm fixed mode test\n");

	if (pwm == NULL) {
		return ;
	}

	/* pwm@0 chan3: gpio31 */
	while(1) {
		for (int i = 0; i < 200; i++) {
			pwm_set_cycles(pwm, CHAN_PWM_FIXED, 199, i, 1);
			k_sleep(K_MSEC(5));
		}
		k_sleep(K_MSEC(250));
		pwm_stop(pwm, CHAN_PWM_FIXED);
		k_sleep(K_MSEC(1000));
		for (int j = 199; j >= 0; j--) {
			pwm_set_cycles(pwm, CHAN_PWM_FIXED, 199, j, 1);
			k_sleep(K_MSEC(5));
		}
		k_sleep(K_MSEC(500));
	}
}

void pwm_breath_mode(void)
{
	const struct device *pwm = NULL;
	pwm_breath_ctrl_t ctrl;

	printk("go to pwm breath mode test\n");

	/* pwm@1 chan0: gpio17 */
	pwm = DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_BREATH));
	if (pwm == NULL){
		return;
	}

	ctrl.pwm_count_max = 255;

	ctrl.stage_high_wait = 200;
	ctrl.stage_low_wait = 200;

	ctrl.stage_a_step = 10;
	ctrl.stage_b_step = 10;
	ctrl.stage_c_step = 10;
	ctrl.stage_d_step = 10;
	ctrl.stage_e_step = 10;
	ctrl.stage_f_step = 10;

	ctrl.stage_a_repeat = 10;
	ctrl.stage_b_repeat = 20;
	ctrl.stage_c_repeat = 10;
	ctrl.stage_d_repeat = 10;
	ctrl.stage_e_repeat = 20;
	ctrl.stage_f_repeat = 10;

	ctrl.stage_a_pwm = 0;
	ctrl.stage_b_pwm = 80;
	ctrl.stage_c_pwm = 160;
	ctrl.stage_d_pwm = 255;
	ctrl.stage_e_pwm = 160;
	ctrl.stage_f_pwm = 80;
	ctrl.start_pwm   = 0;
	ctrl.start_dir   = 0;
	ctrl.multi_ch_en = 0;

	ctrl.breath_en = 1;
	pwm_set_breath_mode(pwm, CHAN_PWM_BREATH, &ctrl);
	k_sleep(K_MSEC(7000));

	/* close breath mode */
	ctrl.breath_en = 0;
	pwm_set_breath_mode(pwm, CHAN_PWM_BREATH, &ctrl);
}

enum{
	REPEAT_TEST_ONE_WAVE = 0,
	REPEAT_TEST_MULTI_WAVE,
	REPEAT_TEST_CONTINUOUS_WAVE,
	REPEAT_TEST_OVERLAY_WAVE,
	REPEAT_TEST_NUM,
};

static int repeat_test_step;

#define REPEAT_MAX_CYCLE  16
static pwm_repeat_ctrl_t     repeat_ctrl;
static pwm_repeat_cb_data_t  repeat_cb_data;

int pwm_repeat_cb(void *cb_data, u8_t reason)
{
	static u8_t repeat_cycle = 0;
	pwm_repeat_cb_data_t *repeat_date = (pwm_repeat_cb_data_t *)cb_data;

	if ((repeat_test_step == REPEAT_TEST_ONE_WAVE) || (repeat_test_step == REPEAT_TEST_OVERLAY_WAVE)) {
		repeat_date->reload_flag = 0;
	} else if (repeat_test_step == REPEAT_TEST_MULTI_WAVE) {
		if (repeat_cycle++ < REPEAT_MAX_CYCLE) {
			repeat_date->ctrl.period_cycles = 32000;
			if (repeat_cycle < 9)
				repeat_date->ctrl.pulse_cycles.single_pulse_cycles = 4000*repeat_cycle;
			else
				repeat_date->ctrl.pulse_cycles.single_pulse_cycles = 32000 - 4000*(repeat_cycle - 8);
			repeat_date->ctrl.repeat = 2;
			repeat_date->ctrl.polarity = 1;
			repeat_date->reload_flag = 1;
		} else {
			repeat_date->reload_flag = 0;
			repeat_cycle = 0;
		}
	} else if (repeat_test_step == REPEAT_TEST_CONTINUOUS_WAVE) {
		repeat_date->ctrl.period_cycles = 32000;
		repeat_date->ctrl.pulse_cycles.single_pulse_cycles = 16000;
		repeat_date->ctrl.repeat = 2;
		repeat_date->reload_flag = 1;
	}

	return 0;
}

static void pwm_repeat_output_wave(const struct device *dev, u32_t channel, pwm_repeat_ctrl_t *ctrl)
{
	ctrl->period_cycles = 32000;
	ctrl->pulse_cycles.single_pulse_cycles = 16000;
	ctrl->repeat = 5;
	ctrl->polarity = 1;
	ctrl->repeat_callback = pwm_repeat_cb;
	ctrl->cb_data = &repeat_cb_data;
	ctrl->multi_ch_en = 0;

	pwm_set_repeat_mode(dev, channel, ctrl);
}

void pwm_repeat_one_wave(const struct device *dev, u32_t channel, pwm_repeat_ctrl_t *ctrl)
{
	repeat_test_step = REPEAT_TEST_ONE_WAVE;

	pwm_repeat_output_wave(dev, channel, ctrl);

	k_sleep(K_MSEC(1000));
}

void pwm_repeat_multi_wave(const struct device *dev, u32_t channel, pwm_repeat_ctrl_t *ctrl)
{
	repeat_test_step = REPEAT_TEST_MULTI_WAVE;

	pwm_repeat_output_wave(dev, channel, ctrl);

	k_sleep(K_MSEC(3000));
}

void pwm_repeat_continous_wave(const struct device *dev, u32_t channel, pwm_repeat_ctrl_t *ctrl)
{
	repeat_test_step = REPEAT_TEST_CONTINUOUS_WAVE;

	pwm_repeat_output_wave(dev, channel, ctrl);

	k_sleep(K_MSEC(3000));
}

void pwm_repeat_overlay_wave(const struct device *dev, u32_t channel, pwm_repeat_ctrl_t *ctrl)
{
	repeat_test_step = REPEAT_TEST_OVERLAY_WAVE;

	ctrl->pulse_cycles.single_pulse_cycles = 4000;
	ctrl->repeat = 50;
	pwm_set_repeat_mode(dev, channel, ctrl);
	k_sleep(K_MSEC(500));

	ctrl->pulse_cycles.single_pulse_cycles = 8000;
	ctrl->repeat = 10;
	pwm_set_repeat_mode(dev, channel, ctrl);
	k_sleep(K_MSEC(100));

	ctrl->pulse_cycles.single_pulse_cycles = 16000;
	ctrl->repeat = 5;
	pwm_set_repeat_mode(dev, channel, ctrl);

	k_sleep(K_MSEC(1000));
}

void pwm_repeat_mode(void)
{
	const struct device *pwm = NULL;

	printk("go to pwm repeat mode test\n");

	/* get the pwm device */
	pwm = DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_REPEAT));
	if (pwm == NULL){
		return ;
	}

	pwm_repeat_one_wave(pwm, CHAN_PWM_REPEAT, &repeat_ctrl);
	pwm_repeat_multi_wave(pwm, CHAN_PWM_REPEAT, &repeat_ctrl);
	pwm_repeat_continous_wave(pwm, CHAN_PWM_REPEAT, &repeat_ctrl);
	pwm_repeat_overlay_wave(pwm, CHAN_PWM_REPEAT, &repeat_ctrl);
}

#define PROG_MAX_CNT 2
#define RAM_LEN 17
static u16_t pwm_ram_buf[RAM_LEN] = {0, 4000, 8000, 12000, 16000, 20000, 24000, 28000, 32000, 28000, 24000, 20000, 16000, 12000, 8000, 4000, 0};
u16_t configed_cycle = 32000;
u16_t configed_repeat = 2;
static u16_t program_max_cnt = 0;
static pwm_program_ctrl_t program_ctrl;

int pwm_program_cb(void *cb_data, u8_t reason)
{
	if (++program_max_cnt >= PROG_MAX_CNT){
		return 0;
	}

	/* fill the next dma buf data, used repeat cnt as test */
	for (u8_t i = 0; i < RAM_LEN; i++){
		pwm_ram_buf[i] /=2;
	}

	/* update the next dma buf */
	pwm_set_program_mode(DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_PROGRAM)), CHAN_PWM_PROGRAM, &program_ctrl);

	return 0;
}

void pwm_program_mode(void)
{
	int ret;
	const struct device *pwm = NULL;

	printk("go to pwm program mode test\n");

	/* pwm@0 chan3: gpio31 */
	pwm = DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_PROGRAM));
	if (pwm == NULL){
		return ;
	}

	program_max_cnt = 0;

	/* register callback */
	program_ctrl.ram_buf = pwm_ram_buf;
	program_ctrl.ram_buf_len = 2 * RAM_LEN; /* unit: byte */
	program_ctrl.program_callback = pwm_program_cb;
	program_ctrl.multi_ch_en = 0; /* disable other chans in this group, if want to enable other chan, set corresponding bit */
	program_ctrl.use_cntmax_reg_subst_ram = configed_cycle;
	program_ctrl.use_repeat_reg_subst_ram = configed_repeat;

	ret = pwm_set_program_mode(pwm, CHAN_PWM_PROGRAM, &program_ctrl);
	if(ret < 0){
		return ;
	}
}

static u32_t DMA_table_3[20*4];
static u32_t DMA_table_4[20*4];
static u32_t *DMA_table3;
static u32_t *DMA_table4;
#define DEF_CNT_MAX 48
static pwm_program_ctrl_t program_duty_bit_ctrl;
struct k_work_delayable program_work;

void program_duty_bit_work_handle(struct k_work *work)
{
	/* update the next dma buf */
	pwm_set_program_mode(DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_PROGRAM)), CHAN_PWM_PROGRAM, &program_duty_bit_ctrl);
}

int pwm_program_duty_bit_cb(void *cb_data, u8_t reason)
{
	static uint32_t cnt = 0; 

	if (cnt++ % 2) {
		program_duty_bit_ctrl.ram_buf = &DMA_table_4[0];
	} else {
		program_duty_bit_ctrl.ram_buf = &DMA_table_3[0];
	}

	printk("pwm_program_cb\n");

	k_work_reschedule(&program_work, K_MSEC(300));

	return 0;
}

void pwm_program_duty_bit_mode(void)
{
	int ret;
	const struct device *pwm = NULL;
    unsigned int i;

	printk("go to pwm program duty bit mode test\n");

	DMA_table3 = &DMA_table_3[0];
	DMA_table4 = &DMA_table_4[0];

    for(i=0;i<18;i++)
    {
	    DMA_table3[4*i+0]=0x000100;
	    DMA_table3[4*i+1]=0x000100;
	    DMA_table3[4*i+2]=0x000100;
	    DMA_table3[4*i+3]=0x000100;
    }

    for(i=0;i<18;i++)
    {
	    DMA_table4[4*i+0]=0x0;
	    DMA_table4[4*i+1]=0x0;
	    DMA_table4[4*i+2]=0x0;
	    DMA_table4[4*i+3]=0x0;		
    }

	k_work_init_delayable(&program_work, program_duty_bit_work_handle);

	pwm = DEVICE_DT_GET(DT_NODELABEL(DEV_PWM_PROGRAM));
	if (pwm == NULL){
		return ;
	}

	/* register callback */
	program_duty_bit_ctrl.ram_buf = &DMA_table_3[0];
	program_duty_bit_ctrl.ram_buf_len = 4 * 20*4; /* unit: byte */
	program_duty_bit_ctrl.program_callback = pwm_program_duty_bit_cb;
	program_duty_bit_ctrl.multi_ch_en = 0xf; /* bit0~bit3(chan0~3) enabled */
	program_duty_bit_ctrl.use_cntmax_reg_subst_ram = DEF_CNT_MAX;
	program_duty_bit_ctrl.use_repeat_reg_subst_ram = 1;
	program_duty_bit_ctrl.duty_bit_mode = true;
	program_duty_bit_ctrl.bitwidth = 24;
	program_duty_bit_ctrl.duty_case0 = DEF_CNT_MAX / 3;
	program_duty_bit_ctrl.duty_case1 = DEF_CNT_MAX * 2 / 3;

	ret = pwm_set_program_mode(pwm, CHAN_PWM_PROGRAM, &program_duty_bit_ctrl);
	if(ret < 0){
		return ;
	}
}

int main(void)
{
#if	defined (TEST_FOR_FIXED_MODE)
	pwm_fixed_mode();
#elif defined (TEST_FOR_BREATH_MODE)
	pwm_breath_mode();
#elif defined (TEST_FOR_REPEAT_MODE)
	pwm_repeat_mode();
#elif defined (TEST_FOR_PROGRAM_MODE)
	pwm_program_mode();
#elif defined (TEST_FOR_PROGRAM_DUTY_BIT_MODE)
	pwm_program_duty_bit_mode();
#endif
	while(1) {
		k_sleep(K_MSEC(100));
	};
}
