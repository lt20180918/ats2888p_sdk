/*
 * Copyright (c) 2021  Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __CW6305_H__
#define __CW6305_H__

/***************************************************************
*	enum & struct, value from cw6305 datasheet
****************************************************************
**/
enum CFG_TYPE_CHARGE_CURRENT
{
    CHARGE_CURRENT_10_MA  = 0x00,  // 10 mA
    CHARGE_CURRENT_20_MA  = 0x08,  // 20 mA
    CHARGE_CURRENT_30_MA  = 0x0c,  // 30 mA
    CHARGE_CURRENT_40_MA  = 0x10,  // 40 mA
    CHARGE_CURRENT_50_MA  = 0x12,  // 50 mA
    CHARGE_CURRENT_60_MA  = 0x14,  // 60 mA
    CHARGE_CURRENT_70_MA  = 0x16,  // 70 mA
    CHARGE_CURRENT_80_MA  = 0x18,  // 80 mA
    CHARGE_CURRENT_90_MA  = 0x19,  // 90 mA
    CHARGE_CURRENT_100_MA = 0x1a,  // 100 mA
    CHARGE_CURRENT_110_MA = 0x1b,  // 110 mA
    CHARGE_CURRENT_120_MA = 0x1c,  // 120 mA
    CHARGE_CURRENT_130_MA = 0x1d,  // 130 mA
    CHARGE_CURRENT_140_MA = 0x1e,  // 140 mA
    CHARGE_CURRENT_150_MA = 0x1f,  // 150 mA
    CHARGE_CURRENT_160_MA = 0x20,  // 160 mA
    CHARGE_CURRENT_170_MA = 0x21,  // 170 mA
    CHARGE_CURRENT_180_MA = 0x22,  // 180 mA
    CHARGE_CURRENT_190_MA = 0x23,  // 190 mA
    CHARGE_CURRENT_200_MA = 0x24,  // 200 mA
    CHARGE_CURRENT_210_MA = 0x25,  // 210 mA
    CHARGE_CURRENT_220_MA = 0x26,  // 220 mA
    CHARGE_CURRENT_230_MA = 0x27,  // 230 mA
    CHARGE_CURRENT_240_MA = 0x28,  // 240 mA
    CHARGE_CURRENT_250_MA = 0x29,  // 250 mA
    CHARGE_CURRENT_260_MA = 0x2a,  // 260 mA
    CHARGE_CURRENT_270_MA = 0x2b,  // 270 mA
    CHARGE_CURRENT_280_MA = 0x2c,  // 280 mA
    CHARGE_CURRENT_290_MA = 0x2d,  // 290 mA
    CHARGE_CURRENT_300_MA = 0x2e,  // 300 mA
    CHARGE_CURRENT_310_MA = 0x2f,  // 310 mA
    CHARGE_CURRENT_320_MA = 0x30,  // 320 mA
    CHARGE_CURRENT_330_MA = 0x31,  // 330 mA
    CHARGE_CURRENT_340_MA = 0x32,  // 340 mA
    CHARGE_CURRENT_350_MA = 0x33,  // 350 mA
    CHARGE_CURRENT_360_MA = 0x34,  // 360 mA
    CHARGE_CURRENT_370_MA = 0x35,  // 370 mA
    CHARGE_CURRENT_380_MA = 0x36,  // 380 mA
    CHARGE_CURRENT_390_MA = 0x37,  // 390 mA
    CHARGE_CURRENT_400_MA = 0x38,  // 400 mA
    CHARGE_CURRENT_410_MA = 0x39,  // 410 mA
    CHARGE_CURRENT_420_MA = 0x3a,  // 420 mA
    CHARGE_CURRENT_430_MA = 0x3b,  // 430 mA
    CHARGE_CURRENT_440_MA = 0x3c,  // 440 mA
    CHARGE_CURRENT_450_MA = 0x3d,  // 450 mA
};

static const struct {
    uint8_t   level;
    uint16_t  ma;
} current_table[] = {
    { CHARGE_CURRENT_10_MA,  10  },
    { CHARGE_CURRENT_20_MA,  20  },
    { CHARGE_CURRENT_30_MA,  30  },
    { CHARGE_CURRENT_40_MA,  40  },
    { CHARGE_CURRENT_50_MA,  50  },
	{ CHARGE_CURRENT_60_MA,  60  },
    { CHARGE_CURRENT_70_MA,  70  },
    { CHARGE_CURRENT_80_MA,  80  },
    { CHARGE_CURRENT_90_MA,  90  },
    { CHARGE_CURRENT_100_MA, 100 },
    { CHARGE_CURRENT_110_MA, 110 },
    { CHARGE_CURRENT_120_MA, 120 },
    { CHARGE_CURRENT_130_MA, 130 },
    { CHARGE_CURRENT_140_MA, 140 },
    { CHARGE_CURRENT_150_MA, 150 },
    { CHARGE_CURRENT_160_MA, 160 },
    { CHARGE_CURRENT_170_MA, 170 },
    { CHARGE_CURRENT_180_MA, 180 },
    { CHARGE_CURRENT_190_MA, 190 },
    { CHARGE_CURRENT_200_MA, 200 },
    { CHARGE_CURRENT_210_MA, 210 },
    { CHARGE_CURRENT_220_MA, 220 },
    { CHARGE_CURRENT_230_MA, 230 },
    { CHARGE_CURRENT_240_MA, 240 },
    { CHARGE_CURRENT_250_MA, 250 },
    { CHARGE_CURRENT_260_MA, 260 },
    { CHARGE_CURRENT_270_MA, 270 },
    { CHARGE_CURRENT_280_MA, 280 },
    { CHARGE_CURRENT_290_MA, 290 },
    { CHARGE_CURRENT_300_MA, 300 },
    { CHARGE_CURRENT_310_MA, 310 },
    { CHARGE_CURRENT_320_MA, 320 },
    { CHARGE_CURRENT_330_MA, 330 },
    { CHARGE_CURRENT_340_MA, 340 },
    { CHARGE_CURRENT_350_MA, 350 },
    { CHARGE_CURRENT_360_MA, 360 },
    { CHARGE_CURRENT_370_MA, 370 },
    { CHARGE_CURRENT_380_MA, 380 },
    { CHARGE_CURRENT_390_MA, 390 },
    { CHARGE_CURRENT_400_MA, 400 },
    { CHARGE_CURRENT_410_MA, 410 },
    { CHARGE_CURRENT_420_MA, 420 },
    { CHARGE_CURRENT_430_MA, 430 },
    { CHARGE_CURRENT_440_MA, 440 },
    { CHARGE_CURRENT_450_MA, 450 },
};

/* get the charger current in milliampere by specified level */
static inline uint8_t charge_get_cc_current_ma(int level)
{
    int  i;

    for (i = ARRAY_SIZE(current_table) - 1; i > 0; i--) {
        if (level >= current_table[i].ma) {
            break;
        }
    }

    //printk("set ma 0x%x to cw6305;\n", current_table[i].level);
    return current_table[i].level;
}

static inline int charge_get_cc_current_level(uint8_t ma)
{
    int  i;

    for (i = ARRAY_SIZE(current_table) - 1; i > 0; i--) {
        if (ma >= current_table[i].level) {
            break;
        }
    }

    //printk("set level %d from cw6305\n", current_table[i].ma);
    return current_table[i].ma;
}

#if 0
/* get the charger current level by specified milliampere */
static inline int charge_get_current_level(int ma)
{
    int  i;

    for (i = ARRAY_SIZE(charge_current_table) - 1; i > 0; i--) {
        if (ma >= charge_current_table[i].ma) {
            break;
        }
    }

    if (i < ARRAY_SIZE(charge_current_table) - 1) {
        int  diff1 = ma - charge_current_table[i].ma;
        int  diff2 = ma - charge_current_table[i+1].ma;

        if (abs(diff1) > abs(diff2)) {
            i = i+1;
        }
    }

    return charge_current_table[i].level;
}
#endif

enum CFG_TYPE_CHARGE_VOLTAGE
{
    CHARGE_VOLTAGE_4_20_V = 0x1c,    // 4.2v
    CHARGE_VOLTAGE_4_25_V = 0x20,    // 4.25v
    CHARGE_VOLTAGE_4_30_V = 0x24,    // 4.3v
    CHARGE_VOLTAGE_4_32_V = 0x26,    // 4.32v
    CHARGE_VOLTAGE_4_35_V = 0x28,    // 4.35v
    CHARGE_VOLTAGE_4_40_V = 0x2c,    // 4.4v
    CHARGE_VOLTAGE_4_45_V = 0x30,    // 4.4v
    CHARGE_VOLTAGE_4_60_V = 0x3c,    // 4.6v
};

enum CFG_TYPE_CHARGE_STOP_CURRENT
{
    CHARGE_STOP_CURRENT_2DOT5_PERCENT  = 0x00,  // 2.5% CC
    CHARGE_STOP_CURRENT_5_PERCENT      = 0x01,  // 5% CC
    CHARGE_STOP_CURRENT_7DOT5_PERCENT  = 0x02,  // 7.5% CC
    CHARGE_STOP_CURRENT_10_PERCENT     = 0x03,  // 10% CC
    CHARGE_STOP_CURRENT_12DOT5_PERCENT = 0x04,  // 12.5% CC
    CHARGE_STOP_CURRENT_15_PERCENT     = 0x05,  // 15% CC
    CHARGE_STOP_CURRENT_17DOT5_PERCENT = 0x06,  // 17.5% CC
    CHARGE_STOP_CURRENT_20_PERCENT     = 0x07,  // 20% CC
};

static const struct {
    uint8_t level;
    float percent;
} percent_table[] = {
    { CHARGE_STOP_CURRENT_2DOT5_PERCENT,    2.5  },
    { CHARGE_STOP_CURRENT_5_PERCENT,        5    },
    { CHARGE_STOP_CURRENT_7DOT5_PERCENT,    7.5  },
    { CHARGE_STOP_CURRENT_10_PERCENT,       10   },
    { CHARGE_STOP_CURRENT_12DOT5_PERCENT,   12.5 },
	{ CHARGE_STOP_CURRENT_15_PERCENT,       15   },
    { CHARGE_STOP_CURRENT_17DOT5_PERCENT,   17.5 },
    { CHARGE_STOP_CURRENT_20_PERCENT,       20   },
};

/* get the charger stop current in percent by specified level */
static inline float charge_get_stop_current_percent(int level)
{
    int  i;

    for (i = ARRAY_SIZE(percent_table) - 1; i > 0; i--) {
        if (level >= percent_table[i].level) {
            break;
        }
    }

    return percent_table[i].percent;
}

enum CFG_TYPE_PRECHARGE_STOP_VOLTAGE
{
    PRECHARGE_STOP_2_8_V = 0,        // 2.8v
    PRECHARGE_STOP_3_0_V = 1,        // 3.0v
};

enum CFG_TYPE_PRECHARGE_CURRENT
{
    PRECHARGE_CURRENT_2DOT5_PERCENT  = 0x00,  // 2.5% CC
    PRECHARGE_CURRENT_5_PERCENT      = 0x01,  // 5% CC

    PRECHARGE_CURRENT_7DOT5_PERCENT  = 0x02,  // 7.5% CC
    PRECHARGE_CURRENT_10_PERCENT     = 0x03,  // 10% CC
    PRECHARGE_CURRENT_12DOT5_PERCENT = 0x04,  // 12.5% CC
    PRECHARGE_CURRENT_15_PERCENT     = 0x05,  // 15% CC
    PRECHARGE_CURRENT_17DOT5_PERCENT = 0x06,  // 17.5% CC
    PRECHARGE_CURRENT_20_PERCENT     = 0x07,  // 20% CC
};

/* enumation for DC5V state  */
typedef enum
{
	DC5V_INVALID = 0xff,	/* invalid state */
	DC5V_OUT     = 0,		/* DC5V plug out */
	DC5V_IN      = 1,		/* DC5V plug in */
} dc5v_t;

//public functions
int ext_charger_init(void);
int ext_charger_enable(void);
int ext_charger_disable(void);
int ext_charger_get_config(const struct device *dev);
int ext_charger_get_state(void);
int ext_charger_get_errno(void);
int ext_charger_clear_irq_pending(uint8_t clr_bitmap);
int ext_charger_dump_info1(void);
int ext_charger_dump_info2(void);
int ext_charger_check_enable(void);
int ext_charger_set_cc_current(uint8_t val);
uint8_t ext_charger_get_cc_current(void);

#endif /* _CW6305_H__ */
