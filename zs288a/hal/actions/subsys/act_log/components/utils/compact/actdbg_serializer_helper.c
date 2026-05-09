#include <inttypes.h>

#include "actdbg_compiler.h"
#include "actdbg_cbor.h"
#include "actdbg_serializer_helper.h"

ACTDBG_WEAK bool actdbg_platform_time_get_current(ACTDBG_UNUSED actdbg_currenttime_t *time) 
{
    return false;
}

static bool prv_encode_event_key_string_pair(actdbg_cborencoder_t *encoder, actdbg_eventkey_e key, const char *value) 
{
    return actdbg_cbor_encode_unsigned_integer(encoder, key) &&
            actdbg_cbor_encode_string(encoder, value);
}

static bool prv_encode_device_version_info(actdbg_cborencoder_t *e)
{
    actdbg_deviceinfo_t info = { 0 };
    actdbg_platform_get_device_info(&info);

    if (!prv_encode_event_key_string_pair(e, kActdbgEventKey_DeviceSerial, info.device_serial)) {
        return false;
    }

    if (!prv_encode_event_key_string_pair(e, kActdbgEventKey_SoftwareType, info.software_type)) {
        return false;
    }

    if (!prv_encode_event_key_string_pair(e, kActdbgEventKey_SoftwareVersion, info.software_version)) {
        return false;
    }

    if (!prv_encode_event_key_string_pair(e, kActdbgEventKey_HardwareVersion, info.hardware_version)) {
        return false;
    }

    return true;
}

static bool prv_encode_event_key_uint32_pair(actdbg_cborencoder_t *encoder, actdbg_eventkey_e key, uint32_t value) 
{
    return actdbg_cbor_encode_unsigned_integer(encoder, key) && actdbg_cbor_encode_unsigned_integer(encoder, value);
}

bool actdbg_serializer_helper_encode_uint32_kv_pair(actdbg_cborencoder_t *encoder, uint32_t key, uint32_t value) 
{
    return actdbg_cbor_encode_unsigned_integer(encoder, key) && actdbg_cbor_encode_unsigned_integer(encoder, value);
}

bool actdbg_serializer_helper_encode_int32_kv_pair(actdbg_cborencoder_t *encoder, uint32_t key, int32_t value) 
{
    return actdbg_cbor_encode_unsigned_integer(encoder, key) && actdbg_cbor_encode_signed_integer(encoder, value);
}

bool actdbg_serializer_helper_encode_byte_string_kv_pair(actdbg_cborencoder_t *encoder, uint32_t key, const void *buf, size_t buf_len) 
{
    return actdbg_cbor_encode_unsigned_integer(encoder, key) && actdbg_cbor_encode_byte_string(encoder, buf, buf_len);
}

bool actdbg_serializer_helper_encode_metadata(actdbg_cborencoder_t *encoder, actdbg_eventtype_e type) 
{
    actdbg_currenttime_t time;
    if (!actdbg_platform_time_get_current(&time)) {
        time.type = kActdbgCurrentTimeType_Unknown;
    }
    return actdbg_serializer_helper_encode_metadata_with_time(encoder, type, &time);
}

bool actdbg_serializer_helper_encode_metadata_with_time(actdbg_cborencoder_t *encoder, actdbg_eventtype_e type, const actdbg_currenttime_t *time)
{
    const bool unix_timestamp_available = (time != NULL) && (time->type == kActdbgCurrentTimeType_UnixEpochTimeSec);

    const size_t top_level_num_pairs = 1 /* type */ + (unix_timestamp_available ? 1 : 0) +
                                        1 + 3 /* sw version, sw type, hw version */ + 
                                        1 /* cbor schema version */ +
                                        1 /* event_info */;

    actdbg_cbor_encode_dictionary_begin(encoder, top_level_num_pairs);

    if (!prv_encode_event_key_uint32_pair(encoder, kActdbgEventKey_Type, type)) {
        return false;
    }

    if (!actdbg_serializer_helper_encode_uint32_kv_pair(encoder, kActdbgEventKey_CborSchemaVersion, ACTDBG_CBOR_SCHEMA_VERSION_V1)) {
        return false;
    }

    if (!prv_encode_device_version_info(encoder)) {
        return false;
    }

    return !unix_timestamp_available ||
            prv_encode_event_key_uint32_pair(encoder, kActdbgEventKey_CapturedDateUnixTimestamp,
                                            (uint32_t)time->info.unix_timestamp_secs);
}

bool actdbg_serializer_helper_encode_trace_event(actdbg_cborencoder_t *e, const actdbg_eventhelperinfo_t *info)
{
    if (!actdbg_serializer_helper_encode_metadata(e, kActdbgEventType_Trace)) {
        return false;
    }

    const size_t num_entries = 1 /* reason */ + ((info->pc != 0) ? 1 : 0) +
                                ((info->lr != 0) ? 1 : 0) + info->extra_event_info_pairs;

    if (!actdbg_cbor_encode_unsigned_integer(e, kActdbgEventKey_EventInfo) ||
        !actdbg_cbor_encode_dictionary_begin(e, num_entries)) {
        return false;
    }

    if (!actdbg_serializer_helper_encode_uint32_kv_pair(e, info->reason_key, info->reason_value)) {
        return false;
    }

    bool success = true;
    if (info->pc) {
        success = actdbg_serializer_helper_encode_uint32_kv_pair(e, kActdbginfoEventKey_ProgramCounter, info->pc);
    }

    if (success && info->lr) {
        success = actdbg_serializer_helper_encode_uint32_kv_pair(e, kActdbginfoEventKey_LinkRegister, info->lr);
    }

    return success;
}

