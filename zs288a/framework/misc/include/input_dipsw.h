#ifndef __INPUT_DIPSWITCH_H__
#define __INPUT_DIPSWITCH_H__

#ifndef CONFIG_SIMULATOR
#include <drivers/input/input_dev.h>
#endif



/** key press type */
typedef enum
{
    /** the max value of key type, it must be less than  MASK_KEY_UP*/
    DIPSW_NULL       			= 0,
    
   	DIPSW_SYSTEM_VOL			= DT_PROP(DIPSWITCHNODE, dipsw_system_vol),
   	DIPSW_MIC_VOL				= DT_PROP(DIPSWITCHNODE, dipsw_mic_vol),
   	DIPSW_GUITAR_VOL			= DT_PROP(DIPSWITCHNODE, dipsw_guitar_vol),
   	DIPSW_MIC_RVB 				= DT_PROP(DIPSWITCHNODE, dipsw_mic_rvb),
   	DIPSW_MIC_BL				= DT_PROP(DIPSWITCHNODE, dipsw_mic_bl),
   	DIPSW_MIC_HL				= DT_PROP(DIPSWITCHNODE, dipsw_mic_hl),
   	
}dipsw_value_e;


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

int input_dipsw_init(event_trigger event_cb);

int input_dipsw_deinit(void);



#endif

