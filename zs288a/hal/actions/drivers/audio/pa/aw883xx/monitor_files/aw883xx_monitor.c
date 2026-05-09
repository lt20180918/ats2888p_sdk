/*
* aw883xx_monitor.c aw883xx codec driver
*
* Copyright (c) 2021 AWINIC Technology CO., LTD
*
* Author: <zhaolei@awinic.com>
*
* This program is free software; you can redistribute  it and/or modify it
* under  the terms of  the GNU General	Public License as published by the
* Free Software Foundation;  either version 2 of the  License, or (at your
* option) any later version.
*/


#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aw883xx.h"
#include "aw883xx_monitor.h"
#include "aw883xx_base.h"
#include "aw883xx_device.h"


/*****************************************************
 * device monitor
 *****************************************************/
 #ifndef AW_SYS_BATTERY_ST
static int aw_monitor_get_chip_voltage(struct aw_device *aw_dev,
						unsigned int *vol)
{
	int ret = -1;
	uint16_t local_vol = 0;
	struct aw_voltage_desc *desc = &aw_dev->monitor_desc.voltage_desc;

	ret = aw_dev->ops.aw_reg_read(aw_dev, desc->reg, (uint16_t *)vol);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "read voltage failed!");
		return ret;
	}

	if (desc->int_bit == 0) {
		aw_dev_err(aw_dev->dev, "desc->int_bit:%d unsupported", desc->int_bit);
		return -EINVAL;
	}

	local_vol = ((*vol) * desc->vbat_range) / desc->int_bit;

	*vol = local_vol;

	aw_dev_info(aw_dev->dev, "chip voltage is %d", *vol);

	return 0;
}

static int aw_monitor_get_chip_temperature(struct aw_device *aw_dev, int *temp)
{
	int ret = -1;
	uint16_t reg_val = 0;
	uint16_t local_temp;
	struct aw_temperature_desc *desc =  &aw_dev->monitor_desc.temp_desc;

	ret = aw_dev->ops.aw_reg_read(aw_dev, desc->reg, &reg_val);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "get temperature failed!");
		return ret;
	}

	local_temp = reg_val;

	if (local_temp & (~desc->sign_mask)) {
		local_temp = local_temp | desc->neg_mask;
	}

	*temp = (int)((int16_t)local_temp);

	aw_dev_info(aw_dev->dev, "chip temperature = %d", *temp);
	return 0;
}
#endif

static int aw_monitor_get_system_temperature(struct aw_device *aw_dev, int *temp)
{
	/*awinic:add the method of obtaining system temperature*/
	aw_dev_info(aw_dev->dev, "system temperature cannot be obtained");
	return 0;
}

static int aw_monitor_set_system_temperature(struct aw_device *aw_dev, int sys_temp)
{
	int ret = -1;
	struct aw_dsp_monitor_desc *dsp_monitor_desc = &aw_dev->monitor_desc.dsp_monitor_desc;

	ret = aw_dev->ops.aw_dsp_write(aw_dev, dsp_monitor_desc->extn_temp_reg,
				sys_temp, dsp_monitor_desc->extn_temp_reg_type);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "set system temperature failed!");
		return ret;
	}

	return ret;
}

#ifdef AW_SYS_BATTERY_ST
static int aw_monitor_get_system_voltage(struct aw_device *aw_dev, unsigned int *vol)
{
	/*awinic:add the method of obtaining system temperature*/
	aw_dev_info(aw_dev->dev, "system temperature cannot be obtained");
}
#endif

static int aw_monitor_get_temperature(struct aw_device *aw_dev, int *temp)
{
#ifdef AW_SYS_BATTERY_ST
	return aw_monitor_get_system_temperature(aw_dev, temp);
#else
	return aw_monitor_get_chip_temperature(aw_dev, temp);
#endif
}

static int aw_monitor_get_voltage(struct aw_device *aw_dev, unsigned int *vol)
{
#ifdef AW_SYS_BATTERY_ST
	return aw_monitor_get_system_voltage(aw_dev, vol);
#else
	return aw_monitor_get_chip_voltage(aw_dev, vol);
#endif
}

static int aw_monitor_get_temp_and_vol(struct aw_device *aw_dev)
{
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;
	unsigned int voltage = 0;
	int current_temp = 0;
	int ret = -1;

	ret = aw_monitor_get_voltage(aw_dev, &voltage);
	if (ret < 0) {
		return ret;
	}

	ret = aw_monitor_get_temperature(aw_dev, &current_temp);
	if (ret < 0) {
		return ret;
	}

	monitor->vol_trace.sum_val += voltage;
	monitor->temp_trace.sum_val += current_temp;
	monitor->samp_count++;

	return 0;
}

static int aw_monitor_first_get_data_form_table(struct aw_device *aw_dev,
				struct aw_table_info table_info,
			struct aw_monitor_trace *data_trace)
{
	int i;

	if (table_info.aw_table == NULL) {
		aw_dev_err(aw_dev->dev, "table_info.aw_table is null");
		return -EINVAL;
	}

	for (i = 0; i < table_info.table_num; i++) {
		if (data_trace->sum_val >= table_info.aw_table[i].min_val) {
			memcpy(&data_trace->aw_table, &table_info.aw_table[i],
				sizeof(struct aw_table));
			break;
		}
	}
	return 0;
}

static int aw_monitor_trace_data_from_table(struct aw_device *aw_dev,
			struct aw_table_info table_info,
			struct aw_monitor_trace *data_trace)
{
	int i;

	if (table_info.aw_table == NULL) {
		aw_dev_err(aw_dev->dev, "table_info.aw_table is null");
		return -EINVAL;
	}

	for (i = 0; i < table_info.table_num; i++) {
		if (data_trace->sum_val >= table_info.aw_table[i].min_val &&
			data_trace->sum_val <= table_info.aw_table[i].max_val) {
			memcpy(&data_trace->aw_table, &table_info.aw_table[i],
				sizeof(struct aw_table));
			break;
		}
	}

	return 0;
}

static int aw_monitor_get_data_from_table(struct aw_device *aw_dev,
					struct aw_table_info table_info,
					struct aw_monitor_trace *data_trace,
					uint32_t aplha)
{
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;

	if (monitor->first_entry == AW_FIRST_ENTRY) {
		return aw_monitor_first_get_data_form_table(aw_dev,
						table_info, data_trace);
	} else {
		if (monitor->samp_count == 0) {
			aw_dev_err(aw_dev->dev, "monitor->samp_count:%d unsupported", monitor->samp_count);
			return -EINVAL;
		}

		data_trace->sum_val = data_trace->sum_val / monitor->samp_count;
		data_trace->sum_val = ((int32_t)aplha * data_trace->sum_val +
			(1000 - (int32_t)aplha) * data_trace->pre_val) / 1000;
		return aw_monitor_trace_data_from_table(aw_dev,
						table_info, data_trace);
	}
}

static int aw_monitor_get_data(struct aw_device *aw_dev)
{
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;
	struct aw_monitor_cfg *monitor_cfg = &monitor->monitor_cfg;
	struct aw_monitor_trace *vol_trace = &monitor->vol_trace;
	struct aw_monitor_trace *temp_trace = &monitor->temp_trace;
	int ret = -1;

	if (monitor_cfg->vol_switch) {
		ret = aw_monitor_get_data_from_table(aw_dev,
			monitor_cfg->vol_info, vol_trace,
			monitor_cfg->vol_aplha);
		if (ret < 0) {
			return ret;
		}
	} else {
		vol_trace->aw_table.ipeak = IPEAK_NONE;
		vol_trace->aw_table.gain = GAIN_NONE;
		vol_trace->aw_table.vmax = VMAX_NONE;
	}

	if (monitor_cfg->temp_switch) {
		ret = aw_monitor_get_data_from_table(aw_dev,
			monitor_cfg->temp_info, temp_trace,
			monitor_cfg->temp_aplha);
		if (ret < 0) {
			return ret;
		}
	} else {
		temp_trace->aw_table.ipeak = IPEAK_NONE;
		temp_trace->aw_table.gain = GAIN_NONE;
		temp_trace->aw_table.vmax = VMAX_NONE;
	}

	aw_dev_dbg(aw_dev->dev,
			"filter_vol:%d, vol: ipeak = 0x%x, gain = 0x%x, vmax = 0x%x",
			monitor->vol_trace.sum_val, vol_trace->aw_table.ipeak,
			vol_trace->aw_table.gain, vol_trace->aw_table.vmax);

	aw_dev_dbg(aw_dev->dev,
			"filter_temp:%d, temp: ipeak = 0x%x, gain = 0x%x, vmax = 0x%x",
			monitor->temp_trace.sum_val, temp_trace->aw_table.ipeak,
			temp_trace->aw_table.gain, temp_trace->aw_table.vmax);
	return 0;
}

static void aw_monitor_get_cfg(struct aw_device *aw_dev,
					struct aw_table *set_table)
{
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;
	struct aw_table *temp_data = &monitor->temp_trace.aw_table;
	struct aw_table *vol_data = &monitor->vol_trace.aw_table;

	if (temp_data->ipeak == IPEAK_NONE && vol_data->ipeak == IPEAK_NONE) {
		memcpy(set_table, temp_data, sizeof(struct aw_table));
	} else if (temp_data->ipeak == IPEAK_NONE) {
		memcpy(set_table, vol_data, sizeof(struct aw_table));
	} else if (vol_data->ipeak == IPEAK_NONE) {
		memcpy(set_table, temp_data, sizeof(struct aw_table));
	} else {
		if (monitor->monitor_cfg.logic_switch == AW_MON_LOGIC_OR) {
			set_table->ipeak = (temp_data->ipeak < vol_data->ipeak ?
					temp_data->ipeak : vol_data->ipeak);
			set_table->gain = (temp_data->gain < vol_data->gain ?
					vol_data->gain : temp_data->gain);
			set_table->vmax = (temp_data->vmax < vol_data->vmax ?
					vol_data->vmax : temp_data->vmax);
		} else {
			set_table->ipeak = (temp_data->ipeak < vol_data->ipeak ?
				vol_data->ipeak : temp_data->ipeak);
			set_table->gain = (temp_data->gain < vol_data->gain ?
					temp_data->gain : vol_data->gain);
			set_table->vmax = (temp_data->vmax < vol_data->vmax ?
					temp_data->vmax : vol_data->vmax);
		}
	}
}

static void aw_monitor_set_ipeak(struct aw_device *aw_dev,
				uint16_t ipeak)
{
	struct aw_monitor_cfg *monitor_cfg = &aw_dev->monitor_desc.monitor_cfg;
	uint16_t reg_val = 0;
	uint16_t read_reg_val;
	int ret = -1;
	struct aw_ipeak_desc *desc = &aw_dev->monitor_desc.ipeak_desc;

	if (ipeak == IPEAK_NONE || (!monitor_cfg->ipeak_switch)) {
		return;
	}

	ret = aw_dev->ops.aw_reg_read(aw_dev, desc->reg, &reg_val);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "read ipeak failed");
		return;
	}

	read_reg_val = reg_val;
	read_reg_val &= (~desc->mask);

	if (read_reg_val == ipeak) {
		aw_dev_dbg(aw_dev->dev, "ipeak = 0x%x, no change",
					read_reg_val);
		return;
	}
	reg_val &= desc->mask;
	read_reg_val = ipeak;
	reg_val |= read_reg_val;

	ret = aw_dev->ops.aw_reg_write(aw_dev, desc->reg, reg_val);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "write ipeak failed");
		return;
	}
	aw_dev_info(aw_dev->dev, "set reg val = 0x%x, ipeak = 0x%x",
				reg_val, ipeak);

}

static void aw_monitor_set_gain(struct aw_device *aw_dev, uint16_t gain)
{
	uint32_t monitor_vol = 0;
	uint32_t compared_vol = 0;
	int ret = -1;
	struct aw_monitor_cfg *monitor_cfg = &aw_dev->monitor_desc.monitor_cfg;
	struct aw_volume_desc *vol_desc = &aw_dev->volume_desc;

	if (gain == GAIN_NONE || (!monitor_cfg->gain_switch))
		return;

	monitor_vol = aw_dev->ops.aw_reg_val_to_db(gain);
	vol_desc->monitor_volume = monitor_vol;

	/*get smaller dB*/
	compared_vol = AW_GET_MAX_VALUE(vol_desc->ctl_volume,
		vol_desc->monitor_volume);

	ret = aw883xx_device_params(aw_dev, AW_DEV_VOLUME_PARAMS,
				(void *)&compared_vol, sizeof(compared_vol), AW_SET_DEV_PARAMS);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "write_params failed");
		return;
	}
	aw_dev_info(aw_dev->dev, "set volume: 0x%x", compared_vol);
}

static void aw_monitor_set_vmax(struct aw_device *aw_dev,
						uint32_t vmax)
{
	struct aw_monitor_cfg *monitor_cfg = &aw_dev->monitor_desc.monitor_cfg;
	struct aw_vmax_desc *desc = &aw_dev->monitor_desc.vmax_desc;
	uint16_t vmax_set;
	int ret = -1;
	bool status = false;

	if (vmax == VMAX_NONE || (!monitor_cfg->vmax_switch)) {
		return;
	}
	status = aw883xx_device_status(aw_dev, AW_DEV_PLL_WDT_STATUS, AW_GET_DEV_STATUS);
	if (!status) {
		aw_dev_err(aw_dev->dev, "pa status abnormal");
		return;
	}

	if ((vmax == aw_dev->monitor_desc.pre_vmax) &&
		(aw_dev->monitor_desc.first_entry != AW_FIRST_ENTRY)) {
		aw_dev_dbg(aw_dev->dev, "vmax = 0x%x, no change", vmax);
		return;
	}

	vmax_set = (uint16_t)((int16_t)vmax +
		(int16_t)desc->init_vmax);


	ret = aw_dev->ops.aw_dsp_write(aw_dev,
		desc->dsp_reg, vmax_set, desc->data_type);
	if (ret < 0) {
		return;
	}

	aw_dev_info(aw_dev->dev, "get monitor vmax = 0x%x, set vmax = 0x%x",
		vmax, vmax_set);
}

static void aw_monitor_check_sysint(struct aw_device *aw_dev)
{
	uint32_t sysint = 0;
	int ret = -1;
	struct aw_int_desc *desc = &aw_dev->int_desc;

	ret = aw883xx_device_params(aw_dev, AW_DEV_INT_PARAMS,
			(void *)&sysint, sizeof(sysint), AW_GET_DEV_PARAMS);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "read_params failed");
		return;
	}

	if (sysint & (desc->intst_mask)) {
		desc->sysint_st = sysint;
		aw_dev_err(aw_dev->dev, "check sysint fail, reg=0x%04x", sysint);
	}
}

static int aw_sw_monitor_process(struct aw_device *aw_dev)
{
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;
	struct aw_monitor_cfg *monitor_cfg = &monitor->monitor_cfg;
	struct aw_table set_table;
	int ret = -1;

	aw_dev_info(aw_dev->dev, "enter");

	if (aw883xx_cali_get_cali_status(&aw_dev->cali_desc)) {
		aw_dev_info(aw_dev->dev, "done nothing during calibration");
		return 0;
	}

	ret = aw_monitor_get_temp_and_vol(aw_dev);
	if (ret < 0) {
		return ret;
	}

	if (monitor->samp_count < monitor_cfg->monitor_count &&
		(monitor->first_entry == AW_NOT_FIRST_ENTRY)) {
		return 0;
	}

	ret = aw_monitor_get_data(aw_dev);
	if (ret < 0) {
		return ret;
	}

	aw_monitor_get_cfg(aw_dev, &set_table);

	aw_dev_dbg(aw_dev->dev,
		"set_ipeak = 0x%x, set_gain = 0x%x, set_vmax = 0x%x",
		set_table.ipeak, set_table.gain, set_table.vmax);

	aw_monitor_set_ipeak(aw_dev, set_table.ipeak);

	aw_monitor_set_gain(aw_dev, set_table.gain);

	aw_monitor_set_vmax(aw_dev, set_table.vmax);

	aw_monitor_check_sysint(aw_dev);

	monitor->samp_count = 0;
	monitor->temp_trace.pre_val = monitor->temp_trace.sum_val;
	monitor->temp_trace.sum_val = 0;

	monitor->vol_trace.pre_val = monitor->vol_trace.sum_val;
	monitor->vol_trace.sum_val = 0;

	if (monitor->first_entry == AW_FIRST_ENTRY) {
		monitor->first_entry = AW_NOT_FIRST_ENTRY;
	return 0;
	}

	return 0;
}

static int aw_sw_monitor_work_func(void *dev)
{
	int ret = -1;
	uint8_t hmute_st = 0;
	struct aw_device *aw_dev = dev;
	struct aw_monitor_cfg *monitor_cfg = &aw_dev->monitor_desc.monitor_cfg;
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;

	if ((aw_dev->profctrl_desc.cur_mode != AW_RCV_MODE) &&
		(monitor_cfg->monitor_status == AW_MON_CFG_OK) &&
		monitor_cfg->monitor_switch &&
		(monitor->monitor_start == AW_MON_START) &&
		(monitor->monitor_handle == AW_MONITOR_HANDLE_ON)) {
		ret = aw883xx_device_params(aw_dev, AW_DEV_HMUTE_PARAMS,
				(void *)&hmute_st, sizeof(hmute_st), AW_GET_DEV_PARAMS);
		if (ret < 0) {
			aw_dev_err(aw_dev->dev, "read_params failed");
			return ret;
		}

		if (hmute_st == AW_DEV_HMUTE_DISABLE) {
			ret = aw_sw_monitor_process(aw_dev);
			monitor->monitor_handle = AW_MONITOR_HANDLE_OFF;
		}
	}
	return ret;
}

static int aw_dsp_monitor_process(struct aw_device *aw_dev)
{
	int32_t sys_temp = 0;

	aw_monitor_get_system_temperature(aw_dev, &sys_temp);

	aw_monitor_set_system_temperature(aw_dev, sys_temp);

	return 0;
}

static void aw_dsp_monitor_work_func(struct aw_device *aw_dev)
{
	uint32_t hmute_st = 0;
	int ret = -1;
	struct aw_monitor_desc *monitor = &aw_dev->monitor_desc;

	if (monitor->dsp_temp_flag == AW_INTERNAL_TEMP) {
		aw_dev_dbg(aw_dev->dev, "Internal chip temperature used");
		return;
	}

	if ((monitor->monitor_start == AW_MON_START) &&
		(monitor->monitor_handle == AW_MONITOR_HANDLE_ON)) {
		ret = aw883xx_device_params(aw_dev, AW_DEV_HMUTE_PARAMS,
				(void *)&hmute_st, sizeof(hmute_st), AW_GET_DEV_PARAMS);
		if (ret < 0) {
			aw_dev_err(aw_dev->dev, "read_params failed");
			return;
		}

		if (hmute_st == AW_DEV_HMUTE_DISABLE) {
			aw_dsp_monitor_process(aw_dev);
			monitor->monitor_handle = AW_MONITOR_HANDLE_OFF;
		}
	}
}

int aw883xx_monitor_work_func(void *dev)
{
	struct aw_device *aw_dev = dev;
	struct aw_monitor_desc *monitor_desc = &aw_dev->monitor_desc;

	if (monitor_desc->dsp_monitor_en == AW_MONITOR_ENABLE) {
		aw_dev_info(aw_dev->dev, "dsp monitor is enable");
		aw_dsp_monitor_work_func(aw_dev);
		return 0;
	}

	if (monitor_desc->hw_monitor_en == AW_MONITOR_ENABLE) {
		aw_dev_info(aw_dev->dev, "hardware monitor is enable");
		monitor_desc->monitor_handle = AW_MONITOR_HANDLE_OFF;
		return 0;
	}

	aw_dev_info(aw_dev->dev, "sortware monitor is enable");
	aw_sw_monitor_work_func(dev);

	return 0;
}

static void aw_monitor_get_hw_monitor_st(struct aw_device *aw_dev)
{
	int ret = -1;
	uint16_t reg_data;
	struct aw_monitor_desc *monitor_desc = &aw_dev->monitor_desc;
	struct aw_hw_monitor_desc *hw_monitor_desc = &monitor_desc->hw_monitor_desc;

	if (hw_monitor_desc->reg == AW_REG_NONE) {
		return;
	}

	ret = aw_dev->ops.aw_reg_read(aw_dev, hw_monitor_desc->reg, &reg_data);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "read 0x%02x failed", hw_monitor_desc->reg);
		return;
	}

	if ((reg_data & (~hw_monitor_desc->bop_mask)) &&
			((reg_data & (~hw_monitor_desc->vol_mask)) ||
			(reg_data & (~hw_monitor_desc->ipeak_mask)))) {
		monitor_desc->hw_monitor_en = AW_MONITOR_ENABLE;
	} else {
		monitor_desc->hw_monitor_en = AW_MONITOR_DISABLE;
	}
}

static void aw_monitor_get_dsp_monitor_st(struct aw_device *aw_dev)
{
	int ret = -1;
	uint32_t temp_reg_value = 0;
	uint32_t volt_reg_value = 0;
	uint32_t dsp_volt_en = 0;
	uint32_t dsp_temp_en = 0;
	uint32_t extern_temp_en = 0;
	struct aw_monitor_desc *monitor_desc = &aw_dev->monitor_desc;
	struct aw_dsp_monitor_desc *dsp_monitor_desc = &monitor_desc->dsp_monitor_desc;

	if ((dsp_monitor_desc->dsp_temp_reg == AW_REG_NONE) ||
		(dsp_monitor_desc->dsp_volt_reg == AW_REG_NONE)) {
		return;
	}

	ret = aw_dev->ops.aw_dsp_read(aw_dev, dsp_monitor_desc->dsp_temp_reg,
			&temp_reg_value, dsp_monitor_desc->dsp_temp_reg_type);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "read 0x%04x failed", dsp_monitor_desc->dsp_temp_reg);
		return;
	}

	ret = aw_dev->ops.aw_dsp_read(aw_dev, dsp_monitor_desc->dsp_volt_reg,
			&volt_reg_value, dsp_monitor_desc->dsp_volt_reg_type);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "read 0x%04x failed", dsp_monitor_desc->dsp_temp_reg);
		return;
	}

	dsp_temp_en = temp_reg_value & (~dsp_monitor_desc->dsp_temp_en_mask);
	extern_temp_en = temp_reg_value & (~dsp_monitor_desc->extn_temp_en_mask);
	dsp_volt_en = volt_reg_value & (~dsp_monitor_desc->dsp_volt_en_mask);

	if (extern_temp_en) {
		monitor_desc->dsp_temp_flag = AW_EXTERNAL_TEMP;
	} else {
		monitor_desc->dsp_temp_flag = AW_INTERNAL_TEMP;
	}

	if (dsp_temp_en || dsp_volt_en) {
		monitor_desc->dsp_monitor_en = AW_MONITOR_ENABLE;
	} else {
		monitor_desc->dsp_monitor_en = AW_MONITOR_DISABLE;
	}
}

static void aw_monitor_set_init_vmax(struct aw_device *aw_dev)
{
	int ret = -1;
	struct aw_vmax_desc *desc = &aw_dev->monitor_desc.vmax_desc;

	ret = aw_dev->ops.aw_dsp_write(aw_dev, desc->dsp_reg, desc->init_vmax, desc->data_type);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "set vmax failed");
		return;
	}
}

static void aw_monitor_get_init_vmax(struct aw_device *aw_dev)
{
	int ret = -1;
	unsigned int vmax = 0;
	struct aw_vmax_desc *desc = &aw_dev->monitor_desc.vmax_desc;

	ret = aw_dev->ops.aw_dsp_read(aw_dev, desc->dsp_reg, &vmax, desc->data_type);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "get vmax failed");
		return;
	}

	desc->init_vmax = vmax;
	aw_dev_info(aw_dev->dev, "get init vmax:0x%x",
			desc->init_vmax);
}

void aw883xx_monitor_update_st(void *dev, monitor_update_t type)
{
	struct aw_device *aw_dev = dev;

	switch (type) {
	case AW_GET_INIT_VMAX:
		aw_monitor_get_init_vmax(aw_dev);
		break;
	case AW_SET_INIT_VMAX:
		aw_monitor_set_init_vmax(aw_dev);
		break;
	case AW_DSP_MONITOR_ST:
		aw_monitor_get_dsp_monitor_st(aw_dev);
		break;
	case AW_HW_MONITOR_ST:
		aw_monitor_get_hw_monitor_st(aw_dev);
		break;
	default:
		aw_dev_err(aw_dev->dev, "unsupported type:%d", type);
		return;
	}
}

void aw883xx_monitor_start(void *dev)
{
	struct aw_device *aw_dev = dev;
	struct aw_monitor_desc *monitor_desc = &aw_dev->monitor_desc;

	aw_dev_info(aw_dev->dev, "enter");

	monitor_desc->monitor_handle = AW_MONITOR_HANDLE_ON;
	monitor_desc->monitor_start = AW_MON_START;

	monitor_desc->first_entry = AW_FIRST_ENTRY;
	monitor_desc->samp_count = 0;
	monitor_desc->vol_trace.sum_val = 0;
	monitor_desc->temp_trace.sum_val = 0;

	aw883xx_monitor_work_func((void *)aw_dev);
}

void aw883xx_monitor_stop(void *dev)
{
	struct aw_device *aw_dev = dev;
	aw_dev_info(aw_dev->dev, "enter");

	aw_dev->monitor_desc.monitor_start = AW_MON_STOP;
}

/*****************************************************
* load monitor config
*****************************************************/
static int aw_monitor_param_check_sum(struct aw_device *aw_dev,
					uint8_t *data, uint32_t data_len)
{
	int i, check_sum = 0;
	struct aw_monitor_hdr_v_0_1_1 *monitor_hdr =
		(struct aw_monitor_hdr_v_0_1_1 *)data;

	if (data_len < sizeof(struct aw_monitor_hdr_v_0_1_1)) {
		aw_dev_err(aw_dev->dev,
			"data size smaller than hdr , please check monitor bin");
		return -ENOMEM;
	}

	for (i = 4 ; i < data_len; i++) {
		check_sum += (uint8_t)data[i];
	}

	if (monitor_hdr->check_sum != check_sum) {
		aw_dev_err(aw_dev->dev,
			"check_sum[%d] is not equal to actual check_sum[%d]",
				monitor_hdr->check_sum, check_sum);
		return -ENOMEM;
	}

	return 0;
}

static void aw_monitor_write_data_to_table(struct aw_device *aw_dev,
		struct aw_table_info *table_info, const uint8_t *offset_ptr)
{
	int i;

	for (i = 0; i < table_info->table_num * AW_TABLE_SIZE; i += AW_TABLE_SIZE) {
		table_info->aw_table[i / AW_TABLE_SIZE].min_val =
			AW_GET_16_DATA(offset_ptr[1 + i], offset_ptr[i]);
		table_info->aw_table[i / AW_TABLE_SIZE].max_val =
			AW_GET_16_DATA(offset_ptr[3 + i], offset_ptr[2 + i]);
		table_info->aw_table[i / AW_TABLE_SIZE].ipeak =
			AW_GET_16_DATA(offset_ptr[5 + i], offset_ptr[4 + i]);
		table_info->aw_table[i / AW_TABLE_SIZE].gain =
			AW_GET_16_DATA(offset_ptr[7 + i], offset_ptr[6 + i]);
		table_info->aw_table[i / AW_TABLE_SIZE].vmax =
			AW_GET_32_DATA(offset_ptr[11 + i], offset_ptr[10 + i],
				offset_ptr[9 + i], offset_ptr[8 + i]);
	}

	for (i = 0; i < table_info->table_num; i++) {
		aw_dev_info(aw_dev->dev,
			"min_val:%d, max_val:%d, ipeak:0x%x, gain:0x%x, vmax:0x%x",
			table_info->aw_table[i].min_val,
			table_info->aw_table[i].max_val,
			table_info->aw_table[i].ipeak,
			table_info->aw_table[i].gain,
			table_info->aw_table[i].vmax);
	}
}

static int aw_monitor_parse_vol_data_v_0_1_1(struct aw_device *aw_dev, uint8_t *data)
{
	struct aw_monitor_hdr_v_0_1_1 *monitor_hdr =
			(struct aw_monitor_hdr_v_0_1_1 *)data;
	struct aw_table_info *vol_info =
		&aw_dev->monitor_desc.monitor_cfg.vol_info;

	aw_dev_info(aw_dev->dev, "===parse vol start ===");
	if (vol_info->aw_table != NULL) {
		k_free(vol_info->aw_table);
		vol_info->aw_table = NULL;
	}

	vol_info->aw_table = k_calloc(monitor_hdr->vol_num, AW_TABLE_SIZE);
	if (vol_info->aw_table == NULL) {
		return -ENOMEM;
	}

	vol_info->table_num = monitor_hdr->vol_num;
	aw_monitor_write_data_to_table(aw_dev, vol_info,
		&data[monitor_hdr->vol_offset]);
	aw_dev_info(aw_dev->dev, "===parse vol end ===");
	return 0;
}

static int aw_monitor_parse_temp_data_v_0_1_1(struct aw_device *aw_dev, uint8_t *data)
{
	struct aw_monitor_hdr_v_0_1_1 *monitor_hdr =
			(struct aw_monitor_hdr_v_0_1_1 *)data;
	struct aw_table_info *temp_info =
		&aw_dev->monitor_desc.monitor_cfg.temp_info;

	aw_dev_info(aw_dev->dev, "===parse temp start ===");

	if (temp_info->aw_table != NULL) {
		k_free(temp_info->aw_table);
		temp_info->aw_table = NULL;
	}

	temp_info->aw_table = k_calloc(monitor_hdr->temp_num, AW_TABLE_SIZE);
	if (temp_info->aw_table == NULL) {
		return -ENOMEM;
	}

	temp_info->table_num = monitor_hdr->temp_num;
	aw_monitor_write_data_to_table(aw_dev, temp_info,
		&data[monitor_hdr->temp_offset]);
	aw_dev_info(aw_dev->dev, "===parse temp end ===");
	return 0;
}

static void aw_monitor_parse_hdr_v_0_1_1(struct aw_device *aw_dev, uint8_t *data)
{
	struct aw_monitor_hdr_v_0_1_1 *monitor_hdr =
			(struct aw_monitor_hdr_v_0_1_1 *)data;
	struct aw_monitor_cfg *monitor_cfg = &aw_dev->monitor_desc.monitor_cfg;

	monitor_cfg->monitor_switch =
		(monitor_hdr->enable_flag >> MONITOR_EN_BIT) & MONITOR_EN_MASK;
	monitor_cfg->monitor_time = monitor_hdr->monitor_time;
	monitor_cfg->monitor_count = monitor_hdr->monitor_count;
	monitor_cfg->ipeak_switch =
		(monitor_hdr->enable_flag >> MONITOR_IPEAK_EN_BIT) & MONITOR_EN_MASK;
	monitor_cfg->logic_switch =
		(monitor_hdr->enable_flag >> MONITOR_LOGIC_BIT) & MONITOR_EN_MASK;
	monitor_cfg->gain_switch =
		(monitor_hdr->enable_flag >> MONITOR_GAIN_EN_BIT) & MONITOR_EN_MASK;
	monitor_cfg->vmax_switch =
		(monitor_hdr->enable_flag >> MONITOR_VMAX_EN_BIT) & MONITOR_EN_MASK;
	monitor_cfg->temp_switch =
		(monitor_hdr->enable_flag >> MONITOR_TEMP_EN_BIT) & MONITOR_EN_MASK;
	monitor_cfg->temp_aplha = monitor_hdr->temp_aplha;
	monitor_cfg->vol_switch =
		(monitor_hdr->enable_flag >> MONITOR_VOL_EN_BIT) & MONITOR_EN_MASK;
	monitor_cfg->vol_aplha = monitor_hdr->vol_aplha;

	aw_dev_info(aw_dev->dev, "chip name:%s",
		monitor_hdr->chip_type);
	aw_dev_info(aw_dev->dev, "ui ver:0x%x",
		monitor_hdr->ui_ver);

	aw_dev_info(aw_dev->dev,
		"monitor_switch:%d, monitor_time:%d (ms), monitor_count:%d",
		monitor_cfg->monitor_switch, monitor_cfg->monitor_time,
		monitor_cfg->monitor_count);

	aw_dev_info(aw_dev->dev,
		"logic_switch:%d, ipeak_switch:%d, gain_switch:%d, vmax_switch:%d",
		monitor_cfg->logic_switch, monitor_cfg->ipeak_switch,
		monitor_cfg->gain_switch, monitor_cfg->vmax_switch);

	aw_dev_info(aw_dev->dev,
		"temp_switch:%d, temp_aplha:%d, vol_switch:%d, vol_aplha:%d",
		monitor_cfg->temp_switch, monitor_cfg->temp_aplha,
		monitor_cfg->vol_switch, monitor_cfg->vol_aplha);
}

static int aw_monitor_check_fw_v_0_1_1(struct aw_device *aw_dev,
					uint8_t *data, uint32_t data_len)
{
	struct aw_monitor_hdr_v_0_1_1 *monitor_hdr =
				(struct aw_monitor_hdr_v_0_1_1 *)data;
	int temp_size, vol_size;

	if (data_len < sizeof(struct aw_monitor_hdr_v_0_1_1)) {
		aw_dev_err(aw_dev->dev,
			"params size[%d] < struct aw_monitor_hdr size[%d]!",
			data_len, (int)sizeof(struct aw_monitor_hdr_v_0_1_1));
		return -ENOMEM;
	}

	if (monitor_hdr->temp_offset > data_len) {
		aw_dev_err(aw_dev->dev, "temp_offset[%d] overflow file size[%d]!",
			monitor_hdr->temp_offset, data_len);
		return -ENOMEM;
	}

	if (monitor_hdr->vol_offset > data_len) {
		aw_dev_err(aw_dev->dev, "vol_offset[%d] overflow file size[%d]!",
			monitor_hdr->vol_offset, data_len);
		return -ENOMEM;
	}

	temp_size = monitor_hdr->temp_num * monitor_hdr->single_temp_size;
	if (temp_size > data_len) {
		aw_dev_err(aw_dev->dev, "temp_size:[%d] overflow file size[%d]!",
			temp_size, data_len);
		return -ENOMEM;
	}

	vol_size = monitor_hdr->vol_num * monitor_hdr->single_vol_size;
	if (vol_size > data_len) {
		aw_dev_err(aw_dev->dev, "vol_size:[%d] overflow file size[%d]!",
			vol_size, data_len);
		return -ENOMEM;
	}

	return 0;
}

static int aw_monitor_parse_data_v_0_1_1(struct aw_device *aw_dev,
				uint8_t *data, uint32_t data_len)
{
	int ret = -1;
	struct aw_monitor_cfg *monitor_cfg = &aw_dev->monitor_desc.monitor_cfg;

	ret = aw_monitor_check_fw_v_0_1_1(aw_dev, data, data_len);
	if (ret < 0) {
		aw_dev_err(aw_dev->dev, "check monitor failed");
		return ret;
	}

	aw_monitor_parse_hdr_v_0_1_1(aw_dev, data);

	ret = aw_monitor_parse_temp_data_v_0_1_1(aw_dev, data);
	if (ret < 0) {
		return ret;
	}
	ret = aw_monitor_parse_vol_data_v_0_1_1(aw_dev, data);
	if (ret < 0) {
		if (monitor_cfg->temp_info.aw_table != NULL) {
			k_free(monitor_cfg->temp_info.aw_table);
			monitor_cfg->temp_info.aw_table = NULL;
			monitor_cfg->temp_info.table_num = 0;
		}
		return ret;
	}

	monitor_cfg->monitor_status = AW_MON_CFG_OK;
	return 0;
}

static int aw_monitor_parse_fw(struct aw_device *aw_dev)
{
	uint8_t *data = NULL;
	data = (uint8_t *)aw_dev->prof_info->monitor_data->data;
	uint32_t data_len = aw_dev->prof_info->monitor_data->len;
	struct aw_monitor_hdr_v_0_1_1 *monitor_hdr = NULL;
	int ret = -1;

	aw_dev_info(aw_dev->dev, "enter");
	if (data == NULL) {
		aw_dev_err(aw_dev->dev, "monitor data is NULL");
		return -EINVAL;
	}

	monitor_hdr = (struct aw_monitor_hdr_v_0_1_1 *)data;

	ret = aw_monitor_param_check_sum(aw_dev, data, data_len);
	if (ret < 0) {
		return ret;
	}

	aw_dev_info(aw_dev->dev, "monitor_ver=0x%x", monitor_hdr->monitor_ver);

	switch (monitor_hdr->monitor_ver) {
	case AW_MONITOR_HDR_VER_0_1_1:
		return aw_monitor_parse_data_v_0_1_1(aw_dev, data, data_len);
	default:
		aw_dev_err(aw_dev->dev, "cfg version:0x%x unsupported",
				monitor_hdr->monitor_ver);
		return -EINVAL;
	}
}

int aw883xx_monitor_init(void *dev)
{
	int ret= -1;
	struct aw_device *aw_dev = dev;

	aw_dev_info(aw_dev->dev, "enter");

	if (aw_dev->prof_info->monitor_data == NULL) {
		aw_dev_info(aw_dev->dev, "monitor data is NULL");
		return 0;
	}

	ret = aw_monitor_parse_fw(aw_dev);
	if (ret < 0) {
		aw_dev_info(aw_dev->dev, "monitor parse failed");
		return ret;
	}

	return 0;
}

void aw883xx_monitor_set_handle (void *dev)
{
	struct aw_device *aw_dev = dev;

	aw_dev->monitor_desc.monitor_handle = AW_MONITOR_HANDLE_ON;

	aw_dev_info(aw_dev->dev, "set_monitor_handle=%d", aw_dev->monitor_desc.monitor_handle);
}

void aw883xx_monitor_deinit(void *dev)
{
	struct aw_device *aw_dev = dev;
	struct aw_monitor_cfg *monitor_cfg =
				&aw_dev->monitor_desc.monitor_cfg;

	aw_dev->monitor_desc.monitor_start = AW_MON_STOP;
	monitor_cfg->monitor_status = AW_MON_CFG_ST;

	if (monitor_cfg->temp_info.aw_table != NULL) {
		k_free(monitor_cfg->temp_info.aw_table);
		monitor_cfg->temp_info.aw_table = NULL;
	}

	if (monitor_cfg->vol_info.aw_table != NULL) {
		k_free(monitor_cfg->vol_info.aw_table);
		monitor_cfg->vol_info.aw_table = NULL;
	}

	memset(monitor_cfg, 0, sizeof(struct aw_monitor_cfg));
}
