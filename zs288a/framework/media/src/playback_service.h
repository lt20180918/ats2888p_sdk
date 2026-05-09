/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief playback service
*/

#ifndef PLAYBACK_SERVICE_H_
#define PLAYBACK_SERVICE_H_

#include <media_service.h>
#include <media_service_inner.h>

void *playback_service_open(media_srv_init_param_t *srv_param);

int playback_service_play(void *handle);

int playback_service_data_process(void *handle);

int playback_service_heavy_data_process(void *handle);

int playback_service_pause(void *handle);

int playback_service_resume(void *handle);

int playback_service_seek(void *handle, media_seek_info_t *info, seek_stage_e seek_stage);

int playback_service_stop(void *handle_param);

int playback_service_close(void *handle_param);

int playback_service_dump_data(void *handle, media_data_dump_info_t *info);

int playback_service_addt_set(void *handle, uint8_t cmd, void *param);

int playback_service_get_parameter(void *handle, media_param_t *param);

int playback_service_set_parameter(void *handle, media_param_t *param);

int playback_get_simple_decode_info(void *handle, uint8_t *sample_rate, uint8_t *channels);


#endif /* PLAYBACK_SERVICE_H_ */
