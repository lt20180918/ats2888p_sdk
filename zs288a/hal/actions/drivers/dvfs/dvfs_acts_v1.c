/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file dynamic voltage and frequency scaling interface
 */

#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>
#include <soc.h>
#include <drivers/dvfs.h>
#include <assert.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(dvfs, CONFIG_LOG_DEFAULT_LEVEL);

#define DT_DRV_COMPAT	actions_acts_dvfs_v1

enum {
	DVFS_TYPE_CPU,
	DVFS_TYPE_DSP,
	DVFS_TYPE_NUM
};

static sys_dlist_t __dvfs_notifier_data dvfs_notify_list = SYS_DLIST_STATIC_INIT(&dvfs_notify_list);

//#define CONFIG_VD12_1V4_DEBUG   1
#define DIFF_VD12_VDD_VOLT_MV       150
#define MEMCTRL2_VDD_THRESHOLD_MV   950
static const struct dvfs_level_max max_cpu_dvfs_table0[] = {
	/* cpu_freq, vdd_volt  */
	{120,		 1300},
	{168,        1300},
	{216,        1300},
	{248,        1300},
	{288,        1300},
	{328,        1300},
	{368,        1300},
};
static const struct dvfs_level_max max_cpu_dvfs_table1[] = {
	/* cpu_freq, dsp_freq, vdd_volt  */
	{120,		 1000},
	{168,        1000},
	{216,        1050},
	{248,        1100},
	{288,        1150},
	{328,        1200},
	{368,        1250},
};
static const struct dvfs_level_max max_dsp_dvfs_table0[] = {
	/* dsp_freq, vdd_volt  */
	{120,      1300},
	{200,      1300},
	{256,      1300},
	{320,      1300},
	{384,      1300},
	{448,      1300},
	{504,      1300},
};
static const struct dvfs_level_max max_dsp_dvfs_table1[] = {
	/* dsp_freq, vdd_volt  */
	{120,      950},
	{200,      1000},
	{256,      1050},
	{320,      1100},
	{384,      1150},
	{448,      1200},
	{504,      1250},
};

static void _set_memtrl2_adapt_vdd(uint32_t vdd_mv)
{
	if (vdd_mv > MEMCTRL2_VDD_THRESHOLD_MV) {
		sys_write32(0x0a403062, MEMORYCTL2);
	} else {
		sys_write32(0x0a403222, MEMORYCTL2);
	}
}

static uint32_t _calc_clk_div(unsigned int clksrc_freq, unsigned int need_freq)
{
	uint32_t div;

	// clksrc_freq/need_freq < 1.5
	if (clksrc_freq < (need_freq * 3 / 2)) {
		/* /1 */
		div = 0;
	// 1.5 <= clksrc_freq/need_freq < 2
	} else if ((clksrc_freq >= (need_freq * 3 / 2)) && (clksrc_freq < need_freq * 2)) {
		/* /1.5 */
		div = 14;
	// 2 <= clksrc_freq/need_freq < 2.5
	} else if ((clksrc_freq >= need_freq * 2) && (clksrc_freq < (need_freq * 5 / 2))) {
		/* /2 */
		div = 1;
	// 2.5 <= clksrc_freq/need_freq < 3
	} else if ((clksrc_freq >= (need_freq * 5 / 2)) && (clksrc_freq < need_freq * 3)) {
		/* /2.5 */
		div = 15;
	// 3 <= clksrc_freq/need_freq
	} else {
		/* /3 ~ /14 */
		div = clksrc_freq / need_freq - 1;
		if (div > 13) {
			div = 13;
		}
	}

	return div;
}

static uint32_t _calc_clk_div_upward(unsigned int clksrc_freq, unsigned int need_freq)
{
	uint32_t div;

	if (clksrc_freq > need_freq && clksrc_freq <= (need_freq * 3 / 2)) {
		/* /1.5 */
		div = 14;
	} else if ((clksrc_freq > 2 * need_freq) && clksrc_freq <= (need_freq * 5 / 2)) {
		/* /2.5 */
		div = 15;
	} else {
		/* /n */
		div = (clksrc_freq + need_freq - 1) / need_freq - 1;
		if (div > 13) {
			div = 13;
		}
	}

	return div;
}

static uint32_t _get_real_freq(unsigned int freq, unsigned int div)
{
	uint32_t real_rate;
	uint32_t remainder;

	if (div == 14) {  /* div 1.5 */
		remainder = freq * 2 % 3;
		if (remainder == 0)
			real_rate = freq * 2 / 3;
		else
			real_rate = freq * 2 / 3 + 1;
	} else if (div == 15) {	/* div 2.5 */
		remainder = freq * 2 % 5;
		if (remainder == 0)
			real_rate = freq * 2 / 5;
		else
			real_rate = freq * 2 / 5 + 1;
	} else {
		remainder = freq % (div + 1);
		if (remainder == 0)
			real_rate = freq / (div + 1);
		else
			real_rate = freq / (div + 1) + 1;
	}

	return real_rate;
}

static uint16_t _dvfs_get_optimal_volt(uint16_t freq,
                                           const struct dvfs_level_max *max_dvfs_table,
                                           int level_cnt)
{
	uint16_t volt;
	int i;

	volt = max_dvfs_table[level_cnt - 1].vdd_volt;
	for (i = 0; i < level_cnt; i++) {
		if (freq <= max_dvfs_table[i].freq) {
			volt = max_dvfs_table[i].vdd_volt;
			break;
		}
	}

	return volt;
}

static uint32_t dvfs_get_real_freq(unsigned int clksrc_freq, unsigned int need_freq)
{
	unsigned int div;

	div = _calc_clk_div(clksrc_freq, need_freq);
	return _get_real_freq(clksrc_freq, div);
}

static uint32_t dvfs_get_real_freq_downward(unsigned int clksrc_freq, unsigned int need_freq)
{
	unsigned int div;

	div = _calc_clk_div_upward(clksrc_freq, need_freq);
	return _get_real_freq(clksrc_freq, div);
}

static uint16_t dvfs_get_max_freq(uint8_t type)
{
	uint16_t freq;

	if (type == DVFS_TYPE_CPU) {
		if (soc_dvfs_opt()) {
			freq = max_cpu_dvfs_table1[ARRAY_SIZE(max_cpu_dvfs_table1) - 1].freq;
		} else {
			freq = max_cpu_dvfs_table0[ARRAY_SIZE(max_cpu_dvfs_table0) - 1].freq;
		}
	} else {
		if (soc_dvfs_opt()) {
			freq = max_dsp_dvfs_table1[ARRAY_SIZE(max_dsp_dvfs_table1) - 1].freq;
		} else {
			freq = max_dsp_dvfs_table0[ARRAY_SIZE(max_dsp_dvfs_table0) - 1].freq;
		}
	}

	return freq;
}

static uint16_t dvfs_get_optimal_freq(uint16_t freq, uint8_t type)
{
	uint32_t corepll_mhz = clk_rate_get_corepll() / MHZ(1);
	uint32_t hosc_mhz    = CONFIG_HOSC_CLK_MHZ;
	uint32_t real_freq;
	uint32_t max_freq;

	/* if freq cannot be divided, make sure the real freq is greater than the setting freq */
	/* use hosc as clksrc */
	if (freq <= hosc_mhz) {
		real_freq = dvfs_get_real_freq(hosc_mhz, freq);
	/* use corepll as clksrc */
	} else {
		real_freq = dvfs_get_real_freq(corepll_mhz, freq);
	}

	/* should not over IC supported Max freq */
	if (type == DVFS_TYPE_CPU) {
		max_freq = dvfs_get_max_freq(DVFS_TYPE_CPU);
	} else {
		max_freq = dvfs_get_max_freq(DVFS_TYPE_DSP);
	}

	/* get real freq if over max_freq */
	if (real_freq >= max_freq) {
		real_freq = dvfs_get_real_freq_downward(corepll_mhz, max_freq);
	}

	return real_freq;
}

static uint16_t dvfs_get_optimal_volt(uint16_t freq, uint8_t type)
{
	uint16_t volt;

	if (type == DVFS_TYPE_CPU) {
		if (soc_dvfs_opt()) {
			volt = _dvfs_get_optimal_volt(freq, max_cpu_dvfs_table1, ARRAY_SIZE(max_cpu_dvfs_table1));
		} else {
			volt = _dvfs_get_optimal_volt(freq, max_cpu_dvfs_table0, ARRAY_SIZE(max_cpu_dvfs_table0));
		}
	} else {
		if (soc_dvfs_opt()) {
			volt = _dvfs_get_optimal_volt(freq, max_dsp_dvfs_table1, ARRAY_SIZE(max_dsp_dvfs_table1));
		} else {
			volt = _dvfs_get_optimal_volt(freq, max_dsp_dvfs_table0, ARRAY_SIZE(max_dsp_dvfs_table0));
		}
	}

	return volt;
}

static int level_id_to_tbl_idx(const struct device *dev, uint8_t type, int level_id)
{
	int i;
	const struct dvfs_config_data *cfg = dev->config;
	struct dvfs_drv_data *data = dev->data;
	struct dvfs_manager *dvfs;
	uint32_t level_cnt;

	if (type == DVFS_TYPE_CPU) {
		dvfs      = &(data->g_dvfs_cpu);
		level_cnt = cfg->cpu_level_cnt;
	} else {
		dvfs      = &(data->g_dvfs_dsp);
		level_cnt = cfg->dsp_level_cnt;
	}

	for (i = 0; i < level_cnt; i++) {
		if (dvfs->dvfs_level_tbl[i].level_id == level_id) {
			return i;
		}
	}

	return -1;
}

static int dvfs_get_max_idx(const struct device *dev, uint8_t type)
{
	int i;
	const struct dvfs_config_data *cfg = dev->config;
	struct dvfs_drv_data *data = dev->data;
	struct dvfs_manager *dvfs;
	uint32_t level_cnt;

	if (type == DVFS_TYPE_CPU) {
		dvfs      = &(data->g_dvfs_cpu);
		level_cnt = cfg->cpu_level_cnt;
	} else {
		dvfs      = &(data->g_dvfs_dsp);
		level_cnt = cfg->dsp_level_cnt;
	}

	for (i = (level_cnt - 1); i >= 0; i--) {
		if (dvfs->dvfs_level_tbl[i].enable_cnt > 0) {
			return i;
		}
	}

	return -1;
}

__dvfs_notifier_func void dvfs_volt_changed_notify(int state, uint32_t old_volt, uint32_t new_volt)
{
	struct dvfs_notifier *obj, *next;

	struct dvfs_freqs dvfs_freqs_info = {0};
	dvfs_freqs_info.state = state;
	dvfs_freqs_info.old_volt = old_volt;
	dvfs_freqs_info.new_volt = new_volt;

	SYS_DLIST_FOR_EACH_CONTAINER_SAFE(&dvfs_notify_list, obj, next, node) {
		LOG_DBG("dvfs notify state:%d func:%p\n", state, obj->dvfs_notify_func_t);
		if (obj->dvfs_notify_func_t)
			obj->dvfs_notify_func_t(obj->user_data, &dvfs_freqs_info);
	}
}

static void dvfs_sync(const struct device *dev)
{
	struct dvfs_level *cpu_dvfs_level, *cpu_old_dvfs_level;
	struct dvfs_level *dsp_dvfs_level, *dsp_old_dvfs_level;
	int cpu_old_idx, cpu_new_idx;
	int dsp_old_idx, dsp_new_idx;
	uint16_t old_volt, new_volt;
	uint8_t __cpu_old_idx, __cpu_new_idx, cpu_cur_idx;
	uint8_t __dsp_old_idx, __dsp_new_idx, dsp_cur_idx;
	uint16_t volt_set;
	struct dvfs_drv_data *data = dev->data;

	LOG_DBG("%s begins", __func__);
	cpu_old_idx = data->g_dvfs_cpu.cur_dvfs_idx;
	dsp_old_idx = data->g_dvfs_dsp.cur_dvfs_idx;

	/* get current max dvfs level */
	cpu_new_idx = dvfs_get_max_idx(dev, DVFS_TYPE_CPU);
	dsp_new_idx = dvfs_get_max_idx(dev, DVFS_TYPE_DSP);
	if ((cpu_new_idx == cpu_old_idx)
		&& (dsp_new_idx == dsp_old_idx)) {
		/* same level, no need sync */
		LOG_INF("max cpu_idx %d, dsp_idx %d\n", cpu_new_idx, dsp_new_idx);
		return;
	}

	/* if all dvfs levels are not enabled to use the default level */
	if (-1 == cpu_new_idx) {
		LOG_INF("cpu dvfs use default level:%d", data->g_dvfs_cpu.default_dvfs_idx);
		cpu_new_idx = data->g_dvfs_cpu.default_dvfs_idx;
	}

	if (-1 == dsp_new_idx) {
		LOG_INF("dsp dvfs use default level:%d", data->g_dvfs_dsp.default_dvfs_idx);
		dsp_new_idx = data->g_dvfs_dsp.default_dvfs_idx;
	}

	cpu_cur_idx = cpu_old_idx;
	dsp_cur_idx = dsp_old_idx;
	LOG_DBG("cpu_cur_idx=%d, cpu_new_idx=%d", cpu_cur_idx, cpu_new_idx);
	LOG_DBG("dsp_cur_idx=%d, dsp_new_idx=%d", dsp_cur_idx, dsp_new_idx);
	while ((cpu_cur_idx != cpu_new_idx)
		|| (dsp_cur_idx != dsp_new_idx)) {
		__cpu_old_idx = cpu_cur_idx;
		__dsp_old_idx = dsp_cur_idx;
		LOG_DBG("0cpu_cur_idx=%d, cpu_new_idx=%d", cpu_cur_idx, cpu_new_idx);
		LOG_DBG("0dsp_cur_idx=%d, dsp_new_idx=%d", dsp_cur_idx, dsp_new_idx);

#if DVFS_HAS_PROP(dvfs_fade_step)
		if (cpu_cur_idx > cpu_new_idx) {
			cpu_cur_idx--;
		} else if (cpu_cur_idx < cpu_new_idx) {
			cpu_cur_idx++;
		}
		if (dsp_cur_idx > dsp_new_idx) {
			dsp_cur_idx--;
		} else if (dsp_cur_idx < dsp_new_idx) {
			dsp_cur_idx++;
		}
#else
		cpu_cur_idx = cpu_new_idx;
		dsp_cur_idx = dsp_new_idx;
#endif

		__cpu_new_idx = cpu_cur_idx;

		cpu_dvfs_level = &data->g_dvfs_cpu.dvfs_level_tbl[__cpu_new_idx];

		cpu_old_dvfs_level = &data->g_dvfs_cpu.dvfs_level_tbl[__cpu_old_idx];

		__dsp_new_idx = dsp_cur_idx;

		LOG_DBG("1cpu_cur_idx=%d, cpu_new_idx=%d", cpu_cur_idx, cpu_new_idx);
		LOG_DBG("1dsp_cur_idx=%d, dsp_new_idx=%d", dsp_cur_idx, dsp_new_idx);

		dsp_dvfs_level = &data->g_dvfs_dsp.dvfs_level_tbl[__dsp_new_idx];

		dsp_old_dvfs_level = &data->g_dvfs_dsp.dvfs_level_tbl[__dsp_old_idx];

		old_volt = soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU);

		LOG_INF("cpu_level_id [%d] -> [%d]", cpu_old_dvfs_level->level_id,
			cpu_dvfs_level->level_id);
		LOG_INF("dsp_level_id [%d] -> [%d]", dsp_old_dvfs_level->level_id,
			dsp_dvfs_level->level_id);

		new_volt = (cpu_dvfs_level->vdd_volt >= dsp_dvfs_level->vdd_volt) \
			       ? cpu_dvfs_level->vdd_volt : dsp_dvfs_level->vdd_volt;

		/* send notify before clock setting */
		if (new_volt != old_volt)
			dvfs_volt_changed_notify(DVFS_EVENT_PRE_CHANGE, old_volt, new_volt);

		/* set vdd voltage before clock setting if new vdd is up */
		if (new_volt > old_volt) {
			volt_set = new_volt;
			#ifdef CONFIG_VD12_1V4_DEBUG
			soc_pmu_set_vd12_voltage(1400);
			#else
			soc_pmu_set_vd12_voltage(volt_set + DIFF_VD12_VDD_VOLT_MV);
			#endif
			soc_pmu_set_vdd_voltage(volt_set);
			_set_memtrl2_adapt_vdd(volt_set);
		}

		if (cpu_dvfs_level->freq >= cpu_old_dvfs_level->freq) {
			soc_freq_set_cpu_clk(cpu_dvfs_level->freq);
			soc_freq_set_shareram_clk(cpu_dvfs_level->freq);
		} else {
			soc_freq_set_shareram_clk(cpu_dvfs_level->freq);
			soc_freq_set_cpu_clk(cpu_dvfs_level->freq);
		}

		soc_freq_set_dsp_clk(dsp_dvfs_level->freq);

		/* set vdd voltage after clock setting if new vdd is down */
		if (new_volt < old_volt) {
			volt_set = new_volt;

			_set_memtrl2_adapt_vdd(volt_set);
			soc_pmu_set_vdd_voltage(volt_set);
			#ifdef CONFIG_VD12_1V4_DEBUG
			soc_pmu_set_vd12_voltage(1400);
			#else
			soc_pmu_set_vd12_voltage(volt_set + DIFF_VD12_VDD_VOLT_MV);
			#endif
		}

		LOG_INF("new cpu freq %d, vdd volt %d",
			cpu_dvfs_level->freq, cpu_dvfs_level->vdd_volt);
		LOG_INF("new dsp freq %d, vdd volt %d",
			dsp_dvfs_level->freq, dsp_dvfs_level->vdd_volt);
		LOG_INF("real vdd volt %d\n", new_volt);

		/* send notify after clock setting */
		if (new_volt != old_volt)
			dvfs_volt_changed_notify(DVFS_EVENT_POST_CHANGE, old_volt, new_volt);
	}

	LOG_DBG("%s done", __func__);
	data->g_dvfs_cpu.cur_dvfs_idx = cpu_new_idx;
	data->g_dvfs_dsp.cur_dvfs_idx = dsp_new_idx;
}

static int dvfs_update_freq(const struct device *dev,
                                uint8_t type,
                                int level_id,
                                bool is_set,
                                const char *user_info)
{
	struct dvfs_level *dvfs_level;
	int tbl_idx;
	struct dvfs_drv_data *data = dev->data;			

	LOG_INF("type %d, level %d, is_set %d %s", type, level_id, is_set, user_info);

	tbl_idx = level_id_to_tbl_idx(dev, type, level_id);
	if (tbl_idx < 0) {
		LOG_ERR("%s: invalid level id %d\n", __func__, level_id);
		return -EINVAL;
	}

	if (type == DVFS_TYPE_CPU)
		dvfs_level = &data->g_dvfs_cpu.dvfs_level_tbl[tbl_idx];
	else
		dvfs_level = &data->g_dvfs_dsp.dvfs_level_tbl[tbl_idx];

	k_sem_take(&data->lock, K_FOREVER);

	if (is_set) {
	    if (dvfs_level->enable_cnt < 255) {
            dvfs_level->enable_cnt++;
	    } else {
            LOG_WRN("max dvfs level count");
	    }
	} else {
		if (dvfs_level->enable_cnt > 0) {
			dvfs_level->enable_cnt--;
		} else {
            LOG_WRN("min dvfs level count");
		}
	}

	dvfs_sync(dev);

	k_sem_give(&data->lock);

	return 0;
}

int dvfs_drv_set_level(const struct device *dev, int level_id, const char *user_info)
{
	return dvfs_update_freq(dev, DVFS_TYPE_CPU, level_id, 1, user_info);
}

int dvfs_drv_unset_level(const struct device *dev, int level_id, const char *user_info)
{
	return dvfs_update_freq(dev, DVFS_TYPE_CPU, level_id, 0, user_info);
}

int dvfs_drv_dsp_set_level(const struct device *dev, int level_id, const char *user_info)
{
	return dvfs_update_freq(dev, DVFS_TYPE_DSP, level_id, 1, user_info);
}

int dvfs_drv_dsp_unset_level(const struct device *dev, int level_id, const char *user_info)
{
	return dvfs_update_freq(dev, DVFS_TYPE_DSP, level_id, 0, user_info);
}

int dvfs_drv_get_current_level(const struct device *dev)
{
	int idx;
	struct dvfs_drv_data *data = dev->data;	

	if (!data->g_dvfs_cpu.dvfs_level_tbl) {
		return -1;
	}

	idx = data->g_dvfs_cpu.cur_dvfs_idx;
	if (idx < 0) {
		idx = 0;
	}

	return data->g_dvfs_cpu.dvfs_level_tbl[idx].level_id;
}

int dvfs_drv_dsp_get_current_level(const struct device *dev)
{
	int idx;
	struct dvfs_drv_data *data = dev->data;	

	if (!data->g_dvfs_dsp.dvfs_level_tbl) {
		return -1;
	}

	idx = data->g_dvfs_dsp.cur_dvfs_idx;
	if (idx < 0) {
		idx = 0;
	}

	return data->g_dvfs_dsp.dvfs_level_tbl[idx].level_id;
}

/********************************************************
*@brief: get dvfs level infor by level id
*@param: dev--dvfs device
*@param: level_id--level_id
*@return: dvfs_level 
*@note:
*********************************************************
**/
struct dvfs_level *dvfs_drv_get_info_by_level_id(const struct device *dev, int level_id)
{
	struct dvfs_drv_data *data = dev->data;	

	if((!data) || (!data->g_dvfs_cpu.dvfs_level_tbl) || (level_id >= DVFS_LEVEL_CNT)) {
		LOG_ERR("param error!");
		return NULL;
	}
	
	return &data->g_dvfs_cpu.dvfs_level_tbl[level_id];
}

struct dvfs_level *dvfs_drv_dsp_get_info_by_level_id(const struct device *dev, int level_id)
{
	struct dvfs_drv_data *data = dev->data;	

	if((!data) || (!data->g_dvfs_dsp.dvfs_level_tbl) || (level_id >= DSP_DVFS_LEVEL_CNT)) {
		LOG_ERR("param error!");
		return NULL;
	}
	
	return &data->g_dvfs_dsp.dvfs_level_tbl[level_id];
}

int dvfs_register_notifier(struct dvfs_notifier *notifier)
{
	struct dvfs_notifier *obj;

	if (!notifier) {
		return -EINVAL;
	}
	
    SYS_DLIST_FOR_EACH_CONTAINER(&dvfs_notify_list, obj, node) {
		if (obj == notifier) {
			LOG_ERR("dvfs notifier:%p has already registered", notifier);
			return -EEXIST;
		}
    }

	sys_dlist_append(&dvfs_notify_list, &notifier->node);

	LOG_INF("dvfs register notifier:%p func:%p\n",
			notifier, notifier->dvfs_notify_func_t);

	return 0;
}

int dvfs_unregister_notifier(struct dvfs_notifier *notifier)
{
	if (!notifier) {
		return -EINVAL;
	}
	
	sys_dlist_remove(&notifier->node);

	return 0;
}

static int _dvfs_get_supported_max_freq(const struct dvfs_level_max *dvfs_level_max,
                                                uint16_t *max_freq,
                                                int level_cnt,
                                                uint16_t volt)
{
	int i;

	if ((volt > dvfs_level_max[level_cnt - 1].vdd_volt)
		|| (volt < dvfs_level_max[0].vdd_volt)) {
		return -EINVAL;
	}

	for (i = level_cnt - 1; i >= 0; i--) {
		if (dvfs_level_max[i].vdd_volt == volt) {
			*max_freq = dvfs_level_max[i].freq;
			break;
		}
	}

	if ((i < 0) && (dvfs_level_max[0].vdd_volt != volt)) {
		return -EINVAL;
	}

	return 0;
}

static int dvfs_get_supported_max_freq(uint16_t *max_freq, uint8_t type, uint16_t volt)
{
	const struct dvfs_level_max *dvfs_level_max;
	int level_cnt;
	int ret;

	if (type == DVFS_TYPE_CPU) {
		if (soc_dvfs_opt()) {
			dvfs_level_max = max_cpu_dvfs_table1;
			level_cnt      = ARRAY_SIZE(max_cpu_dvfs_table1);
		} else {
			dvfs_level_max = max_cpu_dvfs_table0;
			level_cnt      = ARRAY_SIZE(max_cpu_dvfs_table0);
		}
	} else {
		if (soc_dvfs_opt()) {
			dvfs_level_max = max_dsp_dvfs_table1;
			level_cnt      = ARRAY_SIZE(max_dsp_dvfs_table1);
		} else {
			dvfs_level_max = max_dsp_dvfs_table0;
			level_cnt      = ARRAY_SIZE(max_dsp_dvfs_table0);
		}
	}

	ret = _dvfs_get_supported_max_freq(dvfs_level_max, \
	                                   max_freq, \
	                                   level_cnt, \
	                                   volt);
	return ret;
}

static void dvfs_check_config_valid(uint8_t type, uint16_t volt, uint16_t real_freq)
{
	uint16_t max_freq;
	int ret;

	ret = dvfs_get_supported_max_freq(&max_freq, type, volt);
	assert(ret == 0);
	assert(real_freq <= max_freq);
}

static char _dvfs_mark_freq_variety(uint16_t real_freq,
                                        uint16_t dts_freq,
                                        const char *mark_tbl)
{
	if (real_freq > dts_freq) {
		return mark_tbl[0];
	} else if (real_freq < dts_freq) {
		return mark_tbl[2];
	} else {
		return mark_tbl[1];
	}
}

static void dvfs_dump_tbl(const struct device *dev)
{
	struct dvfs_drv_data *data = dev->data;
	const struct dvfs_config_data *cfg = dev->config;
	const struct dvfs_level *dvfs_level = data->g_dvfs_cpu.dvfs_level_tbl;
	const char mark_tbl[3] = {'+', ' ', '-'};
	char mark_ch;
	int i;

	printk("idx   level_id   cpu(real)   cpu(dts)   vdd   enable_cnt\n");
	for (i = 0; i < cfg->cpu_level_cnt; i++, dvfs_level++) {
		mark_ch = _dvfs_mark_freq_variety(dvfs_level->freq, cfg->cpufreq_array[i], mark_tbl);
		printk("%-6d%-11d%d%-9c%-11d%-6d%-6d\n", i,
			dvfs_level->level_id,
			dvfs_level->freq,
			mark_ch,
			cfg->cpufreq_array[i],
			dvfs_level->vdd_volt,
			dvfs_level->enable_cnt);
			dvfs_check_config_valid(DVFS_TYPE_CPU, dvfs_level->vdd_volt, dvfs_level->freq);
	}

	dvfs_level = data->g_dvfs_dsp.dvfs_level_tbl;

	printk("idx   level_id   dsp(real)   dsp(dts)   vdd   enable_cnt\n");
	for (i = 0; i < cfg->dsp_level_cnt; i++, dvfs_level++) {
		mark_ch = _dvfs_mark_freq_variety(dvfs_level->freq, cfg->dspfreq_array[i], mark_tbl);
		printk("%-6d%-11d%d%-9c%-11d%-6d%-6d\n", i,
			dvfs_level->level_id,
			dvfs_level->freq,
			mark_ch,
			cfg->dspfreq_array[i],
			dvfs_level->vdd_volt,
			dvfs_level->enable_cnt);
			dvfs_check_config_valid(DVFS_TYPE_DSP, dvfs_level->vdd_volt, dvfs_level->freq);
	}
}

int dvfs_set_freq_table(const struct device *dev)
{
	int i;
	uint32_t vdd;
	const struct dvfs_config_data *cfg = dev->config;
	struct dvfs_drv_data *data = dev->data;	

	if ((cfg->cpu_level_cnt <= 0) || (NULL == cfg->cpu_levelid_array) || (NULL == cfg->cpufreq_array)) {
		LOG_ERR("cpu dvfs cfg data err!\n");
		return -EINVAL;
	}

	if ((cfg->dsp_level_cnt <= 0) || (NULL == cfg->dsp_levelid_array) || (NULL == cfg->dspfreq_array)) {
		LOG_ERR("dsp dvfs cfg data err!\n");
		return -EINVAL;
	}

	for (i = 0; i < cfg->cpu_level_cnt; i++) {
		data->default_cpu_dvfs_table[i].level_id = cfg->cpu_levelid_array[i];
		data->default_cpu_dvfs_table[i].freq     = dvfs_get_optimal_freq(cfg->cpufreq_array[i], DVFS_TYPE_CPU);
		data->default_cpu_dvfs_table[i].vdd_volt = dvfs_get_optimal_volt(data->default_cpu_dvfs_table[i].freq, DVFS_TYPE_CPU);
	}

	for (i = 0; i < cfg->dsp_level_cnt; i++) {
		data->default_dsp_dvfs_table[i].level_id = cfg->dsp_levelid_array[i];
		data->default_dsp_dvfs_table[i].freq     = dvfs_get_optimal_freq(cfg->dspfreq_array[i], DVFS_TYPE_DSP);
		data->default_dsp_dvfs_table[i].vdd_volt = dvfs_get_optimal_volt(data->default_dsp_dvfs_table[i].freq, DVFS_TYPE_DSP);
	}

	data->g_dvfs_cpu.dvfs_level_tbl = data->default_cpu_dvfs_table;
	data->g_dvfs_dsp.dvfs_level_tbl = data->default_dsp_dvfs_table;

	/* search for current vdd level */
	vdd = soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU);

	for (i = 0; i < cfg->cpu_level_cnt; i++) {
		if (data->g_dvfs_cpu.dvfs_level_tbl[i].vdd_volt >= vdd) {
			break;
		}
	}

	if (i != cfg->cpu_level_cnt) {
		data->g_dvfs_cpu.cur_dvfs_idx = i;
	} else {
		data->g_dvfs_cpu.cur_dvfs_idx = 0;
	}

	data->g_dvfs_cpu.default_dvfs_idx = data->g_dvfs_cpu.cur_dvfs_idx;

	printk("current cpu dvfs level_id_idx:%d\n", data->g_dvfs_cpu.cur_dvfs_idx);

	for (i = 0; i < cfg->dsp_level_cnt; i++) {
		if (data->g_dvfs_dsp.dvfs_level_tbl[i].vdd_volt >= vdd) {
			break;
		}
	}

	if (i != cfg->dsp_level_cnt) {
		data->g_dvfs_dsp.cur_dvfs_idx = i;
	} else {
		data->g_dvfs_dsp.cur_dvfs_idx = 0;
	}

	data->g_dvfs_dsp.default_dvfs_idx = data->g_dvfs_dsp.cur_dvfs_idx;

	printk("current dsp dvfs level_id_idx:%d\n", data->g_dvfs_dsp.cur_dvfs_idx);

	dvfs_dump_tbl(dev);

	return 0;
}

/* dvfs driver api */
static const struct dvfs_driver_api dvfs_driver_api = {
	.get_info_by_id = dvfs_drv_get_info_by_level_id,
	.get_current_level = dvfs_drv_get_current_level,
	.set_level = dvfs_drv_set_level,
	.unset_level = dvfs_drv_unset_level,
	.dsp_get_info_by_id = dvfs_drv_dsp_get_info_by_level_id,
	.dsp_get_current_level = dvfs_drv_dsp_get_current_level,	
	.dsp_set_level = dvfs_drv_dsp_set_level,
	.dsp_unset_level = dvfs_drv_dsp_unset_level,
};

struct dvfs_level *dvfs_get_info_by_level_id(int level_id)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return NULL;
	}

	return get_info(dvfs_dev, level_id);
}

int dvfs_get_current_level(void)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return -1;
	}

	return get_current_level(dvfs_dev);
}

int dvfs_set_level(int level_id, const char *user_info)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return -1;
	}

	return set_dvfs_level(dvfs_dev, level_id, user_info);
}

int dvfs_unset_level(int level_id, const char *user_info)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return -1;
	}

	return unset_dvfs_level(dvfs_dev, level_id, user_info);
}

int dvfs_get_limit_vdd_volt(void)
{
	return dvfs_get_optimal_volt(0, DVFS_TYPE_CPU);
}

struct dvfs_level *dsp_dvfs_get_info_by_level_id(int level_id)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return NULL;
	}

	return dsp_get_info(dvfs_dev, level_id);
}

int dsp_dvfs_get_current_level(void)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return -1;
	}

	return dsp_get_current_level(dvfs_dev);
}

int dsp_dvfs_set_level(int level_id, const char *user_info)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return -1;
	}

	return dsp_set_dvfs_level(dvfs_dev, level_id, user_info);
}

int dsp_dvfs_unset_level(int level_id, const char *user_info)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return -1;
	}

	return dsp_unset_dvfs_level(dvfs_dev, level_id, user_info);
}

int dsp_dvfs_get_limit_vdd_volt(void)
{
	return dvfs_get_optimal_volt(0, DVFS_TYPE_DSP);
}

void dvfs_dump_freqvolt_table(void)
{
	const struct device *dvfs_dev;

	dvfs_dev = device_get_binding(DEVICE_DT_NAME(DVFSNODE));
	if(!dvfs_dev) {
		return ;
	}

	dvfs_dump_tbl(dvfs_dev);
}

static int dvfs_init(const struct device *dev)
{
	uint32_t cpu_rate_hz;
	struct dvfs_drv_data *data = dev->data;

	soc_freq_get_cpu_freq(&cpu_rate_hz);
	LOG_INF("default cpu freq:%dMHz vdd_cpu:%dmV vdd_true:%dmV",
		cpu_rate_hz/MHZ(1),
		soc_pmu_get_vdd_voltage(PMU_VDD_DET_SETBY_CPU),
		soc_pmu_get_vdd_voltage(PMU_VDD_DET_TO_ANALOG));

	memset(data, 0, sizeof(struct dvfs_drv_data));
	dvfs_set_freq_table(dev);

	k_sem_init(&data->lock, 1, 1);

	return 0;
}

#ifdef CONFIG_PM_DEVICE
int dvfs_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		LOG_INF("dvfs wakeup\n");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("dvfs sleep\n");
		break;
	case PM_DEVICE_ACTION_TURN_OFF:
		LOG_INF("dvfs turn off\n");
		break;
	case PM_DEVICE_ACTION_TURN_ON:
		LOG_INF("dvfs turn on\n");
		break;		

	default:
		ret = -EINVAL;
		break;
	}
	return 0;
}
#else
#define dvfs_pm_control 	NULL
#endif

/* dvfs driver data */
static struct dvfs_drv_data dvfs_drv_data0;

/* dvfs config data */
uint8_t dvfs_levelid_array[] = LEVELID_ARRAY;
uint8_t dsp_dvfs_levelid_array[] = DSP_LEVELID_ARRAY;
uint16_t dvfs_cpufreq_array[] = CPUFREQ_ARRAY;
uint16_t dvfs_dspfreq_array[] = DSPFREQ_ARRAY;

static const struct dvfs_config_data dvfs_config_data0 = {
	.cpu_level_cnt = DVFS_LEVEL_CNT,
	.cpu_levelid_array = dvfs_levelid_array,
	.cpufreq_array = dvfs_cpufreq_array,
	.dsp_level_cnt = DSP_DVFS_LEVEL_CNT,
	.dsp_levelid_array = dsp_dvfs_levelid_array,	
	.dspfreq_array = dvfs_dspfreq_array,
};

#if DT_NODE_HAS_STATUS(DVFSNODE, okay)
/* dvfs pm device define */
PM_DEVICE_DT_DEFINE(DVFSNODE, dvfs_pm_control);
/* dvfs DT device define */
DEVICE_DT_DEFINE(DVFSNODE, &dvfs_init, PM_DEVICE_DT_GET(DVFSNODE),
	    &dvfs_drv_data0, &dvfs_config_data0,
	    PRE_KERNEL_1, 22, &dvfs_driver_api);
#endif

