
#ifndef SRC_APPLICATION_DSP_CMD_CONSOLE_H_
#define SRC_APPLICATION_DSP_CMD_CONSOLE_H_

#include <stdint.h>
#include <dsp/app_cmd.h>

enum {
	DSP_CMD_CONSOLE_DSPLOAD = DSP_CMD_CONSOLE,	/* dsp load 	    : param1 1=start, 0=stop; param2 interval N ms */
	DSP_CMD_CONSOLE_MDW,			/* mem dump words   : param1 dsp address; param2 words count */
	DSP_CMD_CONSOLE_MDH,			/* mem dump halfs   : param1 dsp address; param2 halfs count */
	DSP_CMD_CONSOLE_MWW,			/* mem write 1 word : param1 dsp address; param2 word value */
	DSP_CMD_CONSOLE_MWH,			/* mem write 1 half : param1 dsp address; param2 half value */
	DSP_CMD_CONSOLE_RIN,			/* register in      : param1 dsp register address */
	DSP_CMD_CONSOLE_ROUT,			/* register out     : param1 dsp register address; param2 out value */
	DSP_CMD_CONSOLE_ENERGY,			/* energy log       : param1 1=start,0=stop; param2 enable bitmap */
	DSP_CMD_CONSOLE_DUMP_ASRC_REG,
	DSP_CMD_CONSOLE_MAX,
};

#endif /* SRC_APPLICATION_DSP_CMD_CONSOLE_H_ */
