#ifndef __INPUT_ANA_ROTARY_H__
#define __INPUT_ANA_ROTARY_H__


#ifndef CONFIG_SIMULATOR
#include <drivers/input/input_dev.h>
#endif

#define PROP(prop)		DT_PROP(ANAROTARYNODE, prop)
#define ANAROTARY_CODE_ARRAY	PROP(rotary_code_array)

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

int input_ana_rotary_init(event_trigger event_cb);

int input_ana_rotary_deinit(void);



#endif
