#ifndef __ACTDBG_SERIALIZER_HELP_H
#define __ACTDBG_SERIALIZER_HELP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "actdbg_cbor.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    kActdbginfoEventKey_Reason = 1,
    kActdbginfoEventKey_ProgramCounter = 2,
    kActdbginfoEventKey_LinkRegister = 3,
    kActdbginfoEventKey_McuReasonRegister = 4,
    kActdbginfoEventKey_CoredumpSaved = 5,
    kActdbginfoEventKey_UserReason = 6,
    kActdbginfoEventKey_StatusCode = 7,
    kActdbginfoEventKey_Log = 8,
    kActdbginfoEventKey_CompactLog = 9,
} actdbg_infoeventkey_e;

typedef struct {
    actdbg_infoeventkey_e reason_key;
    uint32_t reason_value;
    uint32_t pc;
    uint32_t lr;
    size_t extra_event_info_pairs;
} actdbg_eventhelperinfo_t;

typedef enum {
    kActdbgEventType_Heartbeat = 1,
    kActdbgEventType_Trace = 2,
    // Deprecated: kActdbgEventType_LogError = 3, use trace_with_log feature instead
    kActdbgEventType_Logs = 4,
    kActdbgEventType_Cdr = 5,
} actdbg_eventtype_e;

typedef enum {
    kActdbgEventKey_CapturedDateUnixTimestamp = 1,
    kActdbgEventKey_Type = 2,
    kActdbgEventKey_CborSchemaVersion = 3,
    kActdbgEventKey_EventInfo = 4,
    kActdbgEventKey_UserInfo = 5,
    kActdbgEventKey_HardwareVersion = 6,
    kActdbgEventKey_DeviceSerial = 7,
    kActdbgEventKey_ReleaseVersionDeprecated = 8,
    kActdbgEventKey_SoftwareVersion = 9,
    kActdbgEventKey_SoftwareType = 10,
    kActdbgEventKey_BuildId = 11,
} actdbg_eventkey_e;

typedef struct {
    const char *device_serial;
    const char *software_type;
    const char *software_version;
    const char *hardware_version;
} actdbg_deviceinfo_t;

typedef enum {
    kActdbgCurrentTimeType_Unknown = 0,
    kActdbgCurrentTimeType_UnixEpochTimeSec = 1,
} actdbg_currenttimetype_e;

typedef struct {
    actdbg_currenttimetype_e type;
    union {
      uint64_t unix_timestamp_secs;
    } info;
} actdbg_currenttime_t;

void actdbg_platform_get_device_info(actdbg_deviceinfo_t *info);

bool actdbg_serializer_helper_encode_metadata_with_time(actdbg_cborencoder_t *encoder, actdbg_eventtype_e type, const actdbg_currenttime_t *time);

bool actdbg_serializer_helper_encode_metadata(actdbg_cborencoder_t *encoder, actdbg_eventtype_e type);

bool actdbg_serializer_helper_encode_uint32_kv_pair(actdbg_cborencoder_t *encoder, uint32_t key, uint32_t value);

bool actdbg_serializer_helper_encode_int32_kv_pair(actdbg_cborencoder_t *encoder, uint32_t key, int32_t value);

bool actdbg_serializer_helper_encode_byte_string_kv_pair(actdbg_cborencoder_t *encoder, uint32_t key, const void *buf, size_t buf_len);

bool actdbg_serializer_helper_encode_trace_event(actdbg_cborencoder_t *e, const actdbg_eventhelperinfo_t *info);

#ifdef __cplusplus
}
#endif
#endif
