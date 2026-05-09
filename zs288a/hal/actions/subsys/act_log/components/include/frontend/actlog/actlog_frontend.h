/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTLOG_FRONTEND_H
#define __ACTLOG_FRONTEND_H


#include <stdio.h>
#include <stdlib.h>
#include "actdbg_backend.h"
#include "actdbg_config.h"
#include "actdbg_def.h"
#include "actdbg_osal.h"
#include "actdbg_ringbuf.h"

#include "actlog_register.h"
#include "actdbg_compact_help.h"

#define MAX_MODULE_NAME_LEN     (16)
#define MAX_NANO_ARG_NUM        (7)
#define INVALID_NANO_ARG_NUM    (15)

#define ACTLOG_DEFAULT_NAME     actlog
#define ACTLOG_TYPE_SYSLOG		0
#define ACTLOG_TYPE_RUN_LOG	    1

typedef union{
    uint32_t data;
    struct{
        uint8_t arg_num: 4;
        uint8_t level: 3;
        uint8_t reserved : 1;
        uint8_t  id;
        uint16_t line;
    }bit_data;
}actlog_pack_data;

typedef struct {
    /** FIFO uses first word itself, reserve space */
    uint8_t id;
    uint8_t level:4;
    uint8_t type:4;
    uint16_t line_number;
    uint32_t timestamp;
#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    const char *func_name;
#endif
    uint32_t arg_num;
}__packed log_message_head_t;

typedef enum
{
    ACTLOG_MSG_LOG = 1,
    ACTLOG_MSG_HEXDUMP,
    ACTLOG_MSG_NANO_LOG,
    ACTLOG_MAX_MSG_TYPE,
} actlog_message_type_e;

typedef struct
{
    uint8_t id;
    uint8_t level :4;
    uint8_t type :4;
    uint16_t line_number;
    uint32_t timestamp;
#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    const char *func_name;
#endif
    uint32_t str_len;
    char fmt_data[CONFIG_ACTLOG_FMT_DATA_SIZE + 1];
} normal_log_message_t;

typedef struct
{
    uint8_t id;
    uint8_t level :4;
    uint8_t type :4;
    uint16_t line_number;
    uint32_t timestamp;
#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    const char *func_name;
#endif
    uint32_t data_len;
    char data[CONFIG_ACTLOG_FMT_DATA_SIZE + 1];
} hexdump_log_message_t;

typedef struct
{
    uint8_t id;
    uint8_t level :4;
    uint8_t type :4;
    uint16_t line_number;
    uint32_t timestamp;
#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    const char *func_name;
#endif
    uint32_t data_len;
} hexdump_log_message_head_t;

typedef struct
{
    uint8_t id;
    uint8_t level :4;
    uint8_t type :4;
    uint16_t line_number;
    uint32_t timestamp;
#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
    const char *func_name;
#endif
    uint32_t arg_num;
    const char *fmt;
    uint32_t arg_value[MAX_NANO_ARG_NUM];
} nano_log_message_t;

typedef union
{
    normal_log_message_t normal;
    hexdump_log_message_t hex;
    nano_log_message_t nano;
} log_message_t;

typedef struct
{
    uint8_t id;
    uint8_t enable;
    uint8_t max_line_num;
    uint8_t line_num;
    uint32_t base_time;
    uint16_t limit_time;
} actlog_num_filter_t;

typedef struct
{
    uint8_t init_flag :1;
    uint8_t task_ready :1;
    uint8_t level :3;
    uint8_t module_cnt;
    uint32_t drop_cnt;
    uint32_t irq_cnt;
    uint32_t err_cnt;
    uint8_t *module_level;
    actlog_num_filter_t filter;
    actdbg_osal_sem_t log_sem;
    actdbg_osal_thread_t thread_id;
    actdbg_backend_t *handle;
} actlog_inst_t;

static const char act_loglevel_info[] =
{
    'N',    //NONE
    'E',    //Error
    'W',    //Warn
    'I',    //Info
    'D',    //Debug
};

static const char * const nano_args = "0123456789abcI";
extern actlog_inst_t actlog_inst;

#define FUN_ARG_0 (&nano_args[0])
#define FUN_ARG_1 (&nano_args[1])
#define FUN_ARG_2 (&nano_args[2])
#define FUN_ARG_3 (&nano_args[3])
#define FUN_ARG_4 (&nano_args[4])
#define FUN_ARG_5 (&nano_args[5])
#define FUN_ARG_6 (&nano_args[6])
#define FUN_ARG_7 (&nano_args[7])
#define FUN_ARG_8 (&nano_args[8])
#define FUN_ARG_9 (&nano_args[9])
#define FUN_ARG_10 (&nano_args[10])
#define FUN_ARG_11 (&nano_args[11])
#define FUN_ARG_12 (&nano_args[12])
#define FUN_ARG_I (&nano_args[13])
#define FUN_ARG_EX(_0, _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, N, ...) N
#define FUN_ARG_EX_() FUN_ARG_12, FUN_ARG_11, FUN_ARG_10, FUN_ARG_9, \
						FUN_ARG_8, FUN_ARG_7, FUN_ARG_6, FUN_ARG_5, \
						FUN_ARG_4, FUN_ARG_3, FUN_ARG_2, FUN_ARG_1, FUN_ARG_0
#define ARGS_CHECK(N) (true ? N : FUN_ARG_I)
#define FUN_ARG_NUM_(...) FUN_ARG_EX(__VA_ARGS__)
#define FUN_ARG_NUM(...) ARGS_CHECK(FUN_ARG_NUM_(FUN_ARG_I, ##__VA_ARGS__, FUN_ARG_EX_()))
#define FUN_ARG_NUM_INTEGER(a) (((a) >= 0 && (a) <= MAX_NANO_ARG_NUM) ? (a) : INVALID_NANO_ARG_NUM)

#define ACTLOG_CONST_ID_GET(_addr) ((__actlog_level ? actlog_const_source_id(_addr) : 0))

#define ACTLOG_PACK(id, level, line, nums) \
    ((((line) & 0xffff) << 16) \
    | (((id) & 0xff) << 8) \
    | ((level & 0x7) << 4) \
    | (nums & 0xf))


#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
#define ACTLOG_FUNCTION __FUNCTION__
#else
#define ACTLOG_FUNCTION NULL
#endif

#ifdef CONFIG_ACTLOG_SHOW_FUNCTION
void actlog_printk(uint32_t pack_data, const char *func, const char *fmt, ...);
#define NORMAL_PRINTK(pack_data, fmt, ...) actlog_printk(pack_data, ACTLOG_FUNCTION, fmt, ##__VA_ARGS__)
void actlog_printk_nano(uint32_t pack_data, const char *func, const char *fmt, ...);
#define NANO_PRINTK(pack_data, fmt, ...) actlog_printk_nano(pack_data, ACTLOG_FUNCTION, fmt, ##__VA_ARGS__)

#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER
void actlog_printk_compact(uint16_t pack_data, const char *func, uint32_t log_id,  uint32_t compressed_fmt, ...);
#define COMPACT_PRINTK(pack_data, log_id, compressed_fmt, ...) actlog_printk_compact(pack_data, ACTLOG_FUNCTION, log_id, compressed_fmt, ##__VA_ARGS__)
#else
void actlog_printk_compact(const char *func, uint32_t log_id,  uint32_t compressed_fmt, ...);
#define COMPACT_PRINTK(pack_data, log_id, compressed_fmt, ...) actlog_printk_compact(ACTLOG_FUNCTION, log_id, compressed_fmt, ##__VA_ARGS__)
#endif

#else

void actlog_printk(uint32_t pack_data, const char *fmt, ...);
#define NORMAL_PRINTK(pack_data, fmt, ...) actlog_printk(pack_data, fmt, ##__VA_ARGS__)

void actlog_printk_nano(uint32_t pack_data, const char *fmt, ...);
#define NANO_PRINTK(pack_data, fmt, ...) actlog_printk_nano(pack_data, fmt,  ##__VA_ARGS__)

#ifdef CONFIG_ACTLOG_LOG_FRONT_COMPACT_FILTER
void actlog_printk_compact(uint16_t pack_data, uint32_t log_id,  uint32_t compressed_fmt, ...);
#define COMPACT_PRINTK(pack_data, log_id, compressed_fmt, ...) actlog_printk_compact(pack_data, log_id, compressed_fmt, ##__VA_ARGS__)
#else
void actlog_printk_compact(uint32_t log_id,  uint32_t compressed_fmt, ...);
#define COMPACT_PRINTK(pack_data, log_id, compressed_fmt, ...) actlog_printk_compact(log_id, compressed_fmt, ##__VA_ARGS__)
#endif

#endif

#if defined(CONFIG_ACTLOG_LOG_FRONT_COMPACT)
#define ACTLOG_PRINT(pack_data, log_id, compressed_fmt, fmt, ...) COMPACT_PRINTK(pack_data, log_id, compressed_fmt, ##__VA_ARGS__)
#elif defined(CONFIG_ACTLOG_USE_NANOLOG)
#define ACTLOG_PRINT(pack_data, log_id, compressed_fmt, fmt, ...) NANO_PRINTK(pack_data, fmt, ##__VA_ARGS__)
#else
#define ACTLOG_PRINT(pack_data, log_id, compressed_fmt, fmt, ...) NORMAL_PRINTK(pack_data, fmt, ##__VA_ARGS__)
#endif

#define ACTLOG_PACK_NANO_DATA(id, level, fmt, ...) ACTLOG_PACK(id, level, __LINE__, (FUN_ARG_NUM_INTEGER(FUN_ARG_NUM(__VA_ARGS__) - nano_args)))
#define ACTLOG_PACK_COMAPCT_DATA(id, level)  (((id & 0xff) << 8) | (level & 0xff))
#define ACTLOG_ID_GET()  ACTLOG_CONST_ID_GET(__actlog_current_const_data)

#ifdef CONFIG_ACTLOG_COMPILE_MODULE_LEVEL
#define ACTLOG_CONST_LEVEL_CHECK(_level)	((_level <= __actlog_level) &&	(_level <= CONFIG_ACTLOG_COMPILE_LEVEL))
#else
#define ACTLOG_CONST_LEVEL_CHECK(_level)	((_level <= CONFIG_ACTLOG_COMPILE_LEVEL))
#endif


#define ACTLOG(_level, fmt, ...) do { \
			if (!ACTLOG_CONST_LEVEL_CHECK(_level)) { \
				break; \
			} \
			ACTLOG_PRINT(ACTLOG_PACK_NANO_DATA(ACTLOG_ID_GET(), _level, fmt, __VA_ARGS__), 0, 0, fmt, ##__VA_ARGS__); \
		} while (false)

#define ACTLOG_COMPACT(_level, fmt, ...) do { \
            if (!ACTLOG_CONST_LEVEL_CHECK(_level)) {             \
                    break;                                       \
            }                                                     \
            ACTDBG_LOGGING_RUN_COMPILE_TIME_CHECKS(fmt, ##__VA_ARGS__); \
            ACTDBG_LOG_FMT_ELF_SECTION_ENTRY(_level, fmt, ##__VA_ARGS__); \
            ACTLOG_PRINT(ACTLOG_PACK_COMAPCT_DATA(ACTLOG_ID_GET(), _level), \
                        ACTDBG_LOG_FMT_ELF_SECTION_ENTRY_PTR, \
                        ACTDBG_GET_COMPRESSED_LOG_FMT(__VA_ARGS__), \
                        fmt, \
                        ##__VA_ARGS__); \
        } while (false)

static inline void actlog_dynamic_level_set(actlog_inst_t * log_inst, uint8_t src_id, uint8_t level)
{
    uint8_t level_map = log_inst->module_level[src_id >> 1];

    if (src_id & 0x1) {
        level_map = (level_map & 0xf) | (level << 4);
    } else {
        level_map = (level_map & 0xf0) | level;
    }

    log_inst->module_level[src_id >> 1] = level_map;
}

static inline int actlog_dynamic_level_get(actlog_inst_t * log_inst, uint8_t src_id)
{
    uint8_t level_map = log_inst->module_level[src_id >> 1];

    if (src_id & 0x1) {
        return (level_map >> 4);
    } else {
        return (level_map & 0xf);
    }
}


void actlog_handler(actlog_inst_t *log_inst);
void actlog_put_data(void *data, uint32_t len);
void actlog_put_data_no_copy(void *head_data, uint32_t header_len, void *payload, uint32_t payload_len);
void actlog_module_level_init(actlog_inst_t *log_inst);
uint32_t actlog_check_filter(uint8_t module_id, uint8_t level);
int actlog_set_level_filter(const char *module_name, uint32_t dynamic_level);
int actlog_set_module_num_filter(const char *module_name, uint8_t enable, uint8_t max_log_num, uint16_t limit_time);

#endif
