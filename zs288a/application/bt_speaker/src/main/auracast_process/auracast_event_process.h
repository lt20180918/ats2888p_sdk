#ifndef AURACAST_EVENT_PROCESS_H
#define AURACAST_EVENT_PROCESS_H

#ifndef BIT
#define BIT(n)  (1UL << (n))
#endif
	
typedef enum {
	AURACAST_EVENT_NONE,
	AURACAST_EVENT_ACTIVATE,
	AURACAST_EVENT_DEACTIVATE,
}auracast_evet_e;

typedef enum {
	AURACAST_STATE_DEACTIVE = 0,
 	AURACAST_STATE_ACTIVE,
}auracast_state_e;


typedef struct{
	uint8_t auracast_state;
	uint8_t auracast_role;	
}auracast_context_t;



void auracast_activate(void);
void auracast_deactivate(void);

int auracast_get_state(void);
int auracast_handle_tws(void);

#endif
