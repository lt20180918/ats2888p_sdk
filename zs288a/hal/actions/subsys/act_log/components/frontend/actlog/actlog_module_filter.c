/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actlog_frontend.h"

static int actlog_module_id_get(const char *name)
{
	uint32_t modules_cnt = actlog_module_num_get();
	const char *tmp_name;
	uint32_t i;

	for (i = 0U; i < modules_cnt; i++) {
		tmp_name = actlog_source_name_get(i);

		if (!tmp_name){
			return -ACTDBG_ERR_NOSYS;
		}

		if (strncmp(tmp_name, name, 64) == 0) {
			return i;
		}
	}
	return -ACTDBG_ERR_NOSYS;
}

void actlog_module_level_init(actlog_inst_t *log_inst)
{
	uint32_t i;
	uint8_t compile_level;

	uint32_t modules_cnt = actlog_module_num_get();

	uint32_t level_bytes = ACTDBG_ROUND_UP(modules_cnt, 2) >> 1;

	log_inst->module_level = (uint8_t *)actdbg_osal_malloc(level_bytes);

	if(!log_inst->module_level){
		return;
	}

	memset(log_inst->module_level, 0, level_bytes);

	for (i = 0; i < modules_cnt; i++) {
		compile_level = actlog_compiled_level_get(i);
		actlog_dynamic_level_set(log_inst, i, compile_level);
	}

}

uint32_t actlog_check_filter(uint8_t module_id, uint8_t level)
{
    uint8_t log_num;
    uint32_t cur_time;

	actlog_num_filter_t *filter;

	if (!actlog_inst.init_flag){
		return false;
	}

    if ((level > actlog_inst.level) || (module_id >= actlog_inst.module_cnt)) {
        return true;
    }

    if (level > actlog_dynamic_level_get(&actlog_inst, module_id)){
        return true;
    }

    filter = &actlog_inst.filter;

    if (!filter->enable || filter->id != module_id){
        return false;
    }

    if (filter->base_time == 0) {
        filter->base_time  = actdbg_osal_uptime_get_32();
    }

    cur_time = actdbg_osal_uptime_get_32();
    filter->line_num++;
    log_num = filter->line_num;

    if ((cur_time < filter->base_time) || ((cur_time - filter->base_time) >= filter->limit_time)) {
        filter->base_time = cur_time;
        filter->line_num = 0;
    } else {
        if (log_num > filter->max_line_num) {
            return true;
        }
    }

    return false;
}

int actlog_set_level_filter(const char *module_name, uint32_t dynamic_level)
{
    int  id;

	if (dynamic_level >= 5){
		CONFIG_ACTDBG_PRINTK("invalid level %d\n", dynamic_level);
		return -ACTDBG_ERR_INVAL;
	}

    if (strcmp(module_name, "all") == 0) {

        actlog_inst.level = dynamic_level;

    } else {

        id = actlog_module_id_get(module_name);

        /* no match tag name found */
        if (id < 0) {
            return -ACTDBG_ERR_INVAL;
        }

		actlog_dynamic_level_set(&actlog_inst, id, dynamic_level);
    }

    return 0;
}

int actlog_set_module_num_filter(const char *module_name, uint8_t enable, uint8_t max_log_num, uint16_t limit_time)
{
    int id;
	actlog_num_filter_t *filter;

	id = actlog_module_id_get(module_name);

	/* no match tag name found */
	if (id < 0) {
		return -ACTDBG_ERR_INVAL;
	}

    filter = &actlog_inst.filter;

	filter->id = id;
	filter->enable = enable;
	filter->limit_time = limit_time;
	filter->max_line_num = max_log_num;

	return 0;
}
