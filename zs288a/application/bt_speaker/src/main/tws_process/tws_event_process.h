#ifndef TWS_EVENT_PROCESS_H
#define TWS_EVENT_PROCESS_H
#include <os_common_api.h>

#ifndef BIT
#define BIT(n)  (1UL << (n))
#endif

typedef enum{
	TWS_MSG_ROLE_SWITCH = 1,
	TWS_MSG_ROLE_VERIFIED,
}tws_msg_e;

typedef enum{
	PASSIVE_DISCONNECT,
	ACTIVE_DISCONNECT,
}disconnect_flag_e;

typedef enum{	
	TWS_PRIORITY_NONE = 0,
	/*lowest priority*/
	TWS_PRIORITY_1 = BIT(0),
	TWS_PRIORITY_2 = BIT(1),
	TWS_PRIORITY_3 = BIT(2),
	TWS_PRIORITY_4 = BIT(3),
	TWS_PRIORITY_5 = BIT(4),
	TWS_PRIORITY_6 = BIT(5),    //mic inserted
	TWS_PRIORITY_7 = BIT(6),    //playing
	TWS_PRIORITY_8 = BIT(7),    //bt connected
	/*highest priority*/
	
}tws_priority_e;

/*
This enum is used to strictly control tws state switch.

TWS_STATE_PRIMARY_1: nothing to do here, just waiting for remote_priority from counterpart
TWS_STATE_PRIMARY_2: accodring to local & remote priority, deciding whether conduct role switch or role verify
TWS_STATE_PRIMARY_3: conducting role switch or role verify

TWS_STATE_SECONDARY_1: sending local priority to counterpary
TWS_STATE_SECONDARY_2: conducting role switch or role verify according to the instruction from counterpary

TWS_STATE_ACTIVE_DISCONNECTING: invoke btplayer_tws_disconnect() actively, a TWS_DISCONNECTED event will then come from bt_manager.
*/
typedef enum{
	TWS_STATE_DISCONNECTED,
	TWS_STATE_ACTIVE_DISCONNECTING,
	TWS_STATE_PASSIVE_DISCONNECTING,

	TWS_STATE_CONNECTED,
	TWS_STATE_PENDING_CONNECTED,
		
	TWS_STATE_PRIMARY_1,
	TWS_STATE_PRIMARY_2,
	TWS_STATE_PRIMARY_3,
	
	TWS_STATE_SECONDARY_1,
	TWS_STATE_SECONDARY_2,

	TWS_STATE_ROLE_SWITCH,

	TWS_STATE_MONITOR_RESETTING,

	TWS_STAGE_MAX,
}tws_state_e;

typedef struct{
	uint8_t tws_role;
	uint8_t local_priority;
	uint8_t remote_priority;
	uint8_t tws_state;
	uint8_t auracast_flag;

	/*in ms*/
	uint16_t connection_time_limit;
	uint16_t tts_check_period;
	struct thread_timer monitor_timer;
	struct thread_timer tts_check_timer;
}tws_status_t;

typedef struct{
	uint8_t type;
	uint8_t cmd;
	int value;
}
//__attribute__((aligned(1)));
__attribute__((packed))
tws_sync_input_t;


int tws_event_notify(uint8_t msg_cmd, char *ptr, uint8_t size);
void tws_reconnect_process(void);
void tws_disconnect_process(int flag);
void tws_event_process(struct app_msg *msg);
bool tws_sync_control(struct app_msg *msg);
int tws_get_state(void);
int tws_handle_auracast(int event);







#endif
