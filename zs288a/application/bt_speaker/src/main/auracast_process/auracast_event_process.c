#include "../main.h"
#include <bt_player.h>
#include <hotplug_manager.h>
#include "auracast_event_process.h"

extern int hotplug_get_usb_device_state(void);

static auracast_context_t auracast_context = {0};



void auracast_activate(void)
{
	if(AURACAST_STATE_DEACTIVE != auracast_context.auracast_state) {
		return;
	}

	if(tws_handle_auracast(AURACAST_EVENT_ACTIVATE)) {
		SYS_LOG_INF("tws still running, abandon auracast activation\n");
		return;
	}

	SYS_LOG_INF("active auracast\n");
#ifdef CONFIG_SUPPORT_UAC_MIX
	if(hotplug_get_usb_device_state()) {	// tws mode, add usound
		mode_list_insert_mode(BTPLAYER_MODE_USOUND);
	}
#endif
	auracast_context.auracast_state = AURACAST_STATE_ACTIVE;
	btplayer_auracast_enter(BTPLAYER_AURACAST_ROLE_NONE);
	tts_event_notify(TTS_EVENT_START_PLAY_TTS, "aura_in.act", false);
	ui_event_notify(SEGLED_EVENT_DISPLAY_STRING, btplayer_get_mode());
	ui_event_notify(SEGLED_EVENT_DISPLAY_ICON, btplayer_get_mode());
 }

void auracast_deactivate(void)
{
	if(AURACAST_STATE_ACTIVE != auracast_context.auracast_state) {
		return;
	}

	SYS_LOG_INF("deactive auracast\n");
	tws_handle_auracast(AURACAST_EVENT_DEACTIVATE);

	auracast_context.auracast_state = AURACAST_STATE_DEACTIVE;
	btplayer_auracast_exit();
	
	tts_event_notify(TTS_EVENT_START_PLAY_TTS, "aura_out.act", false);
#ifdef CONFIG_SUPPORT_UAC_MIX
	if(hotplug_get_usb_device_state()) {	// single mode, usound mix(live)
		mode_list_remove_mode(BTPLAYER_MODE_USOUND);
		if(BTPLAYER_MODE_USOUND == btplayer_get_mode()) {
			btplayer_set_mode(BTPLAYER_MODE_BR_MUSIC);
		}
		btplayer_live_media_restart();
	}
#endif
	ui_event_notify(SEGLED_EVENT_DISPLAY_STRING, btplayer_get_mode());
	ui_event_notify(SEGLED_EVENT_DISPLAY_ICON, btplayer_get_mode());
}

int auracast_get_state(void)
{
	return auracast_context.auracast_state;
}

int  auracast_handle_tws(void)
{
	int times = 10;
	if(AURACAST_STATE_DEACTIVE != auracast_get_state()) {
 		auracast_deactivate();
		while (btplayer_auracast_get_role() != BTPLAYER_AURACAST_ROLE_NONE){
			if(times-- < 0){
				break;
			}
			os_sleep(10);
		}
		SYS_LOG_INF("auracast  running:%d \n", btplayer_auracast_get_role());	
	}

	return 0;
}
