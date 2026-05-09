/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions fuel_gauage implementation
 */

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <soc.h>
#include <soc_atp.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/adc.h>
#include <drivers/dev_acts.h>
#include <drivers/fuel_gauge.h>
#include <zephyr/drivers/pinctrl.h>

#include <zephyr/pm/device.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(battery, CONFIG_FUEL_GAUGE_LOG_LEVEL);

#define PMUADCNODE	DT_NODELABEL(pmuadc)
#define BATTERYNODE	DT_NODELABEL(battery)
#define PROP(prop)	DT_PROP_OR(BATTERYNODE, prop, 1)
#define BATTERY_MAX_CAPACITY_MAH                    (290)   //mAh
#define BAT_CAP     DT_PROP_OR(BATTERYNODE, bat_capacity_mah, BATTERY_MAX_CAPACITY_MAH)
#define BAT_LEVEL   DT_PROP(BATTERYNODE, bat_level_array)
#define BAT_CELLS   DT_PROP_OR(BATTERYNODE, bat_cells, 1)

#define BAT_INIT_VOLMV_DIFF_MAX                     (50)

#define CFG_MAX_BATTERY_LEVEL                       (11)
//0% ~ 100% 
//#define BATTERY_LEVEL_CFG                           {{3100, 3671, 3746, 3808, 3840, 3883, 3929, 3994, 4074, 4183, 4320}}

#define BATTERY_DRIVER_TIMER_MS                     (50)    //ms
#define BATTERY_VOLT_CHECK_SAMPLE_SEC               (3)     //s
#define BATTERY_ADC_SAMPLE_INTERVAL_MS              (100)   //ms
#define BUF_SIZE                                    (BATTERY_VOLT_CHECK_SAMPLE_SEC * 1000 / BATTERY_ADC_SAMPLE_INTERVAL_MS)

struct battery_driver_config {
    const struct device *adc_dev;
    uint8_t batadc_chan;
    uint16_t bat_cap;
    uint16_t bat_level[CFG_MAX_BATTERY_LEVEL];
};

struct battery_api_t {
    const struct fuel_gauge_driver_api fuel_gauge_api;
    const struct power_phy_driver_api bat_phy_api;
};

typedef struct {
    const struct device *dev;                      //extern charger device
    const struct device *adc_dev;                       //intern coulometer device
    uint16_t level[CFG_MAX_BATTERY_LEVEL];
    struct adc_sequence sequence;
    uint8_t adcval[2];
    struct adc_sequence vbat_sequence;
    uint8_t vbat_adcval[2];
    struct adc_sequence dc5v_sequence;
    uint8_t dc5v_adcval[2];
    uint16_t adc_sample[BUF_SIZE];
    uint16_t measure_timer_count;
    uint8_t sample_index;
    uint16_t real_volt;                                 //battery real voltage mv
    uint16_t init_volt;                                 //battery last saved voltage mv
    uint16_t measure_interval;                          //bat_mv measure interval
	//struct k_timer measure_timer;
    struct k_work_delayable measure_timer;
    struct k_work_delayable timer;
	power_phy_callback_t callback;
} battery_phy_t;
static battery_phy_t battery_phy;

uint32_t get_capacity_from_pstore()
{
    uint32_t bat_vol_saved = 0;
	uint32_t bat_vol_saved_flag = 0;
	soc_pstore_get(SOC_PSTORE_TAG_FLAG_CAP, &bat_vol_saved_flag);
	if (bat_vol_saved_flag != 0) {
		soc_pstore_get(SOC_PSTORE_TAG_CAPACITY, &bat_vol_saved);
		soc_pstore_set(SOC_PSTORE_TAG_FLAG_CAP, 0);
	}
    return bat_vol_saved;
}

void set_capacity_to_pstore(uint32_t bat_vol)
{
	soc_pstore_set(SOC_PSTORE_TAG_CAPACITY, bat_vol);
	soc_pstore_set(SOC_PSTORE_TAG_FLAG_CAP, 1);
}

int vbat_adc_get_sample(void)
{
    int ret;
    battery_phy_t *battery = &battery_phy;
    const struct device *dev = battery->dev;

    if ((!dev) || (!battery->adc_dev) || (!battery->vbat_sequence.buffer)) {
        LOG_ERR("no device!!!");
        return -ENXIO;
    }

    ret = adc_read(battery->adc_dev, &battery->vbat_sequence);
    if (ret) {
        LOG_ERR("vbat ADC read error %d", ret);
        return -EIO;
    }

    ret = sys_get_le16(battery->vbat_sequence.buffer);

    return ret;
}

/* convert from vbat ADC value to voltage in millivolt */
uint32_t vbat_adc_get_voltage_mv(uint32_t adc_val)
{
    uint32_t mv;

    if (!adc_val) {
        return 0;
    }

    mv = adc_val * 4800 / (4096*4);

    return mv;
}

int dc5v_adc_get_sample(void)
{
    int ret;
    battery_phy_t *battery = &battery_phy;
    const struct device *dev = battery->dev;

    if ((!dev) || (!battery->adc_dev)) {
        LOG_ERR("no device!!!");
        return -ENXIO;
    }

    ret = adc_read(battery->adc_dev, &battery->dc5v_sequence);
    if (ret) {
        LOG_ERR("dc5v ADC read error %d", ret);
        return -EIO;
    }

    ret = sys_get_le16(battery->dc5v_sequence.buffer);

    return ret;
}

/* convert from dc5v ADC value to voltage in millivolt */
uint32_t dc5v_adc_get_voltage_mv(uint32_t adc_val)
{
    uint32_t mv;

    if (!adc_val) {
        return 0;
    }

    mv = (adc_val + 1) * 6000 / (4096*4);

    //LOG_INF("dc5v adc: 0x%04x; vol: %dmv", adc_val, mv);

    return mv;
}

int battery_adc_get_sample(void)
{
    int ret;
    battery_phy_t *battery = &battery_phy;
    const struct device *dev = battery->dev;

    if ((!dev) || (!battery->adc_dev)) {
        LOG_ERR("no device!!!");
        return -ENXIO;
    }

    ret = adc_read(battery->adc_dev, &battery->sequence);
    if (ret) {
        LOG_ERR("battery ADC read error %d", ret);
        return -EIO;
    }

    ret = sys_get_le16(battery->sequence.buffer);

    return ret;
}

void battery_adc_sample_buf_put(uint32_t bat_adc)
{
    battery_phy_t *battery = &battery_phy;

    battery->adc_sample[battery->sample_index] = bat_adc;
    battery->sample_index += 1;
    if (battery->sample_index >= BUF_SIZE) {
        battery->sample_index = 0;
    }
}

void battery_adc_sample_buf_init(void)
{
    int i;
    battery_phy_t *battery = &battery_phy;

    /* sample BAT ADC data in 10ms */
    for (i = 0; i < BUF_SIZE; i++) {
        battery->adc_sample[i] = battery_adc_get_sample();
        k_usleep(10000 / BUF_SIZE);
    }

    battery->measure_timer_count = 0;
    battery->sample_index = 0;
}

/* convert from battery ADC value to voltage in millivolt */
uint32_t battery_adc_get_voltage_mv(uint32_t adc_val)
{
    uint32_t mv;
    battery_phy_t *battery = &battery_phy;

    if (!adc_val) {
        return 0;
    }

    if (battery->sequence.channels == BIT(PMUADC_ID_BATV)) {
        mv = (adc_val * 4800 / (4096*4)) * BAT_CELLS;
    } else {
        mv = (adc_val * 3600 / (4096*4)) * BAT_CELLS;
    }

    return mv;
}

static void battery_volt_selectsort(uint16_t *arr, uint16_t len)
{
    uint16_t i, j, min;
    for (i = 0; i < len-1; i++)	{
        min = i;
        for (j = i+1; j < len; j++) {
            if (arr[min] > arr[j])
                min = j;
        }
        /* swap */
        if (min != i) {
            arr[min] ^= arr[i];
            arr[i] ^= arr[min];
            arr[min] ^= arr[i];
        }
    }
}

/* get the average battery voltage during specified time */
uint16_t get_battery_voltage_by_time(uint32_t sec)
{
    int bat_adc, volt_mv, i;
    uint16_t tmp_buf[BUF_SIZE] = {0};
    battery_phy_t *battery = &battery_phy;
    int index = battery->sample_index;
    int adc_count = (sec * 1000 / BATTERY_ADC_SAMPLE_INTERVAL_MS);

    for (i = 0; i < adc_count; i++) {
        if (index > 0) {
            index -= 1;
        } else {
            index = BUF_SIZE - 1;
        }
        tmp_buf[i] = battery->adc_sample[index];
        //LOG_INF("adc_mv[%d] = %dmv", i, battery_adc_get_voltage_mv(tmp_buf[i]));
    }

    /* sort the ADC data by ascending sequence */
    battery_volt_selectsort(tmp_buf, adc_count);

    /* get the last 4/5 position data */
    bat_adc = tmp_buf[adc_count * 4/5 - 1];
    volt_mv = battery_adc_get_voltage_mv(bat_adc);

    return volt_mv;
}

uint16_t get_battery_voltage_mv()
{
    battery_phy_t *battery = &battery_phy;

    return (battery->real_volt);
}

/* get the percent of battery capacity  */
uint32_t get_battery_percent(void)
{
    int i;
    uint32_t percent;
    uint32_t level_end;
    uint32_t level_begin;
    uint32_t bat_volt = get_battery_voltage_mv();
    battery_phy_t *battery = &battery_phy;

    if(bat_volt >= battery->level[CFG_MAX_BATTERY_LEVEL - 1]) {
        return 100;
    }

    for (i = CFG_MAX_BATTERY_LEVEL - 2; i > 0; i--) {
        if (bat_volt >= battery->level[i]) {
            break;
        }
    }

    level_begin = battery->level[i];
    level_end = battery->level[i + 1];

    if (bat_volt > level_end) {
        bat_volt = level_end;
    }

    percent = 100 * i / (CFG_MAX_BATTERY_LEVEL-1);

    if (bat_volt >  level_begin &&
        bat_volt <= level_end) {
        percent += 100 * (bat_volt - level_begin) / ((level_end - level_begin) * (CFG_MAX_BATTERY_LEVEL - 1));
    }

    return percent;
}

static int battery_get_prop(const struct device *dev, struct fuel_gauge_get_property *prop)
{
    int rc = 0;
    battery_phy_t *battery = &battery_phy;
    const struct battery_driver_config *cfg = dev->config;

    switch (prop->property_type) {
    case FUEL_GAUGE_CURRENT:
        /** Cycle count in 1/100ths (number of charge/discharge cycles), not support by ext charge */
    	break;
    case FUEL_GAUGE_FULL_CHARGE_CAPACITY:
        /** Full Charge Capacity in uAh (might change in some implementations to determine wear) */
    	prop->value.full_charge_capacity = cfg->bat_cap * 1000;
    	break;
    case FUEL_GAUGE_ABSOLUTE_STATE_OF_CHARGE:
        /** Absolute state of charge (percent, 0-100) - expressed as % of design capacity */
    	prop->value.absolute_state_of_charge = get_battery_percent();
    	break;
    case FUEL_GAUGE_TEMPERATURE:
        /** Temperature in 0.1 K, reserve for NTC? */
    	break;
    case FUEL_GAUGE_VOLTAGE:
        /** Battery voltage (uV) */
    	prop->value.voltage = get_battery_voltage_mv() * 1000;
    	break;
    case FUEL_GAUGE_CHARGE_CURRENT:
        /** Battery desired Max Charging Current (mA), not support for ext charger */
    	break;
    case FUEL_GAUGE_CHARGE_VOLTAGE:
        /** Battery desired Max Charging Voltage (mV) */
    	prop->value.chg_voltage = get_battery_voltage_mv();
    	break;
    case FUEL_GAUGE_DESIGN_CAPACITY:
        /** Design Capacity (mAh or 10mWh) */
    	prop->value.design_cap = cfg->bat_cap;
    	break;
    case FUEL_GAUGE_DESIGN_VOLTAGE:
        /** Design Voltage (mV) */
    	prop->value.design_volt = battery->level[CFG_MAX_BATTERY_LEVEL - 1];
    	break;
    case FUEL_GAUGE_INIT_VOLT:
        /** last saved volt */
    	prop->value.init_volt = battery->init_volt;
    	break;
    case FUEL_GAUGE_MEASURE_INTERVAL:
        /** measure time interval (s) */
    	prop->value.measure_interval = battery->measure_interval;
    	break;
    case FUEL_GAUGE_DC5V_VOLTAGE:
        /** dc5v voltage (uV) */
    	prop->value.dc5v_voltage = dc5v_adc_get_voltage_mv(dc5v_adc_get_sample()) * 1000;
    	break;
    case FUEL_GAUGE_VBAT_VOLTAGE:
        /** vbat voltage (uV) */
        if (cfg->batadc_chan == PMUADC_ID_BATV) {
            prop->value.vbat_voltage = battery_adc_get_voltage_mv(battery_adc_get_sample()) * 1000;
        } else {
    	    prop->value.vbat_voltage = vbat_adc_get_voltage_mv(vbat_adc_get_sample()) * 1000;
        }
    	break;
    default:
    	rc = -ENOTSUP;
    }

    prop->status = rc;
    
    return rc;
}

static int battery_set_prop(const struct device *dev, struct fuel_gauge_set_property *prop)
{
    int rc = 0;
    battery_phy_t *battery = &battery_phy;

    switch (prop->property_type) {
    case FUEL_GAUGE_INIT_VOLT:
        battery->init_volt = prop->value.init_volt;
        if (battery->init_volt != 0 && \
                (battery->real_volt > battery->init_volt) && \
                (abs(battery->init_volt  - battery->real_volt) < BAT_INIT_VOLMV_DIFF_MAX)) {
            battery->real_volt = battery->init_volt;
            if (battery->callback) {
                power_phy_event_para_t para = {-1};
                para.voltage = battery->real_volt * 1000;
                LOG_INF("** battery voltage: %dmv; capacity:%d%% **", battery->real_volt, para.capacity);
                battery->callback(PHY_EVENT_VOLTAGE_CHANGE, &para);
                para.capacity = get_battery_percent();
                battery->callback(PHY_EVENT_CAP_CHANGE, &para);
            }
            
            if ((get_capacity_from_pstore() & (1U << 31)) == 0)
                set_capacity_to_pstore(battery->real_volt);
        }

        break;
    case FUEL_GAUGE_MEASURE_INTERVAL:
        battery->measure_interval = prop->value.measure_interval;
        k_work_cancel_delayable(&battery->timer);
        k_work_reschedule(&battery->timer, K_SECONDS(battery->measure_interval));
    	break;
    default:
        rc = -ENOTSUP;
    }

    prop->status = rc;

    return rc;
}

static int battery_get_buffer_prop(const struct device *dev,
				    struct fuel_gauge_get_buffer_property *prop, void *dst,
				    size_t dst_len)
{
    int rc = 0;

    switch (prop->property_type) {
    case FUEL_GAUGE_MANUFACTURER_NAME:
    	break;
    case FUEL_GAUGE_DEVICE_NAME:
    	break;
    case FUEL_GAUGE_DEVICE_CHEMISTRY:
    	break;
    default:
    	rc = -ENOTSUP;
    }

    prop->status = rc;

    return rc;
}

static int battery_get_props(const struct device *dev, struct fuel_gauge_get_property *props,
			       size_t len)
{
    int err_count = 0;

    for (int i = 0; i < len; i++) {
        int ret = battery_get_prop(dev, props + i);
        err_count += ret ? 1 : 0;
    }

    err_count = (err_count == len) ? -1 : err_count;

    return err_count;
}

static int battery_set_props(const struct device *dev, struct fuel_gauge_set_property *props,
			       size_t len)
{
    int err_count = 0;

    for (int i = 0; i < len; i++) {
        int ret = battery_set_prop(dev, props + i);
        err_count += ret ? 1 : 0;
    }

    err_count = (err_count == len) ? -1 : err_count;

    return err_count;
}

//static void battery_measure_timer(struct k_timer *timer)
void battery_measure_timer(struct k_work *work)
{
    uint32_t bat_adc;
    battery_phy_t *battery = &battery_phy;

    bat_adc = battery_adc_get_sample();
    battery_adc_sample_buf_put(bat_adc);

    if (battery->measure_timer_count++ >= 20) {
        if (battery->callback) {
            battery->callback(PHY_EVENT_BATTERY_STOP_MEASURE, NULL);
        }
	    //k_timer_stop(&battery->measure_timer);
        battery->measure_timer_count = 0;
        battery->real_volt = get_battery_voltage_by_time(BATTERY_VOLT_CHECK_SAMPLE_SEC - 1);

        if (battery->callback) {
            power_phy_event_para_t para = {-1};
            para.voltage = battery->real_volt * 1000;
            battery->callback(PHY_EVENT_VOLTAGE_CHANGE, &para);
            para.capacity = get_battery_percent();
            battery->callback(PHY_EVENT_CAP_CHANGE, &para);
            LOG_INF("** battery voltage: %dmv; capacity:%d%% **", battery->real_volt, para.capacity);
        }

        if ((get_capacity_from_pstore() & (1U << 31)) == 0)
            set_capacity_to_pstore(battery->real_volt);
        k_work_cancel_delayable(&battery->measure_timer);
    } else {
        k_work_reschedule(&battery->measure_timer, K_MSEC(10));
    }
}

void battery_timer_handler(struct k_work *work)
{
    battery_phy_t *battery = &battery_phy;

    if (battery->callback) {
        battery->callback(PHY_EVENT_BATTERY_START_MEASURE, NULL);
    }
    //200ms in order to wait charge stop
    k_work_reschedule(&battery->measure_timer, K_MSEC(200));
    k_work_reschedule(&battery->timer, K_SECONDS(battery->measure_interval));
}

#ifdef CONFIG_PM_DEVICE
int battery_pm_control(const struct device *device, enum pm_device_action action)
{
    battery_phy_t *battery = &battery_phy;
    const struct pinctrl_dev_config *pcfg;
    const struct battery_driver_config *cfg = device->config;

    if (cfg->batadc_chan != PMUADC_ID_BATV) {
        PINCTRL_DT_DEFINE(BATTERYNODE);
        pcfg = PINCTRL_DT_DEV_CONFIG_GET(BATTERYNODE);
    }

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
        if (cfg->batadc_chan != PMUADC_ID_BATV) {
            pinctrl_apply_state(pcfg, PINCTRL_STATE_DEFAULT);
        }
        k_work_reschedule(&battery->timer, K_MSEC(50));
		break;
	case PM_DEVICE_ACTION_SUSPEND:
        k_work_cancel_delayable(&battery->measure_timer);
        k_work_cancel_delayable(&battery->timer);
        if (cfg->batadc_chan != PMUADC_ID_BATV) {
            pinctrl_apply_state(pcfg, PINCTRL_STATE_SLEEP);
        }
		break;
	default:
		return -EINVAL;
	}
	return 0;
}
#else
#define battery_pm_control 	NULL
#endif

static void battery_register_notify(const struct device *dev, power_phy_callback_t cb)
{
    int flag;
    battery_phy_t *battery = &battery_phy;

    LOG_DBG("callback %p", cb);

    flag = irq_lock();
    if ((battery->callback == NULL) && cb) {
        battery->callback = cb;
    } else {
        LOG_ERR("notify func already exist!\n");
    }
    irq_unlock(flag);
}

static int battery_init(const struct device *dev)
{
	uint32_t bat_mv_pstore, bat_mv_minicharge;
    const struct battery_driver_config *cfg = dev->config;
    battery_phy_t *battery = &battery_phy;
    struct adc_channel_cfg channel_cfg = {0};

    memcpy(battery->level, cfg->bat_level, sizeof(cfg->bat_level));

    battery->adc_dev = cfg->adc_dev;
    if (!battery->adc_dev) {
        LOG_ERR("cannot found ADC device!\n");
        return -ENODEV;
    }

    if (cfg->batadc_chan != PMUADC_ID_BATV) {
        const struct pinctrl_dev_config *pcfg;
        PINCTRL_DT_DEFINE(BATTERYNODE);
        pcfg = PINCTRL_DT_DEV_CONFIG_GET(BATTERYNODE);
        if (pinctrl_apply_state(pcfg, PINCTRL_STATE_DEFAULT) < 0) {
            LOG_ERR("set batv lradc mfp failed!\n");
            return -EINVAL;
        }
    }

    channel_cfg.channel_id = cfg->batadc_chan;
    if (adc_channel_setup(battery->adc_dev, &channel_cfg)) {
        LOG_ERR("setup channel_id %d error", channel_cfg.channel_id);
        return -EFAULT;
    }
    
    battery->sequence.channels = BIT(cfg->batadc_chan);
    battery->sequence.buffer = &battery->adcval;
    battery->sequence.buffer_size = sizeof(battery->adcval);

    if (cfg->batadc_chan != PMUADC_ID_BATV) {
        channel_cfg.channel_id = PMUADC_ID_BATV;
        if (adc_channel_setup(battery->adc_dev, &channel_cfg)) {
            LOG_ERR("setup channel_id %d error", channel_cfg.channel_id);
            return -EFAULT;
        }

        battery->vbat_sequence.channels = BIT(PMUADC_ID_BATV);
        battery->vbat_sequence.buffer = &battery->vbat_adcval;
        battery->vbat_sequence.buffer_size = sizeof(battery->vbat_adcval);
    }

    channel_cfg.channel_id = PMUADC_ID_DC5V;
    if (adc_channel_setup(battery->adc_dev, &channel_cfg)) {
        LOG_ERR("setup dc5vadc(%d) error", channel_cfg.channel_id);
        return -EFAULT;
    }

    battery->dc5v_sequence.channels = BIT(PMUADC_ID_DC5V);
    battery->dc5v_sequence.buffer = &battery->dc5v_adcval;
    battery->dc5v_sequence.buffer_size = sizeof(battery->dc5v_adcval);

    battery->measure_interval = 60;
    battery->dev = (struct device *)dev;

    /* initialize sample buffer */
    battery_adc_sample_buf_init();
    battery->real_volt = get_battery_voltage_by_time(BATTERY_VOLT_CHECK_SAMPLE_SEC);
    LOG_INF("get bat_mv = %dmv.", battery->real_volt);

    bat_mv_pstore = get_capacity_from_pstore();
    bat_mv_minicharge = bat_mv_pstore & (1U << 31);
    bat_mv_pstore &= ~(1U << 31);
    LOG_INF("get bat_mv_pstore = %dmv.", bat_mv_pstore);
    if (bat_mv_pstore >= 5000) {
        LOG_INF("bat_mv_pstore impossible!");
        bat_mv_pstore = 0;
    }
    
    if ((bat_mv_minicharge && (bat_mv_pstore != 0)) || \
            (abs(bat_mv_pstore - battery->real_volt) < BAT_INIT_VOLMV_DIFF_MAX)) {
        battery->real_volt = bat_mv_pstore;
    }
    LOG_INF("bat init real_volt = %dmv.", battery->real_volt);

    k_work_init_delayable(&battery->measure_timer, battery_measure_timer);
    k_work_init_delayable(&battery->timer, battery_timer_handler);
    k_work_reschedule(&battery->timer, K_SECONDS(battery->measure_interval));

    return 0;
}

static const struct fuel_gauge_driver_api battery_api = {
    .get_property = &battery_get_props,
    .set_property = &battery_set_props,
    .get_buffer_property = &battery_get_buffer_prop,
    .register_notify = battery_register_notify,
};

static const struct battery_driver_config battery_config = {
    .adc_dev = DEVICE_DT_GET_OR_NULL(PMUADCNODE),
    .batadc_chan = PROP(batv_chan),
    .bat_cap = BAT_CAP,
    .bat_level = BAT_LEVEL,
};

#if IS_ENABLED(CONFIG_BATTERY_ACTS)
PM_DEVICE_DT_DEFINE(BATTERYNODE, battery_pm_control);
DEVICE_DT_DEFINE(BATTERYNODE, &battery_init, PM_DEVICE_DT_GET(BATTERYNODE),
	    NULL, &battery_config,
	    POST_KERNEL, CONFIG_FUEL_GAUGE_INIT_PRIORITY, &battery_api);
#endif
