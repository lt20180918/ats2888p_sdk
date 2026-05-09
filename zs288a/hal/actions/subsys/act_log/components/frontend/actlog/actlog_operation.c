#include "actlog_frontend.h"
#include "actdbg_operation.h"

static void actlog_dump_runtime_info(actlog_inst_t *actlog_inst)
{
	uint32_t i;

	uint32_t level;

    actlog_inst_t *log_inst = actlog_inst;

	CONFIG_ACTDBG_PRINTK("module cnt %d level %d\n", log_inst->module_cnt, log_inst->level);
	CONFIG_ACTDBG_PRINTK("drop cnt %d err cnt %d\n", log_inst->drop_cnt, log_inst->err_cnt);
	CONFIG_ACTDBG_PRINTK("rbuf size %d\n", actdbg_rb_size_get(&log_inst->handle->fr_rb));
	CONFIG_ACTDBG_PRINTK("out mode %d\n", log_inst->handle->output_mode);

	CONFIG_ACTDBG_PRINTK("filter %s enable:%d log num %d limit time %d\n", actlog_source_name_get(log_inst->filter.id),\
		log_inst->filter.enable, log_inst->filter.max_line_num, log_inst->filter.limit_time);

	for(i = 0; i < log_inst->module_cnt; i++){
		level = actlog_dynamic_level_get(log_inst, i);
		if (level >= ARRAY_SIZE(act_loglevel_info)){
			level = ARRAY_SIZE(act_loglevel_info) - 1;
		}
		CONFIG_ACTDBG_PRINTK("%s level:%c\n", actlog_source_name_get(i), act_loglevel_info[level]);
	}

}

int actlog_set_level(size_t argc, char **argv)
{
#if defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT) && !defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER)
    CONFIG_ACTDBG_PRINTK("Current mode no support set level\n");
    return 0;
#endif
    int ret = 0;
    if (argc < 3) {
        CONFIG_ACTDBG_PRINTK("usage: level module_name/all 0-4 \n");
        goto err_ret;
    }

    uint32_t level = strtoul(argv[2], NULL, 16);

    ret = actlog_set_level_filter(argv[1], level);
    
    if (ret == 0) {
        CONFIG_ACTDBG_PRINTK("Set actlog module %s level %d ret %d\n", argv[1], level, ret);
    } else {
        err_ret:
        CONFIG_ACTDBG_PRINTK("Failed to set level: %d\n", ret);
    }

    return 0;
}

int actlog_set_num(size_t argc, char **argv)
{
#if defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT) && !defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER)
    CONFIG_ACTDBG_PRINTK("Current mode no support set num\n");
    return 0;
#endif
    int ret = 0;

    if (argc < 5) {
        CONFIG_ACTDBG_PRINTK("usage: num module_name 0/1 lognum(0-255) limit_time(0-65535)ms\n");
        goto err_ret;
    }

    uint8_t enable = strtoul(argv[2], NULL, 10);

    uint8_t log_num = strtoul(argv[3], NULL, 10);

    uint16_t limit_time = strtoul(argv[4], NULL, 10);

    ret = actlog_set_module_num_filter(argv[1], enable, log_num, limit_time);
    if (ret == 0) {
        CONFIG_ACTDBG_PRINTK("Set actlog module %s enable %d max num %d time %d ret %d\n", argv[1], enable, log_num, limit_time, ret);
    } else {
        err_ret:
        CONFIG_ACTDBG_PRINTK("Failed to set num: %d\n", ret);
    }

    return 0;
}

int actlog_get_info(size_t argc, char **argv)
{
    actlog_dump_runtime_info(&actlog_inst);

    return 0;

}

extern void actlog_test(uint32_t delay, uint32_t max_count);
int actlog_selftest(size_t argc, char **argv)
{
#if defined(CONFIG_ACTLOG_TEST)
    uint32_t delay, max_count;
    if (argc < 3) {
		CONFIG_ACTDBG_PRINTK("set default delay and max_count\n");
        CONFIG_ACTDBG_PRINTK("usage: test delay(0-100000ms) max_count(1-4294967295)\n");
        delay = 1000;
        max_count = 100;
		
	} else {
        delay = strtoul(argv[1], NULL, 10);
        max_count = strtoul(argv[2], NULL, 10);
    }

    actlog_test(delay, max_count);
#endif
    return 0;
}