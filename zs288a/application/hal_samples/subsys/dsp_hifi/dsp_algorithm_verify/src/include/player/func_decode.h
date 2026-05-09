#ifndef __FUNC_DECODE_H__
#define __FUNC_DECODE_H__

#include <stdint.h>

typedef struct {
    uint32_t test_value;
} user_decode_param_t;

typedef enum {
    DEC_CMD_SET_DECODE_PARAMS = 0,
    DEC_CMD_SET_CHANNEL,
} func_decode_cmd_e;


#endif

