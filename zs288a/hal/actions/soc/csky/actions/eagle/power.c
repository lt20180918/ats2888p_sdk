/*
 * Copyright (c) 2017 Intel Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/pm/pm.h>
#include <soc.h>
//#include <zephyr/arch/arm/aarch32/cortex_m/cmsis.h>


static inline bool pm_is_sleep_state(enum pm_state state)
{
    bool ret = true;

    switch (state) {
    case PM_STATE_RUNTIME_IDLE:
        __fallthrough;
    case PM_STATE_SUSPEND_TO_IDLE:
        __fallthrough;
    case PM_STATE_STANDBY:
        break;
    default:
        ret = false;
        break;
    }

    return ret;
}


/* Invoke Low Power/System Off specific Tasks */
void pm_state_set(enum pm_state state, uint8_t substate_id)
{
    ARG_UNUSED(substate_id);
	
	if(!pm_is_sleep_state(state)) {
		soc_enter_deep_sleep();
	} else {
		soc_enter_light_sleep();
	}
}

/* Handle SOC specific activity after Low Power Mode Exit */
void pm_state_exit_post_ops(enum pm_state state, uint8_t substate_id)
{
	//irq_unlock(0);	
	__asm__ volatile ("psrset  ie"); //irq enable
}
