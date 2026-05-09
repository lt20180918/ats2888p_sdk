
#ifndef __FUNC_PRE_PROCESS_H__
#define __FUNC_PRE_PROCESS_H__

#include <stdint.h>

typedef enum {
    PRE_PROC_CMD_PEQ_BYPASS = 0,
    PRE_PROC_CMD_PEQ_MAX = 19,
    
    PRE_PROC_CMD_AGC_BYPASS = 20,
    PRE_PROC_CMD_AGC_MAX = 29,
} func_pre_process_cmd_e;

#endif

