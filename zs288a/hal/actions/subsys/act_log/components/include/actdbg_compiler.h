/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_COMPILER_H
#define __ACTDBG_COMPILER_H

#ifdef __cplusplus
extern "C" {
#endif

#define ACTDBG_QUOTE(str) #str
#define ACTDBG_EXPAND_AND_QUOTE(str) ACTDBG_QUOTE(str)
#define ACTDBG_CONCAT_(x, y) x##y
#define ACTDBG_CONCAT(x, y) ACTDBG_CONCAT_(x, y)

// Given a static string definition, compute the strlen equivalent
// (i.e ACTDBG_STATIC_STRLEN("abcd") == 4)
#define ACTDBG_STATIC_STRLEN(s) (sizeof(s) - 1)

// Convenience macros for distinguishing ARM variants
#if defined(__arm__) || defined(__ICCARM__) || defined(__TI_ARM__)
  #define ACTDBG_COMPILER_ARM 1
#else
  #define ACTDBG_COMPILER_ARM 0
#endif

// Check for ARMv7-A/R target architecture
#if ACTDBG_COMPILER_ARM
  #if defined(__ARM_ARCH_7R__) || defined(__ARM_ARCH_7A__)
    #define ACTDBG_COMPILER_ARM_V7_A_R 1
  #else
    #define ACTDBG_COMPILER_ARM_V7_A_R 0
  #endif

  // If not Cortex-A/R, select Cortex-M family
  #define ACTDBG_COMPILER_ARM_CORTEX_M !ACTDBG_COMPILER_ARM_V7_A_R
#else
  #define ACTDBG_COMPILER_ARM_V7_A_R 0
  #define ACTDBG_COMPILER_ARM_CORTEX_M 0
#endif


#define ACTDBG_PACKED __attribute__((packed))
#define ACTDBG_PACKED_STRUCT struct ACTDBG_PACKED
//! ACTDBG_NORETURN is only intended to be overridden in unit tests, if needed
#if !defined(ACTDBG_NORETURN)
  #define ACTDBG_NORETURN __attribute__((noreturn))
#endif
#define ACTDBG_NAKED_FUNC __attribute__((naked))
#define ACTDBG_UNREACHABLE __builtin_unreachable()
#if defined(__clang__)
  #define ACTDBG_NO_OPT __attribute__((optnone))
#else
  // GCC 12 changed to no longer enable the var-tracking debug option when
  // compiling without optimizations. Explicitly enable it so we always get a nice
  // variable loading experience in GDB, even when the function prologue hasn't
  // run yet. This is required when using the act_gdb.py hook to upload data.
  #define ACTDBG_NO_OPT \
    __attribute__((optimize("O0", "var-tracking", "var-tracking-assignments")))
#endif

#define ACTDBG_ALIGNED(x) __attribute__((aligned(x)))
#define ACTDBG_UNUSED __attribute__((unused))
#define ACTDBG_USED __attribute__((used))
#define ACTDBG_WEAK __attribute__((weak))
#define ACTDBG_PRINTF_LIKE_FUNC(a, b) __attribute__((format(__printf__, a, b)))
#define ACTDBG_ALIGNOF(x) (__alignof__(x))
#define ACTDBG_LIKELY(c) (__builtin_expect(!!(c), 1))
#define ACTDBG_UNLIKELY(c) (__builtin_expect(!!(c), 0))

#define ACTDBG_CLZ(a) ((a == 0) ? 32UL : (uint32_t)__builtin_clz(a))

//! Non-loaded symbols are specified by linker section, not compiler attribute
#define ACTDBG_NO_ALLOC

#if defined(__arm__)
  #define ACTDBG_GET_LR(_a) _a = __builtin_return_address(0)
  #define ACTDBG_GET_PC(_a) __asm volatile("mov %0, pc" : "=r"(_a))
  #define ACTDBG_BREAKPOINT(val) __asm volatile("bkpt " #val)
#elif defined(__XTENSA__)
  #define ACTDBG_GET_LR(_a) _a = __builtin_return_address(0)
  #define ACTDBG_GET_PC(_a) \
    _a = ({                   \
      __label__ _l;           \
    _l:                       \
      &&_l;                   \
    });
  #define ACTDBG_BREAKPOINT(val) __asm__("break 0,0")
#elif defined(__riscv)
  #define ACTDBG_GET_LR(_a) _a = __builtin_return_address(0)
  // Take advantage of "Locally Declared Labels" to get a PC
  //   https://gcc.gnu.org/onlinedocs/gcc/Local-Labels.html#Local-Labels
  #define ACTDBG_GET_PC(_a) \
    _a = ({                   \
      __label__ _l;           \
    _l:                       \
      &&_l;                   \
    });
  // Trigger a breakpoint exception (similar to bkpt instruction in ARM)
  #define ACTDBG_BREAKPOINT(val) __asm volatile("ebreak")
#elif defined(ACT_UNITTEST) || \
  defined(__APPLE__)  // Act iOS SDK also #includes this header
  #define ACTDBG_GET_LR(_a) _a = 0
  #define ACTDBG_GET_PC(_a) _a = 0
  #define ACTDBG_BREAKPOINT(val) (void)0
#else
  #define ACTDBG_GET_LR(_a) _a = __builtin_return_address(0)
  // Take advantage of "Locally Declared Labels" to get a PC
  //   https://gcc.gnu.org/onlinedocs/gcc/Local-Labels.html#Local-Labels
  #define ACTDBG_GET_PC(_a) \
    _a = ({                   \
      __label__ _l;           \
    _l:                       \
      &&_l;                   \
    });
  #define ACTDBG_BREAKPOINT(val) (void)0
#endif /* defined(__GNUC__) && defined(__arm__) */


#define ACTDBG_PUT_IN_SECTION(x) __attribute__((section(x)))


#if defined(__cplusplus)
  #define ACTDBG_STATIC_ASSERT(cond, msg) static_assert(cond, msg)
#else
  #define ACTDBG_STATIC_ASSERT(cond, msg) _Static_assert(cond, msg)
#endif

// Macro for disabling specific warnings. There must be quotes in the argument
// to expand correctly to eg _Pragma("GCC diagnostic ignored \"warning-name\"")
// Example:
// ACTDBG_DISABLE_WARNING("-Wunused-macros")
#if defined(__clang__)
  #define ACTDBG_PRAGMA_PREFIX clang
#else
  #define ACTDBG_PRAGMA_PREFIX GCC
#endif
#define ACTDBG_DISABLE_WARNING(warning) \
  _Pragma(ACTDBG_EXPAND_AND_QUOTE(ACTDBG_PRAGMA_PREFIX diagnostic ignored warning))

#ifdef __cplusplus
}
#endif

#endif /*__ACTDBG_COMPILER_H__*/
