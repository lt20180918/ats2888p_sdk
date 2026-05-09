/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief karaoke service
*/

#ifndef KARAOKE_SERVICE_H_
#define KARAOKE_SERVICE_H_

#include <media_service.h>
#include <media_service_inner.h>

void *karaoke_service_open(media_srv_init_param_t *srv_param);

int karaoke_service_play(void *handle);

int karaoke_service_data_process(void *handle);

int karaoke_service_heavy_data_process(void *handle);

int karaoke_service_pause(void *handle);

int karaoke_service_resume(void *handle);

int karaoke_service_stop(void *handle_param);

int karaoke_service_close(void *handle_param);

int karaoke_service_get_parameter(void *handle, media_param_t *param);

int karaoke_service_set_parameter(void *handle, media_param_t *param);

int karaoke_service_dump_data(void *handle, media_data_dump_info_t *info);

#endif /* KARAOKE_SERVICE_H_ */
