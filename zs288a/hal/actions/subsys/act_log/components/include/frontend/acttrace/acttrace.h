#ifndef __ACTTRACE_H
#define __ACTTRACE_H


#include <stddef.h>

#include "actdbg_backend.h"
#include "acttrace_frontend.h"

#ifdef __cplusplus
extern "C" {
#endif

int acttrace_init(actdbg_backend_t *handle);

#define ACTTRACE_EVENT(reason)                                               \
  do {                                                                             \
    void *actdbg_pc;                                                                 \
    ACTDBG_GET_PC(actdbg_pc);                                                      \
    void *actdbg_lr;                                                                 \
    ACTDBG_GET_LR(actdbg_lr);                                                      \
    acttrace_event_capture(ACTDBG_TRACE_REASON(reason), actdbg_pc, actdbg_lr); \
  } while (0)


#define ACTTRACE_EVENT_WITH_STATUS(reason, status_code)                                 \
  do {                                                                                        \
    void *actdbg_pc;                                                                            \
    ACTDBG_GET_PC(actdbg_pc);                                                                 \
    void *actdbg_lr;                                                                            \
    ACTDBG_GET_LR(actdbg_lr);                                                                 \
    acttrace_event_with_status_capture(ACTDBG_TRACE_REASON(reason), actdbg_pc, actdbg_lr, \
                                             status_code);                                    \
  } while (0)

#ifndef CONFIG_ACTLOG_LOG_FRONT_COMPACT

  #define ACTTRACE_EVENT_WITH_LOG(reason, ...)                                                \
    do {                                                                                      \
      void *actdbg_pc;                                                                        \
      ACTDBG_GET_PC(actdbg_pc);                                                               \
      void *actdbg_lr;                                                                        \
      ACTDBG_GET_LR(actdbg_lr);                                                               \
      acttrace_event_with_log_capture(ACTDBG_TRACE_REASON(reason), actdbg_pc, actdbg_lr,      \
                                            __VA_ARGS__);                                     \
    } while (0)

#else

  #define ACTTRACE_EVENT_WITH_LOG(reason, format, ...)                           \
    do {                                                                         \
      void *actdbg_pc;                                                           \
      ACTDBG_GET_PC(actdbg_pc);                                                  \
      void *actdbg_lr;                                                           \
      ACTDBG_GET_LR(actdbg_lr);                                                  \
      ACTDBG_LOGGING_RUN_COMPILE_TIME_CHECKS(format, ##__VA_ARGS__);             \
      ACTDBG_LOG_FMT_ELF_SECTION_ENTRY(3, format, ##__VA_ARGS__);                \
      acttrace_event_with_compact_log_capture(                                   \
        ACTDBG_TRACE_REASON(reason), actdbg_pc, actdbg_lr, ACTDBG_LOG_FMT_ELF_SECTION_ENTRY_PTR,   \
        ACTDBG_GET_COMPRESSED_LOG_FMT(__VA_ARGS__), ##__VA_ARGS__);              \
    } while (0)

#endif

#ifdef __cplusplus
}
#endif
#endif