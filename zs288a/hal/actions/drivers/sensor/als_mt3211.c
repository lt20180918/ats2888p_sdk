/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ALS Sensor driver for Actions SoC
 */

/*****************************************************************************
* Included header files
*****************************************************************************/

#include <zephyr/logging/log.h>
#include "sensor_common.h"

LOG_MODULE_REGISTER(als_mt3211, LOG_LEVEL_INF);

#define DT_DRV_SENSOR   DT_NODELABEL(als_mt3211)
#define DRV_SENSOR_DEV  DEVICE_DT_GET(DT_DRV_SENSOR)
#define DRV_SENSOR_SPEC (DRV_SENSOR_DEV->config)

/*****************************************************************************
* Macro using #define
*****************************************************************************/

#define VENDOR_NAME "maxic"
#define DRIVER_VERSION "1.0.0"

#define MT321x_ADD           (0x5f)//(u8)(0x39)//(u8)(0x5f)

#define MT321X_USE_REVISE_FEATURE
#define RT_ALS_DATA_SCALED
#define MT321X_OTP_REVISE_FEATURE
#define MT321X_READ_BLOCK_NUM  24

#define MEDIAN_SIZE        5

#define ASTEP_US_PER_100                139
#define ASTEP_US(us)                    (uint16_t)(((uint32_t)us*100 + (ASTEP_US_PER_100 >> 1)) / ASTEP_US_PER_100)
#define UNIT_MS_TO_NS 1000000
#define TIME_PERIOD 110//轮询时间 单位 ms 默认 60
#define ALS_NR_TIME 50
#define SAMPLE_FREQ 500     //默认1000
#define ALS_SAMPLE_TIME  1000 //2MS 默认1000
#define I2C_FIFO_BUFFER_SIZE            (256)

#define MT321X_MOD_CHANNEL_CTRL_REG                      	0x40 	//	Modulator channel control
#define MT321X_ENABLE_REG                                	0x80 	//	 Enables device states
#define MT321X_MEAS_MODE0_REG                            	0x81 	//	Measurement mode settings 0
#define MT321X_MEAS_MODE1_REG                            	0x82 	//	Measurement mode settings 1
#define MT321X_SAMPLE_TIME0_REG                          	0x83 	//	sample time settings 0 [7:0]
#define MT321X_SAMPLE_TIME1_REG                          	0x84 	//	sample time settings 1 [10:8]
#define MT321X_ALS_NR_SAMPLES0_REG                       	0x85 	//	ALS measurement time settings 0 [7:0]
#define MT321X_ALS_NR_SAMPLES1_REG                       	0x86 	//	ALS measurement time settings 1 [10:8]
#define MT321X_FD_NR_SAMPLES0_REG                        	0x87 	//	Flicker number of samples 0 [7:0]
#define MT321X_FD_NR_SAMPLES1_REG                        	0x88 	//	Flicker number of samples 1 [10:8]
#define MT321X_WTIME_REG                                 	0x89 	//	Wait time
#define MT321X_AILT0_REG                                 	0x8A 	//	 ALS Interrupt Low Threshold [7:0]
#define MT321X_AILT1_REG                                 	0x8B 	//	 ALS Interrupt Low Threshold [15:8]
#define MT321X_AILT2_REG                                 	0x8C 	//	 ALS Interrupt Low Threshold [23:16]
#define MT321X_AIHT0_REG                                 	0x8D	//	 ALS Interrupt High Threshold [7:0]
#define MT321X_AIHT1_REG                                 	0x8E 	//	 ALS Interrupt High Threshold [15:8]
#define MT321X_AIHT2_REG                                 	0x8F 	//	 ALS Interrupt High Threshold [23:16]
#define MT321X_STATUS_REG                                	0x93 	//	Device Status information 1
#define MT321X_ALS_STATUS_REG                            	0x94	//	ALS Status information 1
#define MT321X_ALS_DATA0_L_REG                           	0x95	//	ALS data channel 0 low byte [7:0]
#define MT321X_ALS_DATA0_H_REG                           	0x96	//	ALS data channel 0 high byte [15:8]
#define MT321X_ALS_DATA1_L_REG                           	0x97	//	ALS data channel 1 low byte [7:0]
#define MT321X_ALS_DATA1_H_REG                           	0x98	//	ALS data channel 1 high byte [15:8]
#define MT321X_ALS_DATA2_L_REG                           	0x99	//	ALS data channel 2 low byte [7:0]
#define MT321X_ALS_DATA2_H_REG                           	0x9A	//	ALS data channel 2 high byte [15:8]
#define MT321X_STATUS2_REG                               	0x9D	//	Device Status information 2
#define MT321X_STATUS3_REG                               	0x9E	//	Device Status information 3
#define MT321X_STATUS4_REG                               	0x9F	//	Device Status information 4
#define MT321X_STATUS5_REG                               	0xA0	//	Device Status information 5
#define MT321X_CFG0_REG                                  	0xA1 	//	Configuration 0
#define MT321X_CFG1_REG                                  	0xA2 	//	Configuration 1
#define MT321X_CFG2_REG                                  	0xA3	//	Configuration 2
#define MT321X_CFG3_REG                                  	0xA4	//	Configuration 3
#define MT321X_CFG4_REG                                  	0xA5	//	Configuration 4
#define MT321X_CFG5_REG                                  	0xA6	//	Configuration 5
#define MT321X_CFG8_REG                                  	0xA9 	//	Configuration 8
#define MT321X_ADC_RST_TIME_L_REG                        	0xAB	//	Number of reset time for ADC.
#define MT321X_AGC_NR_SAMPLES_L_REG                      	0xAC 	//	Number of samples for measurement with AGC low[7:0]
#define MT321X_AGC_NR_SAMPLES_H3_REG                     	0xAD	//	Number of samples for measurement with AGC high[10:8]
#define MT321X_TRIGGER_MODE_REG                          	0xAE	//	Wait Time Mode
#define MT321X_CONTROL_REG                               	0xB1 	//	 Device control settings
#define MT321X_INTENAB_REG                               	0xBA 	//	Enable interrupts
#define MT321X_SIEN_REG                                  	0xBB 	//	Enable saturation interrupts
#define MT321X_MEAS_SEQR_FD_0_REG                        	0xCF	//	Flicker measurement with sequencer on modulator0
#define MT321X_MEAS_SEQR_ALS_FD_1_REG                    	0xD0	//	ALS measurement with sequencer on all modulators
#define MT321X_MEAS_SEQR_APERS_AND_VSYNC_WAIT_REG        	0xD1	//	Defines the measurement sequencer pattern
#define MT321X_MEAS_SEQR_RESIDUAL_1_AND_WAIT_REG         	0xD3	//	Residual measurement configuration with sequencer on modulator2 and wait time configuration for all sequencers
#define MT321X_MEAS_SEQR_STEP0_MOD_GAINX_L_REG           	0xD4 	//	Gain of modulator0 and modulator1 for sequencer step 0
#define MT321X_MEAS_SEQR_STEP0_MOD_GAINX_H_REG           	0xD5 	//	Gain of modulator2 for sequencer step 0
#define MT321X_MEAS_SEQR_STEP1_MOD_GAINX_L_REG           	0xD6 	//	Gain of modulator0 and modulator1 for sequencer step 1
#define MT321X_MEAS_SEQR_STEP1_MOD_GAINX_H_REG           	0xD7	//	Gain of modulator2 for sequencer step 1
#define MT321X_MEAS_SEQR_STEP2_MOD_GAINX_L_REG           	0xD8	//	Gain of modulator0 and modulator1 for sequencer step 2
#define MT321X_MEAS_SEQR_STEP2_MOD_GAINX_H_REG           	0xD9 	//	Gain of modulator2 for sequencer step 2
#define MT321X_MEAS_SEQR_STEP3_MOD_GAINX_L_REG           	0xDA	//	Gain of modulator0 and modulator1 for sequencer step 3
#define MT321X_MEAS_SEQR_STEP3_MOD_GAINX_H_REG           	0xDB	//	Gain of modulator2 for sequencer step 3
#define MT321X_MEAS_SEQR_STEP0_MOD_PHDX_SMUX_L_REG       	0xDC	//	Photodiode 0-3 to modulator mapping through multiplexer for sequencer step 0
#define MT321X_MEAS_SEQR_STEP0_MOD_PHDX_SMUX_H_REG       	0xDD	//	Photodiode 4-5 to modulator mapping through multiplexer for sequencer step 0
#define MT321X_MEAS_SEQR_STEP1_MOD_PHDX_SMUX_L_REG       	0xDE	//	Photodiode 0-3 to modulator mapping through multiplexer for sequencer step 1
#define MT321X_MEAS_SEQR_STEP1_MOD_PHDX_SMUX_H_REG       	0xDF	//	Photodiode 4-5 to modulator mapping through multiplexer for sequencer step 1
#define MT321X_MEAS_SEQR_STEP2_MOD_PHDX_SMUX_L_REG       	0xE0	//	Photodiode 0-3 to modulator mapping through multiplexer for sequencer step 2
#define MT321X_MEAS_SEQR_STEP2_MOD_PHDX_SMUX_H_REG       	0xE1	//	Photodiode 4-5 to modulator mapping through multiplexer for sequencer step 2
#define MT321X_MEAS_SEQR_STEP3_MOD_PHDX_SMUX_L_REG       	0xE2	//	Photodiode 0-3 to modulator mapping through multiplexer for sequencer step 3
#define MT321X_MEAS_SEQR_STEP3_MOD_PHDX_SMUX_H_REG       	0xE3	//	Photodiode 4-5 to modulator mapping through multiplexer for sequencer step 3
#define MT321X_MOD_CALIB_CFG0_REG                        	0xE4 	//	Modulator calibration config0
#define MT321X_MOD_CALIB_CFG2_REG                        	0xE6 	//	Modulator calibration config2
#define MT321X_VSYNC_PERIOD_L_REG                        	0xF2	//	Measured VSYNC period
#define MT321X_VSYNC_PERIOD_H_REG                        	0xF3	//	Read and clear measured VSYNC period
#define MT321X_VSYNC_PERIOD_TARGET_L_REG                 	0xF4	//	Targeted VSYNC period
#define MT321X_VSYNC_PERIOD_TARGET_H7_REG                	0xF5	//	Alternative target VSYNC period
#define MT321X_VSYNC_CONTROL_REG                         	0xF6	//	Control of VSYNC period
#define MT321X_VSYNC_CFG_REG                             	0xF7	//	Configuration of VSYNC input
#define MT321X_VSYNC_GPIO_INT_REG                        	0xF8	//	Configuration of GPIO pin
#define MT321X_MOD_FIFO_DATA_CFG0_REG                    	0xF9	//	Configuration of FIFO access for modulator 0
#define MT321X_MOD_FIFO_DATA_CFG1_REG                    	0xFA	//	Configuration of FIFO access for modulator 1
#define MT321X_MOD_FIFO_DATA_CFG2_REG                    	0xFB	//	Configuration of FIFO access for modulator 2
#define MT321X_FIFO_THR_REG                              	0xFC	//	Configuration of FIFO threshold interrupt
#define MT321X_FIFO_STATUS0_REG                          	0xFD	//	FIFO status information 0
#define MT321X_FIFO_STATUS1_REG                          	0xFE 	//	FIFO status information 1
#define MT321X_FIFO_DATA_REG                             	0xFF	//	FIFO readout

//0x80 	reg definition
#define PON  		(0x01 << 0)
#define AEN  		(0x01 << 1)
#define FDEN    	(0x01 << 6)
#define INIT_BUSY   (0x01 << 7)

//0xB1 reg definition
#define SOFT_RESET        (0x01 << 3)
#define FIFO_RCLR	      (0x01 << 2)
#define FIFO_WCLR	      (0x01 << 1)
#define CLEAR_SAI_ACTIVE  (0x01 << 0)

//Addr: 0xBA INTENAB
#define MIEN   (0x01 << 7)
#define AIEN   (0x01 << 3)
#define FIEN   (0x01 << 2)
#define SIEN   (0x01 << 0)

//0xF8 reg definition
#define INT_INVERT         (0x01 << 6)
#define INT_IN_EN	       (0x01 << 5)
#define INT_IN	           (0x01 << 4)
#define VSYNC_GPIO_INVERT  (0x01 << 3)
#define VSYNC_GPIO_IN_EN   (0x01 << 2)
#define VSYNC_GPIO_OUT	   (0x01 << 1)
#define VSYNC_GPIO_IN      (0x01 << 0)

/* Default ALS/Color equation coefficients */
#define D_Factor                        	  143 //DGF
#define Lux_Coef_H_g                          566
#define Lux_Coef_H_ir                         -595
#define Lux_Coef_H_f                          116

#define Lux_Coef_L_g                          473
#define Lux_Coef_L_ir                          -2918
#define Lux_Coef_L_f                          290

//reg 0xD4~0xDB reg definition
#define GAIN_SHIFT                     0
#define GAIN_1X                        (0x00 << GAIN_SHIFT)
#define GAIN_2X                        (0x01 << GAIN_SHIFT)
#define GAIN_4X                        (0x02 << GAIN_SHIFT)
#define GAIN_8X                        (0x03 << GAIN_SHIFT)
#define GAIN_16X                       (0x04 << GAIN_SHIFT)
#define GAIN_32X                       (0x05 << GAIN_SHIFT)
#define GAIN_64X                       (0x06 << GAIN_SHIFT)
#define GAIN_128X                      (0x07 << GAIN_SHIFT)
#define GAIN_256X                      (0x08 << GAIN_SHIFT)
#define GAIN_512X                      (0x09 << GAIN_SHIFT)
#define GAIN_1024X                     (0x0A << GAIN_SHIFT)
#define GAIN_2048X                     (0x0B << GAIN_SHIFT)
#define GAIN_4096X                     (0x0C << GAIN_SHIFT)
#define GAIN_8192X                     (0x0D << GAIN_SHIFT)

/*****************************************************************************
* Private constant and macro definitions using #define
*****************************************************************************/

/* indicate use period poll mode or interrupt mode */
#define CONFIG_POLL_PERIOD_MS 200

/****************************************************************************
 * Private Types
 ****************************************************************************/

typedef struct mt321x_reg_setting
{
	uint8_t reg;
	uint8_t value;
} mt321x_reg_setting;

typedef struct mt321x_rgb_raw_info
{
	uint32_t clear_raw;
	uint32_t red_raw;
	uint32_t green_raw;
	uint32_t ir_raw;
	uint32_t flicker_raw;
	int calc_ir;
	int ir_rate;
} mt321x_rgbc_raw_info;

typedef struct mt321x_rgb_info
{
	int dgf;
	int lux_coef_h_g;
	int lux_coef_h_ir;
	int lux_coef_h_f;
	int lux_coef_l_g;
	int lux_coef_l_ir;
	int lux_coef_l_f;

	int target_lux;
	int lux;
	int cct;
} mt321x_rgb_info;

typedef struct mt321x_flicker_info
{
	int freq;
	uint16_t samples;
} mt321x_flicker_info;

enum frame_rate_type
{
	FR_1_FPS = 1,
	FR_5_FPS = 5,
	FR_10_FPS = 10,
	FR_30_FPS = 30,
	FR_60_FPS = 60,
	FR_100_FPS = 100
};

enum event_type
{
	EVENT_DISABLE=0,
	EVENT_ENABLE=1,
	EVENT_RGB_SAMPLE=2,
};

typedef struct mt321x_otp_info
{
	uint16_t pd_f_para; //0
	uint16_t pd_c_para; //1
	uint16_t pd_ir_para;	//2
	uint16_t pd_g_para;	//3
	uint16_t pd_g_ir_para;	//4

	uint16_t mod0_1024x_para; // 8
	uint16_t mod1_1024x_para; // 9
	uint16_t mod2_1024x_para; // 10
	uint16_t mod0_4096x_para; // 11
	uint16_t mod1_4096x_para; // 12
	uint16_t mod2_4096x_para; // 13
	uint16_t ft_version;		  // 14
	uint16_t chip_version;		  // 15
	uint16_t mod0_autoz;
	uint16_t mod1_autoz;
	uint16_t mod2_autoz;
} mt321x_otp_info;

struct mt321x_chip
{
	unsigned int rgb_debounce_time;
	unsigned int rgb_debounce_on; /* indicates if the debounce is on */
	uint64_t rgb_debounce_end;
	uint8_t bus_id;
	uint8_t slave_addr;
	bool polling_mode_flicker;
	bool polling_mode_rgb;
	//struct i2c_regmap regmap;

	enum frame_rate_type frame_rate;

	bool polling_timer_started_rgb;
	bool flicker_dri;
	bool rgb_dri;
	bool irq_enabled;
	bool rgb_enabled;

	uint32_t fd_saturation_val;
	uint32_t rgb_saturation_val;

	uint16_t rgb_gain;
	uint16_t fd_gain;

	uint32_t sample_time_us;
	uint32_t rgb_time_us;

	int32_t history_values[MEDIAN_SIZE];
	int32_t history_ages[MEDIAN_SIZE];
//	int32_t ch_scale[MT321X_CALI_SIZE];

	/* Raw data of RGBC */
	mt321x_rgbc_raw_info rgbc_raw;

	/* Ambient light HW config details*/
	mt321x_rgb_info rgb_info;

	/* Flicker HW config details*/
	mt321x_flicker_info flicker_info;

	bool is_dri;
	bool first_rgb;

	bool use_default_lux_params;
	bool fd_gain_adjusted;

	int64_t start_ts;
	int64_t end_ts;
	uint16_t flicker_data0;
	uint16_t flicker_data1;
	uint32_t c_r_revise_coeff;
	uint32_t g_b_revise_coeff;
	uint16_t als_low_th;
	uint16_t als_high_th;
	uint8_t eint_num;
#ifdef MT321X_OTP_REVISE_FEATURE
	mt321x_otp_info otp_info;
#endif
};

struct sensor_mt3211_data {
	struct sensor_drv_common common;
	struct k_work init_work;
#if CONFIG_POLL_PERIOD_MS > 0
	struct k_work_delayable proc_work;
#else
	struct k_work proc_work;
#endif
};

/****************************************************************************
 * Private Function Prototypes
 ****************************************************************************/

int mt321x_do_initialization(void);
void mt321x_clear_fifo(void);
void mt321x_set_rgb_gain( uint16_t gain);

static void _sensor_mt3211_enable(const struct device *dev);

/*****************************************************************************
* Private variables
*****************************************************************************/

static struct mt321x_chip mt321x_dev;

/****************************************************************************
 * Private Functions
 ****************************************************************************/

/*****************************************************************************
* IO read/write
*****************************************************************************/

static inline int maxic_i2c_modify(uint8_t reg, uint8_t mask, uint8_t val)
{
	return sensor_i2c_reg8_update_byte_dt(DRV_SENSOR_SPEC, reg, mask, val);
}

/*****************************************************************************
* interrupt callback
*****************************************************************************/

static void _sensor_gpio_handler(const struct device *port, struct gpio_callback *cb, uint32_t pins)
{
#if CONFIG_POLL_PERIOD_MS <= 0
	struct sensor_mt3211_data * data = DRV_SENSOR_DEV->data;
	k_work_submit_to_queue(sensor_work_q_get(), &data->proc_work);
#endif
}

/*****************************************************************************
* init sequence functions
*****************************************************************************/

#ifdef MT321X_OTP_REVISE_FEATURE
static void mt321x_otp_decode_and_write_to_related_regs(void)
{
	uint8_t otp_data[16] = {0};
	uint8_t PD_F_MOD0 = 0, PD_G_MOD1 = 0, PD_IR_MOD2 = 0, PD_G_IR = 0;
	uint8_t MOD0_1024X_TRIM = 0, MOD1_1024X_TRIM = 0, MOD2_1024X_TRIM = 0;
	uint8_t MOD0_4096X_TRIM = 0, MOD1_4096X_TRIM = 0, MOD2_4096X_TRIM = 0;
	uint16_t pd_f_para = 0, pd_g_para = 0, pd_ir_para = 0;
	float pd_g_ir_para = 0;
	uint16_t mod0_1024x_para = 0, mod1_1024x_para = 0, mod2_1024x_para = 0, mod0_4096x_para = 0, mod1_4096x_para = 0, mod2_4096x_para = 0;
	uint8_t MOD0_AUTOZERO_LOW = 0, MOD0_AUTOZERO_HIGH = 0, MOD1_AUTOZERO_LOW = 0, MOD1_AUTOZERO_HIGH = 0, MOD2_AUTOZERO_LOW = 0, MOD2_AUTOZERO_HIGH = 0;
	uint8_t FT_VERSION = 0, CHIP_VERSION = 0;

	sensor_i2c_reg8_read_dt(DRV_SENSOR_SPEC, 0x00, &otp_data[0], 16);

	//AUTO ZERO SET
	MOD0_AUTOZERO_LOW = otp_data[14];
	MOD0_AUTOZERO_HIGH = (otp_data[9] & 0x03);

	MOD1_AUTOZERO_LOW = otp_data[15];
	MOD1_AUTOZERO_HIGH = ((otp_data[9] & 0x0c) >> 2);

	MOD2_AUTOZERO_LOW = otp_data[8];
	MOD2_AUTOZERO_HIGH = ((otp_data[9] & 0x30) >> 4);

	LOG_DBG("MOD0_AUTOZERO_LOW: 0x%X MOD0_AUTOZERO_HIGH: 0x%X\n", MOD0_AUTOZERO_LOW, MOD0_AUTOZERO_HIGH);
	LOG_DBG("MOD1_AUTOZERO_LOW: 0x%X MOD1_AUTOZERO_HIGH: 0x%X\n", MOD1_AUTOZERO_LOW, MOD1_AUTOZERO_HIGH);
	LOG_DBG("MOD1_AUTOZERO_LOW: 0x%X MOD2_AUTOZERO_HIGH: 0x%X\n", MOD2_AUTOZERO_LOW, MOD2_AUTOZERO_HIGH);

	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0x26, MOD0_AUTOZERO_LOW);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0x27, MOD0_AUTOZERO_HIGH);

	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0x28, MOD1_AUTOZERO_LOW);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0x29, MOD1_AUTOZERO_HIGH);

	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0x2a, MOD2_AUTOZERO_LOW);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0x2b, MOD2_AUTOZERO_HIGH);

	PD_F_MOD0 = ((otp_data[2] & 0xC0) >> 6) << 4 | ((otp_data[3] & 0xC0) >> 6) << 2 | ((otp_data[4] & 0xC0) >> 6) << 0;
	PD_G_MOD1 = (otp_data[5] & 0x3f);
	PD_IR_MOD2 = (otp_data[6] & 0x3f);
	PD_G_IR = (otp_data[7] & 0x3f);

	MOD0_1024X_TRIM = otp_data[10] & 0x1f;
	MOD1_1024X_TRIM = otp_data[11] & 0x1f;
	MOD2_1024X_TRIM = ((otp_data[10] >> 5) << 2) | ((otp_data[11] & 0x60) >> 5);

	MOD0_4096X_TRIM = otp_data[12] & 0x1f;
	MOD1_4096X_TRIM = otp_data[13] & 0x1f;
	MOD2_4096X_TRIM = ((otp_data[12] >> 5) << 2) | ((otp_data[13] & 0x60) >> 5);

	FT_VERSION = ((otp_data[9] & 0xc0) >> 6) | (((otp_data[11] & 0x80) >> 7) << 2);
	CHIP_VERSION = (otp_data[13] & 0x80) >> 7;

	LOG_DBG("OTP decode and write to related regs success\n");
	LOG_DBG("PD_F_MOD0: %d PD_G_MOD1: %d PD_IR_MOD2: %d PD_G_IR: %d\n", PD_F_MOD0, PD_G_MOD1, PD_IR_MOD2, PD_G_IR);
	LOG_DBG("MOD0_1024X_TRIM: %d MOD1_1024X_TRIM: %d MOD2_1024X_TRIM: %d\n", MOD0_1024X_TRIM, MOD1_1024X_TRIM, MOD2_1024X_TRIM);
	LOG_DBG("MOD0_4096X_TRIM: %d MOD1_4096X_TRIM: %d MOD2_4096X_TRIM: %d\n", MOD0_4096X_TRIM, MOD1_4096X_TRIM, MOD2_4096X_TRIM);
	LOG_DBG("FT_VERSION: %d CHIP_VERSION: %d\n", FT_VERSION, CHIP_VERSION);

	if (PD_F_MOD0 >= 32)
		pd_f_para = 1000 + (PD_F_MOD0 & 0x1f) * 20;
	else
		pd_f_para = 1000 - (PD_F_MOD0 & 0x1f) * 20;

	if (PD_G_MOD1 >= 32)
		pd_g_para = 1000 + (PD_G_MOD1 & 0x1f) * 20;
	else
		pd_g_para = 1000 - (PD_G_MOD1 & 0x1f) * 20;

	if (PD_IR_MOD2 >= 32)
		pd_ir_para = 1000 + (PD_IR_MOD2 & 0x1f) * 20;
	else
		pd_ir_para = 1000 - (PD_IR_MOD2 & 0x1f) * 20;

	pd_g_ir_para = ((PD_G_IR & 0x3f) * 1.25 + 10);

	mt321x_dev.otp_info.pd_f_para = pd_f_para;
	mt321x_dev.otp_info.pd_g_para = pd_g_para;
	mt321x_dev.otp_info.pd_ir_para = pd_ir_para;
	mt321x_dev.otp_info.pd_g_ir_para = pd_g_ir_para;

	LOG_DBG("pd_f_para: %d,pd_g_para: %d,pd_ir_para: %d,pd_g_ir_para: %d\r",
			   mt321x_dev.otp_info.pd_f_para, mt321x_dev.otp_info.pd_g_para, mt321x_dev.otp_info.pd_ir_para, mt321x_dev.otp_info.pd_g_ir_para);

	if (MOD0_1024X_TRIM >= 16)
		mod0_1024x_para = 1000 + (MOD0_1024X_TRIM & 0x0f) * 20;
	else
		mod0_1024x_para = 1000 - (MOD0_1024X_TRIM & 0x0f) * 20;

	if (MOD1_1024X_TRIM >= 16)
		mod1_1024x_para = 1000 + (MOD1_1024X_TRIM & 0x0f) * 20;
	else
		mod1_1024x_para = 1000 - (MOD1_1024X_TRIM & 0x0f) * 20;

	if (MOD2_1024X_TRIM >= 16)
		mod2_1024x_para = 1000 + (MOD2_1024X_TRIM & 0x0f) * 20;
	else
		mod2_1024x_para = 1000 - (MOD2_1024X_TRIM & 0x0f) * 20;

	if (MOD0_4096X_TRIM >= 16)
		mod0_4096x_para = 1000 + (MOD0_4096X_TRIM & 0x0f) * 20;
	else
		mod0_4096x_para = 1000 - (MOD0_4096X_TRIM & 0x0f) * 20;

	if (MOD1_4096X_TRIM >= 16)
		mod1_4096x_para = 1000 + (MOD1_4096X_TRIM & 0x0f) * 20;
	else
		mod1_4096x_para = 1000 - (MOD1_4096X_TRIM & 0x0f) * 20;

	if (MOD2_4096X_TRIM >= 16)
		mod2_4096x_para = 1000 + (MOD2_4096X_TRIM & 0x0f) * 20;
	else
		mod2_4096x_para = 1000 - (MOD2_4096X_TRIM & 0x0f) * 20;

	mt321x_dev.otp_info.mod0_1024x_para = mod0_1024x_para;
	mt321x_dev.otp_info.mod1_1024x_para = mod1_1024x_para;
	mt321x_dev.otp_info.mod2_1024x_para = mod2_1024x_para;
	mt321x_dev.otp_info.mod0_4096x_para = mod0_4096x_para;
	mt321x_dev.otp_info.mod1_4096x_para = mod1_4096x_para;
	mt321x_dev.otp_info.mod2_4096x_para = mod2_4096x_para;

	LOG_DBG("mod0_1024x_para: %d mod1_1024x_para: %d mod2_1024x_para: %d", mt321x_dev.otp_info.mod0_1024x_para, mt321x_dev.otp_info.mod1_1024x_para, mt321x_dev.otp_info.mod2_1024x_para);
	LOG_DBG("mod0_4096x_para: %d mod1_4096x_para: %d mod2_4096x_para: %d", mt321x_dev.otp_info.mod0_4096x_para, mt321x_dev.otp_info.mod1_4096x_para, mt321x_dev.otp_info.mod2_4096x_para);
	LOG_DBG("OTP decode and write to related regs success");
}
#endif

static int32_t mt321x_rgb_enable(int32_t on)
{
	int32_t ret = 0;
	uint8_t i = 0;

	if (on)
	{
		// reset device
		mt321x_do_initialization();

		if (mt321x_dev.rgb_enabled == false)
		{
			mt321x_dev.rgb_enabled = true;
			mt321x_dev.first_rgb = true;
			mt321x_dev.fd_gain_adjusted = false;
			mt321x_dev.flicker_data0 = 0;
			mt321x_dev.flicker_data1 = 0;
			mt321x_dev.c_r_revise_coeff = 0;
			mt321x_dev.g_b_revise_coeff = 0;
			mt321x_dev.polling_mode_rgb = (CONFIG_POLL_PERIOD_MS > 0) ? true : false;
			// clear fifo
			mt321x_clear_fifo();
			mt321x_set_rgb_gain(4); // set default gain to 4x

			for (i = 0; i < MEDIAN_SIZE; i++)
			{
				mt321x_dev.history_values[i] = 0;
				mt321x_dev.history_ages[i] = 0;
			}

			if (mt321x_dev.polling_mode_rgb == false)
			{
				// enalbe rgb interrupt, no use currently
				LOG_DBG("start sensor int mode!");
			}

			//maxic_i2c_modify(MT321X_ENABLE_REG, AEN | FDEN | PON, AEN | FDEN | PON);
			maxic_i2c_modify(MT321X_ENABLE_REG, AEN|PON, AEN|PON);//open als
			mt321x_dev.rgb_debounce_on = 1;
			//cal_end_time(mt321x_dev.rgb_debounce_time, &mt321x_dev.rgb_debounce_end);

			if ((mt321x_dev.polling_mode_rgb == true) && (mt321x_dev.polling_timer_started_rgb == false))
			{
				// receive ap side sample rate
//				delay = control->batch.delay;
//				mt321x_dbg("mt321x_rgb_enable delay = %d", delay);
//				LOG_ERR("start sensor polling timer!");
				mt321x_dev.polling_timer_started_rgb = true;
//				GENERAL_TIM_Init();//定时器初始化 200ms
//				// fixed time period
//				delay = TIME_PERIOD * UNIT_MS_TO_NS;
//				rt_timer_start(&mt321x_dev.mt321x_timer[RGB].timer, delay, false);
			}
			else if ((mt321x_dev.polling_mode_rgb == false) && (mt321x_dev.irq_enabled == false))
			{
				// register irq, no use currently
				mt321x_dev.irq_enabled = true;
				LOG_DBG("enable rgb irq!");
			}
		}
		else
		{
			LOG_ERR("Als has aready been started, mt321x_dev.als_enabled = %d!", mt321x_dev.rgb_enabled);
			ret = 1;
		}
	}
	else
	{
		if (mt321x_dev.rgb_enabled == true)
		{
			mt321x_dev.rgb_enabled = false;
			mt321x_dev.fd_gain_adjusted = false;

			maxic_i2c_modify(MT321X_ENABLE_REG, AEN|PON, PON);//close als

			if ((mt321x_dev.polling_mode_rgb == true) && (mt321x_dev.polling_timer_started_rgb == true))
			{
			//	rt_timer_stop(&mt321x_dev.mt321x_timer[RGB].timer);
				mt321x_dev.polling_timer_started_rgb = false;
				LOG_ERR("stop sensor rgb polling timer!");
			}
			else if (mt321x_dev.polling_mode_rgb == false)
			{
				// unregister irq, no use currently
				mt321x_dev.irq_enabled = false;
				LOG_ERR("disable sensor irq 99!");
			}

			// clear mt321x_rgbc_raw_info
			memset(&mt321x_dev.rgbc_raw, 0, sizeof(mt321x_dev.rgbc_raw));
		}
		else
		{
			LOG_ERR("Als has aready been stoped!");
			ret = -1;
		}
	}

	return ret;
}

int mt321x_enable(void)
{
	int ret = 0;

	ret = mt321x_rgb_enable(1);
	if (ret < 0)
		LOG_ERR("enable fail %d\n",ret);

	return ret;
}

int mt321x_disable(void)
{
	int ret = 0;

	ret = mt321x_rgb_enable(0);
	if (ret < 0)
		LOG_ERR("disable fail %d\n",  ret);

	return ret;
}

void mt321x_swap(int32_t *a, int32_t *b)
{
	int32_t temp = *a;
	*a = *b;
	*b = temp;
}

int32_t mt321x_median(int32_t *data, int32_t len)
{
	if (len & 1)
	{
		return data[len >> 1];
	}
	else
	{
		return (data[len >> 1] + data[(len >> 1) - 1] + 1) / 2;
	}
}

int32_t mt321x_get_insertion_index(int32_t *ages, int32_t len)
{
	int32_t i;
	for (i = 0; i < len; i++)
	{
		if ((0 == ages[i]) || (len + 1 == ages[i]))
		{
			return i;
		}
	}
	return 0;
}

void mt321x_insert_sort(uint16_t data[], uint16_t count)
{
	int16_t i, j;
	uint16_t temp;
	for (i = 1; i < count; i++)
	{
		temp = data[i];
		j = i - 1;

		while (data[j] > temp && j >= 0)
		{
			data[j + 1] = data[j];
			j--;
		}

		if (j != (i - 1))
		{
			data[j + 1] = temp;
		}
	}
}

bool mt321x_auto_gain_adjust(uint16_t cgr_max)
{
	bool again_adjusted = true;
	uint32_t saturation = mt321x_dev.rgb_saturation_val;
	uint32_t insufficience = 0;
	uint16_t again = mt321x_dev.rgb_gain;

	insufficience = saturation * 1 / 10;
	saturation = saturation * 8 / 10;

	// gain_list version 2: 1,4,16,64,256,1024,
	LOG_DBG("mt321x_auto_gain_adjust: ir_rate:%d, saturation:%d, insufficience:%d, again:%d, flicker:%d green:%d ir:%d cgr_max:%d",
			   mt321x_dev.rgbc_raw.ir_rate, saturation, insufficience, again,
			   mt321x_dev.rgbc_raw.flicker_raw, mt321x_dev.rgbc_raw.green_raw, mt321x_dev.rgbc_raw.ir_raw, cgr_max);

	if (again == 1024 && cgr_max < insufficience) // flicker_raw is more fixable than crgb, only used in mod0
	{
		mt321x_set_rgb_gain(4096);
		//mt321x_dev.start_ts = get_boot_time_ns();
	}
	else if ((again == 4096 && (cgr_max > saturation)) || (again == 256 && cgr_max < insufficience))
	{
		mt321x_set_rgb_gain(1024);

	}
	else if ((again == 1024 && (cgr_max > saturation)) || (again == 64 && cgr_max < insufficience))
	{
		mt321x_set_rgb_gain(256);

	}
	else if ((again == 256 && (cgr_max > saturation)) || (again == 16 && cgr_max < insufficience))
	{
		mt321x_set_rgb_gain(64);

	}
	else if ((again == 64 && (cgr_max > saturation)) || (again == 4 && cgr_max < insufficience))
	{
		mt321x_set_rgb_gain(16);

	}
	else if ((again == 16 && (cgr_max > saturation)) || (again == 1 && cgr_max < insufficience))
	{
		mt321x_set_rgb_gain(4);

	}
	else if (again == 4 && (cgr_max > saturation))
	{
		mt321x_set_rgb_gain(1);

	}
	else
	{
		again_adjusted = false;
	}

	return again_adjusted;
}

#ifdef RT_ALS_DATA_SCALED
void set_mode_values(unsigned char reg_val, int mode_values[3])
{
	mode_values[0] = (reg_val & 0x01) ? 1 : 16;
	mode_values[1] = (reg_val & 0x02) ? 1 : 16;
	mode_values[2] = (reg_val & 0x04) ? 1 : 16;
}
#endif

int mt321x_get_lux_cct(void)
{
	uint16_t again = mt321x_dev.rgb_gain;
	uint32_t atime = mt321x_dev.rgb_time_us;

	int lux = 0;
	uint8_t reg_val[7] = {0};
	uint16_t als_data0_reg = 0;
	uint16_t als_data1_reg = 0;
	uint16_t als_data2_reg = 0;
	int32_t origin_ir_rate = 0;
	bool again_adjusted = false;
	uint16_t fgir_raw_data[4] = {0};
	uint16_t fgir_max = 0;

	int32_t final_ir = 0, final_flicker = 0, final_g = 0;

	LOG_DBG("MT321X get_lux_cct ATime:%d AGain:%d\n", atime, again);
	// Read out ALS raw data
	sensor_i2c_reg8_read_dt(DRV_SENSOR_SPEC, MT321X_ALS_STATUS_REG, &reg_val[0], 7);

	als_data0_reg = (uint16_t)((reg_val[2] << 8) | reg_val[1]);
	als_data1_reg = (uint16_t)((reg_val[4] << 8) | reg_val[3]);
	als_data2_reg = (uint16_t)((reg_val[6] << 8) | reg_val[5]);

	LOG_DBG("rgb status reg 0x94 = 0x%02x\n", reg_val[0]);

#ifdef RT_ALS_DATA_SCALED
	int mode_values[3];
	set_mode_values(reg_val[0], mode_values);
	als_data0_reg = als_data0_reg * mode_values[0];
	als_data1_reg = als_data1_reg * mode_values[1];
	als_data2_reg = als_data2_reg * mode_values[2];
#endif

	mt321x_dev.rgbc_raw.flicker_raw = als_data0_reg;
	mt321x_dev.rgbc_raw.green_raw = als_data1_reg;
	mt321x_dev.rgbc_raw.ir_raw = als_data2_reg;
	LOG_DBG("MT321X get_lux:step0:F:%d G:%d IR:%d\n", mt321x_dev.rgbc_raw.flicker_raw, mt321x_dev.rgbc_raw.green_raw, mt321x_dev.rgbc_raw.ir_raw);

	origin_ir_rate = (mt321x_dev.rgbc_raw.ir_raw* 1000 / mt321x_dev.rgbc_raw.green_raw) ;
	LOG_DBG("origin_calc_ir:%d\n", origin_ir_rate);

	mt321x_dev.rgbc_raw.ir_rate = origin_ir_rate;

	LOG_DBG("RAWDATA1: origin_ir_rate: %d, original flicker_raw:%d, green:%d, ir:%d",
			   mt321x_dev.rgbc_raw.ir_rate, mt321x_dev.rgbc_raw.flicker_raw, mt321x_dev.rgbc_raw.green_raw, mt321x_dev.rgbc_raw.ir_raw);

	if (mt321x_dev.rgbc_raw.flicker_raw == 0)
	{
		lux = 0;
		LOG_DBG("flicker_raw is 0, go to exit");
		goto sample_exit;
	}

	final_flicker = mt321x_dev.rgbc_raw.flicker_raw;
	final_ir = mt321x_dev.rgbc_raw.ir_raw;
	final_g = mt321x_dev.rgbc_raw.green_raw;

	LOG_DBG("RAWDATA2: raw data after revise: flicker:%d green:%d ir:%d", final_flicker, final_g, final_ir);

	fgir_raw_data[0] = mt321x_dev.rgbc_raw.flicker_raw;
	fgir_raw_data[1] = mt321x_dev.rgbc_raw.green_raw;
	fgir_raw_data[2] = mt321x_dev.rgbc_raw.ir_raw;

	mt321x_insert_sort(fgir_raw_data, 3);
	fgir_max = fgir_raw_data[2];
	LOG_DBG("mt321x_als_auto_gain_adjust: cgr MAX VALUE IS:%d,", fgir_raw_data[2]);

	if (mt321x_dev.first_rgb)
	{
		LOG_DBG("first rgb set proper gain version 2");
		mt321x_dev.first_rgb = false;
		// default sample time is 1ms, so saturation value is 720*50. 720*50*80% = 576 default gain is 8x
		if (fgir_max  <= 29)
		{
			mt321x_set_rgb_gain(4096);
			again_adjusted = true;
		}
		else if (fgir_max  <= 113)
		{
			mt321x_set_rgb_gain(1024);
			again_adjusted = true;
		}
		else if (fgir_max  <= 450)
		{
			mt321x_set_rgb_gain(256);
			again_adjusted = true;
		}
		else if (fgir_max  <= 1800)
		{
			mt321x_set_rgb_gain( 64);
			again_adjusted = true;
		}
		else if (fgir_max  <= 7200)
		{
			mt321x_set_rgb_gain(16);
			again_adjusted = true;
		}
		else if (fgir_max  <= 28800) // default fd gain is 4x
		{
			LOG_DBG("first rgb, no need to adjust gain");
		}
		else
		{
			mt321x_set_rgb_gain(1);
			again_adjusted = true;
		}
	}
	else
	{
		again_adjusted = mt321x_auto_gain_adjust(fgir_max);
	}

	if (again_adjusted)
	{
		LOG_DBG("Gain adjusted,won't calculate lux, go to exit");
		goto sample_exit;
	}

#ifdef MT321X_OTP_REVISE_FEATURE


	final_flicker = final_flicker * mt321x_dev.otp_info.pd_f_para / 1000;
	final_ir = final_ir * mt321x_dev.otp_info.pd_ir_para / 1000;
	final_g = final_g * mt321x_dev.otp_info.pd_g_para / 1000;

	LOG_DBG("pd_f_para: %d,pd_ir_para: %d,pd_g_para: %d,final_flicker:%d,final_ir:%d,final_g:%d\n",
		mt321x_dev.otp_info.pd_f_para, mt321x_dev.otp_info.pd_ir_para, mt321x_dev.otp_info.pd_g_para,final_flicker,final_ir,final_g);

	// 1x 4x 16x 64x 256x 1024x 4096x

	if (again == 1024)
	{
		final_flicker = final_flicker* mt321x_dev.otp_info.mod0_1024x_para / 1000;
		final_ir = final_ir * mt321x_dev.otp_info.mod2_1024x_para / 1000;
		final_g = final_g * mt321x_dev.otp_info.mod1_1024x_para / 1000;

		LOG_DBG("use 1024x Gain para: mod0_1024x_para: %d,mod1_1024x_para: %d mod2_1024x_para:%d\n",
			mt321x_dev.otp_info.mod0_1024x_para, mt321x_dev.otp_info.mod1_1024x_para, mt321x_dev.otp_info.mod2_1024x_para);
	}
	else if (again == 4096)
	{
		final_flicker = final_flicker* mt321x_dev.otp_info.mod0_4096x_para / 1000;
		final_ir = final_ir * mt321x_dev.otp_info.mod2_4096x_para / 1000;
		final_g = final_g * mt321x_dev.otp_info.mod1_4096x_para / 1000;

		LOG_DBG("use 1024x Gain para: mod0_4096x_para: %d,mod1_4096x_para: %d mod2_4096x_para:%d\n",
			mt321x_dev.otp_info.mod0_4096x_para, mt321x_dev.otp_info.mod1_4096x_para, mt321x_dev.otp_info.mod2_4096x_para);
	}

	final_g = final_g - final_ir * mt321x_dev.otp_info.pd_g_ir_para/1000;
#endif /* MT321X_OTP_REVISE_FEATURE */

	LOG_DBG("RAWDATA3: raw data after pd and Gain trim :ir_rate:%d, ir:%d, green:%d, flicker:%d",
		mt321x_dev.rgbc_raw.ir_rate, final_ir, final_g, final_flicker);

	if (mt321x_dev.rgbc_raw.ir_rate < 200) // 90/1000
	{
		lux = final_g * mt321x_dev.rgb_info.lux_coef_l_g + final_ir * mt321x_dev.rgb_info.lux_coef_l_ir +
			  final_flicker * mt321x_dev.rgb_info.lux_coef_l_f ;
	}
	else
	{
		lux = final_g * mt321x_dev.rgb_info.lux_coef_h_g + final_ir * mt321x_dev.rgb_info.lux_coef_h_ir +
			  final_flicker * mt321x_dev.rgb_info.lux_coef_h_f ;
	}

	LOG_DBG("MT321X get_lux_cct:lux:%d, atime:%d, again:%d\n", lux, atime, again);

	if (lux < 0)
	{
		lux = 0;
	}

	atime /= 1000;
	if (lux > (int)(again * atime))
	{
		lux /= (atime * again);
		lux *= mt321x_dev.rgb_info.dgf;
	}
	else
	{
		lux *= mt321x_dev.rgb_info.dgf;
		lux /= (atime * again);
	}
	lux += 500;
	lux /= 1000;

	LOG_DBG("MT321X get_lux_cct: ir_rate*1000:%d,lux:%d,atime:%d,again:%d,f:%d,ir:%d,green:%d\n",
		mt321x_dev.rgbc_raw.ir_rate, lux, atime, again,final_flicker, final_ir, final_g);

	// Reserve one digit after the decimal point
	mt321x_dev.rgb_info.lux = lux;

	return 0;

sample_exit:
	return 1;
}

int mt321x_process_rgb_data(void)
{
	int ret = 0;
	uint8_t data_valid;
	LOG_DBG("########################mt321x_process_rgb_data ###################");

	if (mt321x_dev.polling_mode_rgb == false) // interrupt mode
	{
		ret |= sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_STATUS_REG, 0xff);//clear int
	}

	ret |= sensor_i2c_reg8_read_byte_dt(DRV_SENSOR_SPEC, MT321X_STATUS2_REG, &data_valid);//get status
	LOG_DBG("rgb status reg 0x93 = 0x%02x\n", data_valid);

	ret |= mt321x_get_lux_cct();
	if (!ret) {
		LOG_INF("MT321X lux:%d\n", mt321x_dev.rgb_info.lux);

		const struct device *dev = DRV_SENSOR_DEV;
		input_notify_t notify_cb = sensor_drv_get_notify_cb(dev);
		if (notify_cb) {
			struct input_value val;
			val.sensor.ival1 = mt321x_dev.rgb_info.lux;

			notify_cb((void *)dev, &val);
		}
	}

	return ret;
}

int mt321x_rgb_sample(void)
{
	int ret = -1;
//	struct sensor_super_single_data *dbuf = NULL;
	ret = mt321x_process_rgb_data();

	return ret;
}

void mt321x_receive_event(uint8_t event_type)
{
	switch (event_type)
	{
	case EVENT_DISABLE:
		mt321x_disable();
		break;
	case EVENT_ENABLE:
		mt321x_enable();
		break;
	case EVENT_RGB_SAMPLE:
		mt321x_rgb_sample();
		break;
	}
}

int mt321x_soft_reset(void)
{
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_MEAS_MODE0_REG,0x04);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_ENABLE_REG, PON);
	k_msleep(1);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_CONTROL_REG, SOFT_RESET);//0xb1 =08
	k_msleep(5); // wait 2ms

	LOG_DBG("do a power on reset, ingore i2c error print");
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_ENABLE_REG, PON);
	k_msleep(1);

	return 0;
}

int mt321x_detect()
{
	uint8_t part_id = 0, manu_id = 0;

	mt321x_soft_reset();

	// check chip id
	sensor_i2c_reg8_read_byte_dt(DRV_SENSOR_SPEC, MT321X_MEAS_SEQR_STEP0_MOD_PHDX_SMUX_L_REG, &part_id);
	sensor_i2c_reg8_read_byte_dt(DRV_SENSOR_SPEC, MT321X_MEAS_SEQR_STEP0_MOD_PHDX_SMUX_H_REG, &manu_id);

	LOG_INF("mt321x part_id = 0x%02x, manu_id = 0x%02x", part_id, manu_id);

	if ((part_id != 0x66) && (manu_id != 0x19)) {
		LOG_ERR("read mt321x chip id error!");
		return -1;
	} else {
		LOG_DBG("read mt321x chip id sucessfully!");
		return 0;
	}
}

#ifdef MT321X_DEBUG
static int32_t mt321x_dump_registers(struct mt321x_chip *mt321x_obj)
{
	uint8_t i, j, k;
	const int32_t NoPerLine = 16;
	char line_buf[100];
	int32_t line_len = 0;
	uint8_t reg_val = 0;

	uint16_t buf_len = 256;

	printk("------------------mt321x register dump start-------------------\n");

	line_len += sprintf(line_buf, "%s", "     ");

	for (i = 0; i < 0x10; i++)
	{
		line_len += sprintf(line_buf + line_len, "  %2x", i);
	}
	printk("%s \n", line_buf);

	for (i = 0; i < buf_len / NoPerLine; i++)
	{
		memset(line_buf, 0, sizeof(line_buf));
		line_len = 0;

		for (j = 0; j < NoPerLine; j++)
		{
			k = i * NoPerLine + j;
			sensor_i2c_reg8_read_byte_dt(k, &reg_val);

			if (k >= buf_len)
			{
				break;
			}
			line_len += sprintf(line_buf + line_len, "%02x, ", reg_val);
		}
		printk("[0x%02x] %s \n", i * NoPerLine, line_buf);
	}

	printk("------------------mt321x register dump end-------------------\n");

	return 0;
}
#endif

void mt321x_device_set_default(void)
{
	int i = 0;
	int setting_num=0;
	const mt321x_reg_setting default_setting[] = {
		// default setting
		// step1: default setting
		{0x20, 0x6c},
		{0x25, 0x51},
		{0xE6, 0x00},
		{0xAB, 0x03},
		{0xF9, 0x0f},
		{0xFA, 0x0f},
		{0xFB, 0x0f},

		// step2: modulator/step/pd mux control
		{0x40, 0x00},
		{0xCF, 0x01},
		{0xD0, 0x01},    //als step0  flicker step0_mod0
		{0xDC, 0xb5},
		{0xDD, 0x0a},
		{0xDE, 0x00},
		{0xDF, 0x00},
		{0xE0, 0x00},
		{0xE1, 0x00},
		{0xE2, 0x00},
		{0xE3, 0x00},

		// step3: ALS/Flicker sample_time/nr_samples/waittime
		{0x83, 0xcf},
		{0x84, 0x02},
		{0x85, 0x31},
		{0x86, 0x00},
		{0x87, 0x32},
		{0x88, 0x00},
		{0xD3, 0x00},
		{0xA9, 0xc0},
	};

	setting_num =(int)sizeof(default_setting)/sizeof(mt321x_reg_setting);
	for (i = 0; i < setting_num; i++)
	{
		sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, default_setting[i].reg, default_setting[i].value);
	}

	return;
}

void mt321x_set_rgb_flicker_sample_time(uint32_t sample_time_us)
{
	uint16_t sample_time_reg;
	sample_time_reg = ASTEP_US(sample_time_us) - 7; // adc reset time = 3

	if (sample_time_reg > 0x7ff)
	{
		sample_time_reg = 0x7ff;
	}

	mt321x_dev.fd_saturation_val = sample_time_reg + 4;
	mt321x_dev.sample_time_us = sample_time_us;

	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_SAMPLE_TIME0_REG, (uint8_t)(sample_time_reg & 0xff));
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_SAMPLE_TIME1_REG, (uint8_t)(sample_time_reg >> 8));
	LOG_DBG("rgb/flicker sample_time_reg = 0x%04x,sample time set to %d us", sample_time_reg, sample_time_us);
}

void mt321x_clear_fifo(void)
{
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_CONTROL_REG, FIFO_RCLR | FIFO_WCLR);
	k_msleep(1); // wait 1ms
	LOG_DBG("mt321x_clear_fifo");
}

void mt321x_set_rgb_gain( uint16_t gain)
{
	uint8_t mod0_1_gain = 0;
	uint8_t mod2_gain = 0;
	uint8_t cfg1 = 0;
	int i = 0;

	switch (gain)
	{
	case 1:
		cfg1 = GAIN_1X;
		break;
	case 2:
		cfg1 = GAIN_2X;
		break;
	case 4:
		cfg1 = GAIN_4X;
		break;
	case 8:
		cfg1 = GAIN_8X;
		break;
	case 16:
		cfg1 = GAIN_16X;
		break;
	case 32:
		cfg1 = GAIN_32X;
		break;
	case 64:
		cfg1 = GAIN_64X;
		break;
	case 128:
		cfg1 = GAIN_128X;
		break;
	case 256:
		cfg1 = GAIN_256X;
		break;
	case 512:
		cfg1 = GAIN_512X;
		break;
	case 1024:
		cfg1 = GAIN_1024X;
		break;
	case 2048:
		cfg1 = GAIN_2048X;
		break;
	case 4096:
		cfg1 = GAIN_4096X;
		break;
	case 8192:
		cfg1 = GAIN_8192X;
		break;
	default:
		LOG_WRN("gain level is not supported, set to 1x");
		break;
	}

	if (cfg1 == 0)
	{
		mod0_1_gain = cfg1 << 4 | cfg1;
		mod2_gain = cfg1;
	}
	else
	{
		mod0_1_gain = cfg1 << 4 | (cfg1 - 1);
		mod2_gain = cfg1;
	}

	for (i = 0xd4; i <= 0xdb; i += 2)
	{
		sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, i, mod0_1_gain);
		sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, i + 1, mod2_gain);
	}

	LOG_DBG("set gain to %dx", gain);

	mt321x_dev.rgb_gain = gain;
	mt321x_dev.fd_gain = gain;
}

void mt321x_set_rgb_nr_samples(uint16_t rgb_nr_samples)
{
	if (rgb_nr_samples > 0x7ff)
	{
		rgb_nr_samples = 0x7ff;
	}

	mt321x_dev.rgb_saturation_val = mt321x_dev.fd_saturation_val * rgb_nr_samples;

	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_ALS_NR_SAMPLES0_REG, (uint8_t)(rgb_nr_samples & 0xff));
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_ALS_NR_SAMPLES1_REG, (uint8_t)(rgb_nr_samples >> 8));
	LOG_DBG("rgb nr samples set to %d", rgb_nr_samples);
}

void mt321x_set_rgb_integration_time_us( uint32_t rgb_time_us)
{
	uint32_t rgb_nr_samples = 0;
	if (0 == mt321x_dev.sample_time_us)
	{
		LOG_WRN("sample time is not set, warning!!!");
		return;
	}

	rgb_nr_samples = rgb_time_us / mt321x_dev.sample_time_us;
	mt321x_set_rgb_nr_samples(rgb_nr_samples);

	LOG_DBG("set mt321x_set_rgb_integration_time to %d us", rgb_time_us);

	mt321x_dev.rgb_time_us = rgb_time_us;
}

void mt321x_set_low_high_threshold( uint16_t low_th, uint16_t high_th)
{
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_AILT0_REG, low_th & 0xff);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_AILT1_REG, (low_th >> 8) & 0xff);

	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_AIHT0_REG, high_th & 0xff);
	sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_AIHT1_REG, (high_th >> 8) & 0xff);

	mt321x_dev.als_low_th = low_th;
	mt321x_dev.als_high_th = high_th;

	LOG_DBG("set high threshold to %d, low threshold to %d", high_th, low_th);
}

int mt321x_do_initialization(void)
{
	// do a power on reset
	mt321x_soft_reset();

#ifdef MT321X_DEBUG
	LOG_INF("dump register values after POR");
	mt321x_dump_registers(mt321x_obj);
#endif

	mt321x_device_set_default();

	mt321x_set_rgb_flicker_sample_time(ALS_SAMPLE_TIME);			   // set default sample time to 1000us
	mt321x_set_rgb_integration_time_us(ALS_NR_TIME * ALS_SAMPLE_TIME); // set default als integration time 50ms

	// other parameter initial
	mt321x_dev.rgb_enabled = false;
	mt321x_dev.polling_timer_started_rgb = false;
	mt321x_dev.polling_mode_rgb = (CONFIG_POLL_PERIOD_MS > 0) ? true : false;
	mt321x_dev.irq_enabled = false;
	mt321x_dev.start_ts = 0;
	mt321x_dev.end_ts = 0;

	mt321x_dev.use_default_lux_params = true;
	mt321x_dev.first_rgb = true;

	if (mt321x_dev.use_default_lux_params == true)
	{
		mt321x_dev.rgb_info.dgf = D_Factor;
		mt321x_dev.rgb_info.lux_coef_h_f = Lux_Coef_H_f;
		mt321x_dev.rgb_info.lux_coef_h_g = Lux_Coef_H_g;
		mt321x_dev.rgb_info.lux_coef_h_ir = Lux_Coef_H_ir;

		mt321x_dev.rgb_info.lux_coef_l_f = Lux_Coef_L_f;
		mt321x_dev.rgb_info.lux_coef_l_g = Lux_Coef_L_g;
		mt321x_dev.rgb_info.lux_coef_l_ir = Lux_Coef_L_ir;
	}

	if (mt321x_dev.polling_mode_rgb == false) // interrupt mode
	{
		// enable AIEN
		sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, 0xBA,0x08);

		// mod0 high/low threshold setting
		mt321x_set_low_high_threshold(0, 0);

		// apers setting 0xA6[3:0]; default value is 0x00
		sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_CFG5_REG, 0x01);

		// apers pattern setting 0xD1[3:0], default value is 0x01
		//sensor_i2c_reg8_write_byte_dt(DRV_SENSOR_SPEC, MT321X_MEAS_SEQR_APERS_AND_VSYNC_WAIT_REG, 0x03);
	}

	return 0;
}

int mt321x_init(void)
{
	int ret = mt321x_detect();
	if (ret)
		return ret;

#ifdef MT321X_OTP_REVISE_FEATURE
	mt321x_otp_decode_and_write_to_related_regs();
#endif

	//mt321x_enable();

	/* init rgb & flicker parameter */
	mt321x_dev.frame_rate = FR_30_FPS;
	return 0;
}

static void _sensor_init_work_handler(struct k_work *work)
{
	sensor_set_power_dt(DRV_SENSOR_SPEC, true);

	if (mt321x_init()) {
		LOG_ERR("mt3211 init failed\n");
		return;
	}

	_sensor_mt3211_enable(DRV_SENSOR_DEV);
}

static void _sensor_proc_work_handler(struct k_work *work)
{
	mt321x_rgb_sample();

#if CONFIG_POLL_PERIOD_MS > 0
	if (sensor_drv_get_enable_cnt(DRV_SENSOR_DEV) > 0) {
		k_work_schedule_for_queue(sensor_work_q_get(), k_work_delayable_from_work(work), K_MSEC(200));
	}
#endif
}

/*****************************************************************************
* device API implemention
*****************************************************************************/

static void _sensor_mt3211_enable(const struct device *dev)
{
	if (sensor_drv_get_enable_cnt(dev) == 0) {
		mt321x_enable();

#if CONFIG_POLL_PERIOD_MS > 0
		struct sensor_mt3211_data *data = dev->data;
		k_work_schedule_for_queue(sensor_work_q_get(), &data->proc_work, K_MSEC(200));
#endif
	}

	sensor_drv_enable(dev);
}

void _sensor_mt3211_disable(const struct device *dev)
{
	sensor_drv_disable(dev);

	if (sensor_drv_get_enable_cnt(dev) == 0) {
#if CONFIG_POLL_PERIOD_MS > 0
		struct sensor_mt3211_data *data = dev->data;
		k_work_cancel_delayable(&data->proc_work);
#endif

		mt321x_disable();
	}
}

static int _sensor_mt3211_init(const struct device *dev)
{
	struct sensor_mt3211_data *data = dev->data;

	if (sensor_io_init_dt(dev->config, &data->common.int_gpio_cb, _sensor_gpio_handler))
		return -ENODEV;

#if CONFIG_POLL_PERIOD_MS > 0
	k_work_init_delayable(&data->proc_work, _sensor_proc_work_handler);
#else
	k_work_init(&data->proc_work, _sensor_proc_work_handler);
#endif

	k_work_init(&data->init_work, _sensor_init_work_handler);
	k_work_submit_to_queue(sensor_work_q_get(), &data->init_work);
	return 0;
}

#ifdef CONFIG_PM_DEVICE
static int _sensor_mt3211_pm_action(const struct device *dev, enum pm_device_action action)
{
	struct sensor_mt3211_data *data = dev->data;
	int ret = 0;

	switch (action) {
	case PM_DEVICE_ACTION_SUSPEND:
		if (sensor_drv_get_enable_cnt(dev) <= 1) {
			_sensor_mt3211_disable(dev);
			sensor_io_sleep_dt(dev->config);
		} else {
			ret = -1;
		}
		break;
	case PM_DEVICE_ACTION_RESUME:
		sensor_io_init_dt(dev->config, &data->common.int_gpio_cb, _sensor_gpio_handler);
		k_work_submit_to_queue(sensor_work_q_get(), &data->init_work);
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
		break;
	default:
		break;
	}

	return ret;
}
#endif /* CONFIG_PM_DEVICE */

static const struct input_dev_driver_api sensor_mt3211_api = {
	.enable = _sensor_mt3211_enable,
	.disable = _sensor_mt3211_disable,
	.register_notify = sensor_drv_register_notify,
	.unregister_notify = sensor_drv_unregister_notify,
};

static struct sensor_mt3211_data sensor_mt3211_data;
static struct sensor_dt_spec sensor_mt3211_config = SENSOR_DT_SPEC_GET(DT_DRV_SENSOR);

#if DT_NODE_HAS_STATUS(DT_DRV_SENSOR, okay)
PM_DEVICE_DT_DEFINE(DT_DRV_SENSOR, _sensor_mt3211_pm_action);
DEVICE_DT_DEFINE(DT_DRV_SENSOR, &_sensor_mt3211_init, PM_DEVICE_DT_GET(DT_DRV_SENSOR),
		&sensor_mt3211_data, &sensor_mt3211_config, POST_KERNEL, 60, &sensor_mt3211_api);
#endif
