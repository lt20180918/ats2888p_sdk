/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <fw_version.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <srv_manager.h>
#include <app_manager.h>
#include <hotplug_manager.h>
#include <sys_standby.h>
#include <power_manager.h>
#include <property_manager.h>
#include "app_defines.h"
#include <sys_manager.h>
#include <soc_pm.h>
#include "ui_event.h"
#include <stream.h>
#include <tts_manager.h>
#include "tool_app.h"
#include <bt_manager.h>
#include <drivers/pmu.h>
#ifdef CONFIG_FS_MANAGER
#include <fs_manager.h>
#endif
#include <audio_system.h>
#include <sys_monitor.h>
#include <power_manager.h>
#include <property_manager.h>
#include <media_service.h>
#include <bt_player.h>
#include <soc_atp.h>
#include "main.h"

#ifdef CONFIG_DVFS
#include "drivers/dvfs.h"
#endif

#define PMUSVCCNODE	DT_NODELABEL(pmusvcc)

static void _get_power_on_reason(void)
{
	struct device *pmu_dev = (struct device *)DEVICE_DT_GET_OR_NULL(PMUSVCCNODE);
	if (!pmu_dev || !device_is_ready(pmu_dev))
	{
		SYS_LOG_ERR("dev not ready\n");
		return;
	}
	main_context_t *main_context = get_main_context();

	uint32_t power_on_reason = pmusvcc_get_wakeup_source(pmu_dev);
	SYS_LOG_INF("power on reason: %u\n", power_on_reason);

	
	if(power_on_reason & (WAKE_PD_ONOFF_L_PD | WAKE_PD_WD_RST_PD | WAKE_PD_DC5VIN_PD | WAKE_PD_ONOFF_RESET))
	{
		main_context->next_scene = SCENE_NORMAL;
		SYS_LOG_INF("POWER ON TO NORMAL SCENE\n");
	}
	else
	{
		SYS_LOG_ERR("error: unexpected power on reason\n");
		main_context->next_scene = SCENE_NORMAL;
	}
	
}


/*CONFIG_ACTIONS_ATT*/

void system_init(void)
{
	fw_version_dump_current();

	mem_manager_init();			

	property_manager_init();	
#ifdef CONFIG_FS_MANAGER
	fs_manager_init();			
#endif
	msg_manager_init();

	srv_manager_init();

	app_manager_init();

	media_service_init();

	sys_monitor_init();

	aduio_system_init();

	tts_manager_init(NULL);
	
	hotplug_manager_init();

#ifdef CONFIG_DC5V_UART
	system_dc5v_uart_init();
#endif

	wakelock_init();

	sys_monitor_start();

	input_init();
    
#ifdef CONFIG_SEG_LED
	ui_process_init();
#endif
	system_audio_policy_init();

#ifdef CONFIG_POWER
	if(!power_manager_init())
	{
	#ifdef CONFIG_MINI_CHARGER
		charger_mode_check();
	#endif
	}
#endif

	_get_power_on_reason();

	//disable rng module to save power
	//soc_atp_otp_rng_disable();

	main_context_t *main_context = get_main_context();

	if(SCENE_NORMAL == main_context->next_scene){
		tts_event_notify(TTS_EVENT_START_PLAY_TTS, "pwr_on.act", false);
		launch_btplayer();
	}

#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
	dvfs_set_level(DVFS_LEVEL_SYS, "main");
#endif

/*ESD + WDT_MODE_RESET*/

}

