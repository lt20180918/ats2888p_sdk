#ifndef MONKEY_TEST_PRIVATE_H
#define MONKEY_TEST_PRIVATE_H

#include "monkey_test.h"

//#define MONKEY_TEST_KEY

#ifdef CONFIG_DVFS
#include <drivers/dvfs.h>
#define MONKEY_TEST_DVFS                  1
#ifdef MONKEY_TEST_DVFS
#define DVFS_LEVEL_CHANGE_INTERVAL      1000
const static uint8_t dvfs_level_table[] = {DVFS_LEVEL_S2, DVFS_LEVEL_SYS, DVFS_LEVEL_NORMAL, DVFS_LEVEL_PERFORMANCE, DVFS_LEVEL_MID_PERFORMANCE, DVFS_LEVEL_HIGH_PERFORMANCE};
#endif
#endif


#define CONFIG_MONKEY_WORK_Q_STACK_SIZE 1280
#define INPUT_EVENT_INTERVAL 			100
#define MAX_POINTER_TRAVEL 				10
#define STEP_LENGTH                     20

/** onoff key short up*/
#define DEFAULT_KEY_EVENT 				0x4000001

K_THREAD_STACK_DEFINE(monkey_work_q_stack, CONFIG_MONKEY_WORK_Q_STACK_SIZE);

enum MONKEY_INPUT_TYPE {
	MONKEY_KEY = 0,
	MONKEY_TP,
	MONKEY_REMIND,
	

	NUM_MONKEY_INPUTS,
};

enum monkey_input_key_code
{
	MONKEY_KEY_MODE,
	MONKEY_KEY_PAIR,
	MONKEY_KEY_TWS,
	MONKEY_KEY_ACAST,
	MONKEY_KEY_PREV,
	MONEKY_KEY_NEXT,
	MONKEY_KEY_PLAY,
	MONKEY_KEY_REC,
	MONKEY_KEY_LIVE,
	MONEKY_KEY_CODE_NUM,
};

enum monkey_input_key_type
{
	MONKEY_KEY_SHORT_UP,
	MONKEY_KEY_LONG_DOWN,
	MONEKY_KEY_TYPE_NUM,
};

typedef struct{
	int key_enum;
	int key_property;
}monkey_key_map_t;

typedef enum
{
	INPUT_EVENT_KEY = 0,
	INPUT_EVENT_DIG_ROTARY_KNOB,
	INPUT_EVENT_ANA_ROTARY_KNOB,
	INPUT_EVENT_DIPSWITCH,
}input_event_e;

struct monkey_input {
	uint8_t event : 7;
	uint8_t finished : 1;
	uint8_t interval;
	uint8_t step;
} monkey_input_t;

struct monkey_context_t {
	uint16_t monkey_start:1;
#ifdef MONKEY_TEST_DVFS
	uint16_t dvfs_level;
	uint16_t dvfs_level_change_interval;
#endif
	struct monkey_input inputs[NUM_MONKEY_INPUTS];
	struct k_work_q monkey_work_q;
	struct k_work_delayable monkey_work;
	/* Mbedtls */
	//mbedtls_entropy_context entropy;
	//mbedtls_ctr_drbg_context ctr_drbg;
	
} monkey_context;

enum MONKEY_TYPE {
	KEY_EVENT = 0,
	DRAG_DOWN,
	DRAG_UP,
	DRAG_LEFT,
	DRAG_RIGHT,
	CLICK,
	REMIND_EVENT,

	NUM_MONKEY_TYPES,
};


#endif