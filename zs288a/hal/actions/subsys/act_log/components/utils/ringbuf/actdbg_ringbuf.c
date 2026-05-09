/*
 * Copyright (c) 1997-2015, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>
#include <errno.h>
#include <stdint.h>
#include <assert.h>
#include "actdbg_ringbuf.h"
#include "actdbg_def.h"
#include "actdbg_compiler.h"

uint32_t actdbg_rb_put_claim(struct actdbg_rb *buf, uint8_t **data, uint32_t size)
{
	uint32_t free_space, wrap_size;
	int32_t base;

	base = buf->put_base;
	wrap_size = buf->put_head - base;
	if (ACTDBG_UNLIKELY(wrap_size >= buf->size)) {
		/* put_base is not yet adjusted */
		wrap_size -= buf->size;
		base += buf->size;
	}
	wrap_size = buf->size - wrap_size;

	free_space = actdbg_rb_space_get(buf);
	size = ACTDBG_MIN(size, free_space);
	size = ACTDBG_MIN(size, wrap_size);

	*data = &buf->buffer[buf->put_head - base];
	buf->put_head += size;

	return size;
}

int actdbg_rb_put_finish(struct actdbg_rb *buf, uint32_t size)
{
	uint32_t finish_space, wrap_size;

	finish_space = buf->put_head - buf->put_tail;
	if (ACTDBG_UNLIKELY(size > finish_space)) {
		return -ACTDBG_ERR_INVAL;
	}

	buf->put_tail += size;
	buf->put_head = buf->put_tail;

	wrap_size = buf->put_tail - buf->put_base;
	if (ACTDBG_UNLIKELY(wrap_size >= buf->size)) {
		/* we wrapped: adjust put_base */
		buf->put_base += buf->size;
	}

	return 0;
}

uint32_t actdbg_rb_put(struct actdbg_rb *buf, const uint8_t *data, uint32_t size)
{
	uint8_t *dst;
	uint32_t partial_size;
	uint32_t total_size = 0U;
	int err;

	do {
		partial_size = actdbg_rb_put_claim(buf, &dst, size);
		memcpy(dst, data, partial_size);
		total_size += partial_size;
		size -= partial_size;
		data += partial_size;
	} while (size && partial_size);

	err = actdbg_rb_put_finish(buf, total_size);
	assert(err == 0);

	return total_size;
}

uint32_t actdbg_rb_get_claim(struct actdbg_rb *buf, uint8_t **data, uint32_t size)
{
	uint32_t available_size, wrap_size;
	int32_t base;

	base = buf->get_base;
	wrap_size = buf->get_head - base;
	if (ACTDBG_UNLIKELY(wrap_size >= buf->size)) {
		/* get_base is not yet adjusted */
		wrap_size -= buf->size;
		base += buf->size;
	}
	wrap_size = buf->size - wrap_size;

	available_size = actdbg_rb_size_get(buf);
	size = ACTDBG_MIN(size, available_size);
	size = ACTDBG_MIN(size, wrap_size);

	*data = &buf->buffer[buf->get_head - base];
	buf->get_head += size;

	return size;
}

int actdbg_rb_get_finish(struct actdbg_rb *buf, uint32_t size)
{
	uint32_t finish_space, wrap_size;

	finish_space = buf->get_head - buf->get_tail;
	if (ACTDBG_UNLIKELY(size > finish_space)) {
		return -ACTDBG_ERR_INVAL;
	}

	buf->get_tail += size;
	buf->get_head = buf->get_tail;

	wrap_size = buf->get_tail - buf->get_base;
	if (ACTDBG_UNLIKELY(wrap_size >= buf->size)) {
		/* we wrapped: adjust get_base */
		buf->get_base += buf->size;
	}

	return 0;
}

uint32_t actdbg_rb_get(struct actdbg_rb *buf, uint8_t *data, uint32_t size)
{
	uint8_t *src;
	uint32_t partial_size;
	uint32_t total_size = 0U;
	int err;

	do {
		partial_size = actdbg_rb_get_claim(buf, &src, size);
		if (data) {
			memcpy(data, src, partial_size);
			data += partial_size;
		}
		total_size += partial_size;
		size -= partial_size;
	} while (size && partial_size);

	err = actdbg_rb_get_finish(buf, total_size);
	assert(err == 0);

	return total_size;
}

uint32_t actdbg_rb_peek(struct actdbg_rb *buf, uint8_t *data, uint32_t size)
{
	uint8_t *src;
	uint32_t partial_size;
	uint32_t total_size = 0U;
	int err;

	size = ACTDBG_MIN(size, actdbg_rb_size_get(buf));

	do {
		partial_size = actdbg_rb_get_claim(buf, &src, size);
		assert(data != NULL);
		memcpy(data, src, partial_size);
		data += partial_size;
		total_size += partial_size;
		size -= partial_size;
	} while (size && partial_size);

	/* effectively unclaim total_size bytes */
	err = actdbg_rb_get_finish(buf, 0);
	assert(err == 0);

	return total_size;
}

/**
 * Internal data structure for a buffer header.
 *
 * We want all of this to fit in a single uint32_t. Every item stored in the
 * ring buffer will be one of these headers plus any extra data supplied
 */
struct ring_element {
	uint32_t  type   :16; /**< Application-specific */
	uint32_t  length :8;  /**< length in 32-bit chunks */
	uint32_t  value  :8;  /**< Room for small integral values */
};

int actdbg_rb_item_put(struct actdbg_rb *buf, uint16_t type, uint8_t value,
		      uint32_t *data32, uint8_t size32)
{
	uint8_t *dst, *data = (uint8_t *)data32;
	struct ring_element *header;
	uint32_t space, size, partial_size, total_size;
	int err;

	space = actdbg_rb_space_get(buf);
	size = size32 * 4;
	if (size + sizeof(struct ring_element) > space) {
		return -ACTDBG_ERR_NOMEM;
	}

	err = actdbg_rb_put_claim(buf, &dst, sizeof(struct ring_element));
	assert(err == sizeof(struct ring_element));

	header = (struct ring_element *)dst;
	header->type = type;
	header->length = size32;
	header->value = value;
	total_size = sizeof(struct ring_element);

	do {
		partial_size = actdbg_rb_put_claim(buf, &dst, size);
		memcpy(dst, data, partial_size);
		size -= partial_size;
		total_size += partial_size;
		data += partial_size;
	} while (size && partial_size);
	assert(size == 0);

	err = actdbg_rb_put_finish(buf, total_size);
	assert(err == 0);

	return 0;
}

int actdbg_rb_item_get(struct actdbg_rb *buf, uint16_t *type, uint8_t *value,
		      uint32_t *data32, uint8_t *size32)
{
	uint8_t *src, *data = (uint8_t *)data32;
	struct ring_element *header;
	uint32_t size, partial_size, total_size;
	int err;

	if (actdbg_rb_is_empty(buf)) {
		return -ACTDBG_ERR_EMPTY;
	}

	err = actdbg_rb_get_claim(buf, &src, sizeof(struct ring_element));
	assert(err == sizeof(struct ring_element));

	header = (struct ring_element *)src;

	if (data && (header->length > *size32)) {
		*size32 = header->length;
		actdbg_rb_get_finish(buf, 0);
		return -ACTDBG_ERR_NOMEM;
	}

	*size32 = header->length;
	*type = header->type;
	*value = header->value;
	total_size = sizeof(struct ring_element);

	size = *size32 * 4;

	do {
		partial_size = actdbg_rb_get_claim(buf, &src, size);
		if (data) {
			memcpy(data, src, partial_size);
			data += partial_size;
		}
		total_size += partial_size;
		size -= partial_size;
	} while (size && partial_size);

	err = actdbg_rb_get_finish(buf, total_size);
	assert(err == 0);

	return 0;
}