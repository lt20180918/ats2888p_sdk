/*
 * Copyright (c) 2018 Intel Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/kernel.h>
#include <zephyr/pm/pm.h>
#include <zephyr/pm/policy.h>


static struct pm_state_info  g_pm_stat_info = {
	.state = PM_STATE_ACTIVE,
	.substate_id = 0,
	.min_residency_us = 0,
};

static volatile bool b_enter_sleep;

#if 0
static void _sys_pm_enter_sleep(int deep)
{
#if defined(CONFIG_PM_DIRECT_FORCE_MODE) 
	struct pm_state_info  pm_stat;
	if(deep) {
		pm_stat.state = PM_STATE_SUSPEND_TO_RAM;
		pm_power_state_force(pm_stat);
	}else{
		pm_stat.state = PM_STATE_STANDBY;
		pm_power_state_force(pm_stat);
	}
#endif
}
#endif

void sys_pm_enter_deep_sleep(void)
{
	printk("enter deep sleep\n");
	b_enter_sleep = true;
}

#if 0
void sys_pm_enter_light_sleep(void)
{
	_sys_pm_enter_sleep(0);
}
#endif



const struct pm_state_info *pm_policy_next_state(uint8_t cpu, int32_t ticks)
{
	ARG_UNUSED(cpu);

	if(b_enter_sleep){
		b_enter_sleep = false;
		g_pm_stat_info.state = PM_STATE_SUSPEND_TO_RAM;
		printk("deep sleep, ticks=%d\n", ticks);
	}else{
		g_pm_stat_info.state = PM_STATE_ACTIVE;
	}
	return &g_pm_stat_info;
}

#if 0
bool pm_policy_low_power_devices(enum pm_state state)
{
	return pm_is_sleep_state(state);
}
#endif

