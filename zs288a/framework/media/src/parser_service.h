/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief parser service
*/

#ifndef PARSER_SERVICE_H_
#define PARSER_SERVICE_H_

#include <arithmetic.h>
#include <media_service.h>
#include <acts_ringbuf.h>

typedef struct {
	asparse_info_t    ap_info;
	asparse_bs_info_t bs_info;
    int sub_format;

	/* store request/feedback from codec */
	struct dsp_session_buf *evtbuf;
} parser_public_info_t;

void *parser_service_open(media_srv_init_param_t *srv_param);

parser_public_info_t *parser_service_get_public_info(void *handle);
bool parser_service_check_eof(void *handle);

#endif /* PARSER_SERVICE_H_ */
