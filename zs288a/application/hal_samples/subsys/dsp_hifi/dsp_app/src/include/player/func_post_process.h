
#ifndef __FUNC_POST_PROCESS_H__
#define __FUNC_POST_PROCESS_H__

#include <stdint.h>

typedef enum {
    POST_PROC_CMD_PEQ_BYPASS = 0,
    POST_PROC_CMD_PEQ_MAX = 19,
    
    POST_PROC_CMD_AGC_BYPASS = 20,
    POST_PROC_CMD_AGC_MAX = 29,
} func_post_process_cmd_e;


#endif

