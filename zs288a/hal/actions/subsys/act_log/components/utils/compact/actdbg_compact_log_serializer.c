/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "actdbg_compact_help.h"

//! Compact logs are placed in a linker section named "log_fmt". This is a symbol exposed by the
//! linker which points to the start of the section
extern uint32_t __start_actlog_fmt;

//! Note: We don't read this in the firmware but it is used during the decode
//! process to sanity check the section is being laid out as we would expect.
ACTDBG_PUT_IN_SECTION(".actlog_fmt_hdr")
ACTDBG_NO_ALLOC const sActLogFmtElfSectionHeader g_actdbg_log_fmt_elf_section_hdr = {
    .magic = 0x66474f4c, /* LOGf */
    .version = 1,
};

bool actdbg_compact_log_serialize(actdbg_cborencoder_t *encoder, uint32_t log_id, uint32_t compressed_fmt, va_list args) {
    const uint32_t bits_per_arg = 2;
    const uint32_t bits_per_arg_mask = (1 << bits_per_arg) - 1;

    const size_t num_args = (31UL - ACTDBG_CLZ(compressed_fmt)) / bits_per_arg;

    if (!actdbg_cbor_encode_array_begin(encoder, 1 /* log_id */ + num_args)) {
        return false;
    }

    // We use an offset within the section to reduce the space needed when serializing
    // the log.
    uint32_t log_fmt_offset = log_id - (uint32_t)(uintptr_t)&__start_actlog_fmt;

    if (!actdbg_cbor_encode_unsigned_integer(encoder, log_fmt_offset)) {
        return false;
    }

    for (size_t i = 0; i < num_args; i++) {
        const uint32_t type =
            (compressed_fmt >> ((num_args - i - 1) * bits_per_arg)) & bits_per_arg_mask;

        bool success = false;
        switch (type) {
            case ACTDBG_ARG_PROMOTED_TO_INT32: {
                int32_t val = va_arg(args, int32_t);
                success = actdbg_cbor_encode_signed_integer(encoder, val);
                break;
            }

            case ACTDBG_ARG_PROMOTED_TO_INT64: {
                uint64_t val = va_arg(args, uint64_t);
                success = actdbg_cbor_encode_array_begin(encoder, 1) &&
                            actdbg_cbor_encode_long_signed_integer(encoder, (int64_t)val);
                break;
            }

            case ACTDBG_ARG_PROMOTED_TO_DOUBLE: {

                ACTDBG_STATIC_ASSERT(sizeof(uint64_t) == sizeof(double),
                                        "double does not fit in uint64_t");

                double val = va_arg(args, double);
                uint64_t double_as_uint64;
                memcpy(&double_as_uint64, &val, sizeof(val));
                success = actdbg_cbor_encode_uint64_as_double(encoder, double_as_uint64);
                break;
            }

            case ACTDBG_ARG_PROMOTED_TO_STR: {
                const char *str = va_arg(args, const char *);
                success = actdbg_cbor_encode_string(encoder, str != NULL ? str : "(null)");
                break;
            }

            default:
                break;
        }

        if (!success) {
            return false;
        }
    }

    return true;
}
