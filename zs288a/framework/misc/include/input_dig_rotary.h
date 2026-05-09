#ifndef __INPUT_DIG_ROTARY_H__
#define __INPUT_DIG_ROTARY_H__


#ifndef CONFIG_SIMULATOR
#include <drivers/input/input_dev.h>
#endif


typedef enum
{
	DIG_KNOB_NULL 			= 0x0,
	DIG_KNOB_INCREASE 		= 0x1,
	DIG_KNOB_DECREASE		= 0x2,
	DIG_KNOB_RELEASE   		= 0x4
}dig_knob_value_e;



typedef void (*event_trigger)(uint16_t key_code, uint32_t key_type);

/**
 * @brief input keypad init funcion
 *
 * This routine calls init input manager ,called by main
 *
 * @param event_cb when keyevent report ,this callback called before
 * key event dispatch.
 *
 * @return true if invoked succsess.
 * @return false if invoked failed.
 */

int input_dig_rotary_init(event_trigger event_cb);

int input_dig_rotary_deinit(void);



#endif
