#include "main.h"
#include <bt_player.h>
#include <power_manager.h>
#include <soc_pm.h>
#include <sys_event.h>
#include <drivers/power_supply.h>

static bool terminating = false;

static void exit_charger_mode(void)
{
	terminating = true;
}

int charger_mode_check(void)
{
	struct app_msg msg = {0};
	int result = 0;

	if(!poewr_manager_is_low_power()){
		SYS_LOG_INF("bat is not lowpower, exit mini charger. \n");
        return 0;
	}
	
	if (!power_manager_get_dc5v_status()) {
		SYS_LOG_INF("battery critical, dc5v not pluged in, power off.\n");
		sys_pm_poweroff();
	}

	SYS_LOG_INF("enter mini charger mode.\n");

	sys_wakelock_lock(STANDBY_NORMAL);
	
	while (!terminating)  /*作为main的消息循环*/
	{
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			switch (msg.type) 
			{
			    case MSG_BAT_CHARGE_EVENT:
				case MSG_SYS_EVENT:
		    	{
			    	if (msg.cmd == SYS_EVENT_DC5V_OUT) {
						SYS_LOG_INF("mini charger: dc5v out, power off\n");
			            sys_pm_poweroff();
	                }
	                if (msg.cmd == SYS_EVENT_EXIT_MINI_CHARGE) {
	                    SYS_LOG_INF("exiting mini charger mode. \n");
	                    exit_charger_mode();
	                }
	                break;
				}
				
				default:
					continue;
			}
			if (msg.callback != NULL)
				msg.callback(&msg, result, NULL);
		}
		thread_timer_handle_expired();
	}

#ifdef CONFIG_SYS_WAKELOCK
	sys_wake_lock(FULL_WAKE_LOCK);
#endif
	SYS_LOG_INF("exit mini charger and reboot...\n");

	sys_pm_reboot(0);

	return 0;
}
