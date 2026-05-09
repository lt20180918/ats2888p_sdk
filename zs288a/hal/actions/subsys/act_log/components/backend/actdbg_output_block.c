/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "actdbg_backend.h"
#include <crc.h>
/**
 * @cond INTERNAL_HIDDEN
 *
 * These are for internal use only, so skip these in
 * public documentation.
 */

#define RAMDUMP_BEGIN_STR			"BEGIN#"
#define RAMDUMP_END_STR				"END#"
#define RAMDUMP_ERROR_STR			"ERROR CANNOT DUMP#"
#define RAMDUMP_CRC32_STR			"CRC32#"
#define RAMDUMP_BLOCK_CRC32_STR		"BLOCK#"
#define RAMDUMP_BLOCK_SIZE  (2048)

void actdbg_output_block_start(struct actdbg_block_stream_ctx *ctx)
{
	int len = snprintk(ctx->log_buf, ctx->log_buf_size, "\r\n %sRAMDUMP_BEGIN_STR\r\n", ctx->prefix);
	ctx->stream_cb((uint8_t*)ctx->log_buf, len);
}

void actdbg_output_block_end(struct actdbg_block_stream_ctx *ctx)
{
	int len;

	if (ctx->item_cnt != 0){
		len = snprintk(ctx->log_buf, ctx->log_buf_size, "%sRAMDUMP_BLOCK_CRC32_STR%d# 0x%x \n", \
			ctx->prefix, ctx->block_cnt, (unsigned int)ctx->crc_block_value);
		ctx->stream_cb((uint8_t*)ctx->log_buf, len);
	}

	if (ctx->error != 0) {
		len = snprintk(ctx->log_buf, ctx->log_buf_size, "%sRAMDUMP_ERROR_STR\r\n", ctx->prefix);
		ctx->stream_cb((uint8_t*)ctx->log_buf, len);
	}

	len = snprintk(ctx->log_buf, ctx->log_buf_size, "%sRAMDUMP_CRC32_STR 0x%x\n", ctx->prefix, (unsigned int)ctx->crc_value);
	ctx->stream_cb((uint8_t*)ctx->log_buf, len);

	len = snprintk(ctx->log_buf, ctx->log_buf_size, "%sRAMDUMP_END_STR\r\n", ctx->prefix);
	ctx->stream_cb((uint8_t*)ctx->log_buf, len);
}

void actdbg_output_block(struct actdbg_block_stream_ctx *ctx, uint8_t *buf, uint32_t buflen)
{
	uint8_t log_ptr = 0;
	size_t remaining = buflen;
	size_t i = 0;
	int len;

	if ((buf == NULL) || (buflen == 0)) {
		ctx->error = -EINVAL;
		remaining = 0;
		return;
	}

	ctx->crc_value = utils_crc32(ctx->crc_value, buf, buflen);
	ctx->crc_block_value = 0;

	while (remaining > 0) {
		if (hex2char(buf[i] >> 4, &ctx->log_buf[log_ptr]) < 0) {
			ctx->error = -EACCES;
			break;
		}
		log_ptr++;

		if (hex2char(buf[i] & 0xf, &ctx->log_buf[log_ptr]) < 0) {
			ctx->error = -EACCES;
			break;
		}
		log_ptr++;

		i++;
		remaining--;

		//printk("log_ptr %d  %d remaining %d\n", log_ptr, ctx->log_buf_size, remaining);

		if ((log_ptr >= ctx->log_buf_size) || (remaining == 0)) {
			ctx->log_buf[log_ptr] = '\n';
			ctx->log_buf[log_ptr + 1] = '\0';

			ctx->crc_block_value = utils_crc32(ctx->crc_block_value, (const uint8_t *)ctx->log_buf, log_ptr);

			len = snprintk(ctx->data_buf, ctx->data_buf_size, "%s", ctx->prefix);
			ctx->stream_cb((uint8_t *)ctx->data_buf, len);
			ctx->stream_cb((uint8_t *)ctx->log_buf, strlen(ctx->log_buf));
			log_ptr = 0;

			ctx->item_cnt++;
			if(ctx->item_cnt == (RAMDUMP_BLOCK_SIZE / ctx->log_buf_size) || (remaining == 0)){
				len = snprintk(ctx->log_buf, ctx->log_buf_size, "%sRAMDUMP_BLOCK_CRC32_STR%d#" "0x%x\n", \
					ctx->prefix, ctx->block_cnt, (unsigned int)ctx->crc_block_value);
				ctx->stream_cb((uint8_t *)ctx->log_buf, len);
				ctx->block_cnt++;
				ctx->item_cnt = 0;
				ctx->crc_block_value = 0;
			}
		}
	}
}

