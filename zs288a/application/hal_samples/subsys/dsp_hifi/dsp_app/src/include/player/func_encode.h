
#ifndef __FUNC_ENCODE_H__
#define __FUNC_ENCODE_H__

#include <stdint.h>

typedef struct {
    uint32_t test_value;
} user_encode_param_t;

typedef enum {
    ENC_CMD_SET_ENCODE_PARAMS = 0,
    ENC_CMD_SET_CHANNEL,
} func_encode_cmd_e;


#endif

