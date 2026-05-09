/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ACTDBG_CBOR_H__
#define __ACTDBG_CBOR_H__


#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
#define ACTDBG_CBOR_SCHEMA_VERSION_V1 (1) 

typedef struct actdbg_cbor_encoder actdbg_cborencoder_t;

typedef void(actdbg_cbor_write_callback_t)(void *ctx, uint32_t offset, const void *buf, size_t buf_len);

void actdbg_cbor_encoder_init(actdbg_cborencoder_t *encoder, actdbg_cbor_write_callback_t *cb, void *context, size_t buf_len);
void actdbg_cbor_encoder_size_only_init(actdbg_cborencoder_t *encoder);

size_t actdbg_cbor_encoder_deinit(actdbg_cborencoder_t *encoder);

bool actdbg_cbor_encode_dictionary_begin(actdbg_cborencoder_t *encoder, size_t num_elements);

bool actdbg_cbor_encode_array_begin(actdbg_cborencoder_t *encoder, size_t num_elements);

bool actdbg_cbor_encode_unsigned_integer(actdbg_cborencoder_t *encoder, uint32_t value);

bool actdbg_cbor_encode_signed_integer(actdbg_cborencoder_t *encoder, int32_t value);

bool actdbg_cbor_join(actdbg_cborencoder_t *encoder, const void *cbor_data, size_t cbor_data_len);

bool actdbg_cbor_encode_byte_string(actdbg_cborencoder_t *encoder, const void *buf,
                                      size_t buf_len);

bool actdbg_cbor_encode_string(actdbg_cborencoder_t *encoder, const char *str);

bool actdbg_cbor_encode_string_begin(actdbg_cborencoder_t *encoder, size_t str_len);

bool actdbg_cbor_encode_byte_string_begin(actdbg_cborencoder_t *encoder, size_t bin_len);

bool actdbg_cbor_encode_uint64_as_double(actdbg_cborencoder_t *encoder, uint64_t value);

bool actdbg_cbor_encode_long_signed_integer(actdbg_cborencoder_t *encoder, int64_t value);

bool actdbg_cbor_encode_null(actdbg_cborencoder_t *encoder);

void actdbg_cbor_encoder_memcpy_write(void *ctx, uint32_t offset, const void *buf,
                                        size_t buf_len);

struct actdbg_cbor_encoder {
  bool compute_size_only;
  actdbg_cbor_write_callback_t *write_cb;
  void *write_cb_ctx;
  size_t buf_len;

  size_t encoded_size;
};

#ifdef __cplusplus
}
#endif

#endif /*__ACT_CBOR_H__*/