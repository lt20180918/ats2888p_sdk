/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief capture service
*/

#ifndef CAPTURE_SERVICE_H_
#define CAPTURE_SERVICE_H_

#include <media_service.h>

void *capture_service_open(media_srv_init_param_t *srv_param);

int capture_service_play(void *handle);

int capture_service_data_process(void *handle);

int capture_service_heavy_data_process(void *handle);

int capture_service_pause(void *handle);

int capture_service_resume(void *handle);

int capture_service_stop(void *handle_param);

int capture_service_close(void *handle_param);

int capture_service_get_parameter(void *handle, media_param_t *param);

int capture_service_set_parameter(void *handle, media_param_t *param);

int capture_service_get_global_parameter(void *handle, media_param_t *param);

int capture_service_dump_data(void *handle, media_data_dump_info_t *info);

void capture_aec_realign(void *handle);

int capture_get_simple_encode_info(void *handle, uint8_t *sample_rate, uint8_t *channels);

#endif /* CAPTURE_SERVICE_H_ */
