/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_COMPACT_HELP_H__
#define __ACTDBG_COMPACT_HELP_H__

#include <stdarg.h>

#include "actdbg_cbor.h"
#include "actdbg_compiler.h"


#define ACTDBG_ARG_PROMOTED_TO_INT32 0
#define ACTDBG_ARG_PROMOTED_TO_INT64 1
#define ACTDBG_ARG_PROMOTED_TO_DOUBLE 2
#define ACTDBG_ARG_PROMOTED_TO_STR 3


#define _ACTDBG_ARG_PROMOTION_TYPE(arg)                           \
    _Generic((arg),                                               \
             float:  ACTDBG_ARG_PROMOTED_TO_DOUBLE,               \
             double:  ACTDBG_ARG_PROMOTED_TO_DOUBLE,              \
             long double:  ACTDBG_ARG_PROMOTED_TO_DOUBLE,         \
             char*:  ACTDBG_ARG_PROMOTED_TO_STR,                  \
             const char*:  ACTDBG_ARG_PROMOTED_TO_STR,            \
             void*: (sizeof(uintptr_t) <= sizeof(int32_t)) ?      \
                      ACTDBG_ARG_PROMOTED_TO_INT32 : ACTDBG_ARG_PROMOTED_TO_INT64, \
             _Bool:  ACTDBG_ARG_PROMOTED_TO_INT32,                \
             char:  ACTDBG_ARG_PROMOTED_TO_INT32,                 \
             unsigned char:  ACTDBG_ARG_PROMOTED_TO_INT32,        \
             short:  ACTDBG_ARG_PROMOTED_TO_INT32,                \
             unsigned short:  ACTDBG_ARG_PROMOTED_TO_INT32,       \
             int:  ACTDBG_ARG_PROMOTED_TO_INT32,                  \
             unsigned int:  ACTDBG_ARG_PROMOTED_TO_INT32,         \
             long: (sizeof(long) <= sizeof(int32_t)) ?            \
                   ACTDBG_ARG_PROMOTED_TO_INT32 : ACTDBG_ARG_PROMOTED_TO_INT64, \
             unsigned long: (sizeof(unsigned long) <= sizeof(int32_t)) ? \
                   ACTDBG_ARG_PROMOTED_TO_INT32 : ACTDBG_ARG_PROMOTED_TO_INT64, \
             long long:  ACTDBG_ARG_PROMOTED_TO_INT64,            \
             unsigned long long:  ACTDBG_ARG_PROMOTED_TO_INT64,   \
             default:  ACTDBG_ARG_PROMOTED_TO_INT32)


#ifdef __cplusplus
extern "C" {
#endif

#define ACTDBG_ARG_COUNT_UP_TO_32(...)                                                          \
  _ACTDBG_ARG_COUNT_UP_TO_32_IMPL(dummy, ##__VA_ARGS__, 32, 31, 30, 29, 28, 27, 26, 25, 24, 23, \
                                    22, 21, 20, 19, 18, 17, 16, 15, 14, 13, 12, 11, 10, 9, 8, 7,  \
                                    6, 5, 4, 3, 2, 1, 0)

#define _ACTDBG_ARG_COUNT_UP_TO_32_IMPL(                                                         \
  dummy, _32, _31, _30, _29, _28, _27, _26, _25, _24, _23, _22, _21, _20, _19, _18, _17, _16, _15, \
  _14, _13, _12, _11, _10, _09, _08, _07, _06, _05, _04, _03, _02, _01, count, ...)                \
  count


ACTDBG_STATIC_ASSERT(ACTDBG_ARG_COUNT_UP_TO_32() == 0,
                       "## operator not supported, enable gnu extensions on your compiler");

#define _ACTDBG_FMT_0(fmt_op) 0
#define _ACTDBG_FMT_1(fmt_op, X) fmt_op(X, 0)
#define _ACTDBG_FMT_2(fmt_op, X, ...) fmt_op(X, 2) | _ACTDBG_FMT_1(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_3(fmt_op, X, ...) fmt_op(X, 4) | _ACTDBG_FMT_2(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_4(fmt_op, X, ...) fmt_op(X, 6) | _ACTDBG_FMT_3(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_5(fmt_op, X, ...) fmt_op(X, 8) | _ACTDBG_FMT_4(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_6(fmt_op, X, ...) fmt_op(X, 10) | _ACTDBG_FMT_5(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_7(fmt_op, X, ...) fmt_op(X, 12) | _ACTDBG_FMT_6(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_8(fmt_op, X, ...) fmt_op(X, 14) | _ACTDBG_FMT_7(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_9(fmt_op, X, ...) fmt_op(X, 16) | _ACTDBG_FMT_8(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_10(fmt_op, X, ...) fmt_op(X, 18) | _ACTDBG_FMT_9(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_11(fmt_op, X, ...) fmt_op(X, 20) | _ACTDBG_FMT_10(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_12(fmt_op, X, ...) fmt_op(X, 22) | _ACTDBG_FMT_11(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_13(fmt_op, X, ...) fmt_op(X, 24) | _ACTDBG_FMT_12(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_14(fmt_op, X, ...) fmt_op(X, 26) | _ACTDBG_FMT_13(fmt_op, __VA_ARGS__)
#define _ACTDBG_FMT_15(fmt_op, X, ...) fmt_op(X, 28) | _ACTDBG_FMT_14(fmt_op, __VA_ARGS__)

#define _ACTDBG_GET_MACRO(_0, _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, \
                      NAME, ...)                                                            \
  NAME
#define _ACTDBG_FOR_EACH(action, ...)                                                              \
  _ACTDBG_GET_MACRO(_0, ##__VA_ARGS__, _ACTDBG_FMT_15, _ACTDBG_FMT_14, _ACTDBG_FMT_13, _ACTDBG_FMT_12, _ACTDBG_FMT_11, \
                _ACTDBG_FMT_10, _ACTDBG_FMT_9, _ACTDBG_FMT_8, _ACTDBG_FMT_7, _ACTDBG_FMT_6, _ACTDBG_FMT_5, _ACTDBG_FMT_4,  \
                _ACTDBG_FMT_3, _ACTDBG_FMT_2, _ACTDBG_FMT_1, _ACTDBG_FMT_0)                                    \
  (action, ##__VA_ARGS__)

#define ACTDBG_FMT_ENCODE_OP(_arg, _shift) (_ACTDBG_ARG_PROMOTION_TYPE(_arg) << _shift)

//! Encoding scheme:
//!   - Bits following the most significant bit set to 1 are in use
//!   - 2 bits per argument encode the promotion type. For arg0 - argN, most significant 2 bits in
//!     use correspond to argument 0 format, least significant 2 bits correspond to argument N
//!     format
//!
//! Examples:
//! 0b0000.0001 => 0 arguments
//! 0b0000.0110 => 1 argument  (arg0=0b10=double)
//! 0b0111.0100 => 3 arguments (arg0=0b11=str, arg1=0b01=int64, arg2=0b00=int)
#define ACTDBG_GET_COMPRESSED_LOG_FMT(...)                   \
    ((_ACTDBG_FOR_EACH(ACTDBG_FMT_ENCODE_OP, ##__VA_ARGS__)) | \
     (1 << (2 * ACTDBG_ARG_COUNT_UP_TO_32(__VA_ARGS__))))

#define ACTDBG_LOGGING_MAX_SUPPORTED_ARGS 15

//! The "special" ELF section all compact log format information is placed in
//!
//! Since data in this section is _never_ read by the firmware, it does not need
//! to be placed in the binary flashed on device.
#define ACTDBG_LOG_FMT_ELF_SECTION ACTDBG_PUT_IN_SECTION("actlog_fmt")
#define ACTDBG_LOG_FMT_ELF_SECTION_ENTRY(level, format, ...)           \
  ACTDBG_LOG_FMT_ELF_SECTION                                           \
  ACTDBG_NO_ALLOC                                                      \
  static const char _actdbg_log_fmt_ptr[] = ACTDBG_EXPAND_AND_QUOTE(      \
    ACTDBG_ARG_COUNT_UP_TO_32(__VA_ARGS__)) ";"                        \
    ACTDBG_EXPAND_AND_QUOTE(level) ";"                                 \
    __FILE__ ";"                                                    \
    ACTDBG_EXPAND_AND_QUOTE(__LINE__) ";"                              \
    format 

#define ACTDBG_LOG_FMT_ELF_SECTION_ENTRY_PTR ((uint32_t)(uintptr_t)&_actdbg_log_fmt_ptr[0])

typedef struct ActLogFmtElfSectionHeader {
  uint32_t magic;
  uint8_t version;
  uint8_t rsvd[3];
} sActLogFmtElfSectionHeader;

extern const sActLogFmtElfSectionHeader g_actdbg_log_fmt_elf_section_hdr;

static void run_printf_like_func_check_(const char *format, ...);

//! Mark the function as used to prevent warnings in situations where this header is included but
//! no logging is actually used
ACTDBG_USED static void run_printf_like_func_check_(ACTDBG_UNUSED const char *format, ...) { }

  //! Compilation time checks on log formatter
  //!
  //! - static asserts that argument list does not exceed allowed length.
  //! - Runs printf() style format checking (behind a "if (false)" so that
  //!   the actual code gets optimized away)
  #define ACTDBG_LOGGING_RUN_COMPILE_TIME_CHECKS(format, ...)                                  \
    do {                                                                                         \
      ACTDBG_STATIC_ASSERT(                                                                    \
        ACTDBG_ARG_COUNT_UP_TO_32(__VA_ARGS__) <= ACTDBG_LOGGING_MAX_SUPPORTED_ARGS,         \
        ACTDBG_EXPAND_AND_QUOTE(ACTDBG_ARG_COUNT_UP_TO_32(                                   \
          __VA_ARGS__)) " args > ACTDBG_LOGGING_MAX_SUPPORTED_ARGS "                           \
                        "(" ACTDBG_EXPAND_AND_QUOTE(ACTDBG_LOGGING_MAX_SUPPORTED_ARGS) ")"   \
                                                                                           "!"); \
      if (false) {                                                                               \
        run_printf_like_func_check_(format, ##__VA_ARGS__);                                      \
      }                                                                                          \
    } while (0)


bool actdbg_compact_log_serialize(actdbg_cborencoder_t *encoder, uint32_t log_id, uint32_t compressed_fmt, va_list args);

#ifdef __cplusplus
}
#endif

#endif /*__ACTDBG_COMPACT_HELP_H__*/