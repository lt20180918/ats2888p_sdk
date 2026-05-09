/*
 * Copyright (c) 2021 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for audio PA drivers and applications
 */

#ifndef HAL_ACTIONS_INCLUDE_DRIVERS_AUDIO_PA_H_
#define HAL_ACTIONS_INCLUDE_DRIVERS_AUDIO_PA_H_

/**
 * @brief Audio Interface
 * @defgroup audio_interface PA Interface
 * @ingroup audio_pa_apis
 * @{
 */

#include <errno.h>
#include <zephyr/device.h>

#ifdef __cplusplus
extern "C" {
#endif

#define CFG_AUDIO_PA_CALI_RE "audiopa%d.cali.re"
#define CFG_AUDIO_PA_CALI_F0 "audiopa%d.cali.f0"

/**
 * @brief Audio PA scene enumeration
 */
enum audio_pa_scene {
	AUDIO_PA_SCENE_MUSIC = 0,
	AUDIO_PA_SCENE_RECEIVER,

	AUDIO_PA_NUM_SCENES,
};

/**
 * @brief Audio PA fade direction enumeration
 */
enum audio_pa_fade_dir {
	AUDIO_PA_FADE_IN = 0,
	AUDIO_PA_FADE_OUT,
};

/**
 * @brief Audio PA configuration structure
 */
struct audio_pa_param {
	enum audio_pa_scene scene;
	uint8_t sample_rate; /* Number of audio samples per second, measured in KHz */
	uint8_t bit_depth;   /* Resolution of each audio sample, like 16 bits */
	uint8_t channel_num; /* Number of audio channels */
};

/**
 * @typedef audio_pa_open_api
 * @brief Callback API to open audio PA
 * See audio_pa_open() for argument description
 */
typedef int (*audio_pa_open_api)(const struct device *dev,
		const struct audio_pa_param *param);

/**
 * @typedef audio_pa_close_api
 * @brief Callback API to close audio PA
 * See audio_pa_close() for argument description
 */
typedef int (*audio_pa_close_api)(const struct device *dev);

/**
 * @typedef audio_pa_start_api
 * @brief Callback API to start audio PA
 * See audio_pa_start() for argument description
 */
typedef int (*audio_pa_start_api)(const struct device *dev);

/**
 * @typedef audio_pa_stop_api
 * @brief Callback API to stop audio PA
 * See audio_pa_close() for argument description
 */
typedef int (*audio_pa_stop_api)(const struct device *dev);

/**
 * @typedef audio_pa_calibrate_api
 * @brief Callback API to do audio PA calibration
 * See audio_pa_calibrate() for argument description
 */
typedef int (*audio_pa_calibrate_api)(const struct device *dev);

/**
 * @typedef audio_pa_set_volume_api
 * @brief Callback API to set audio PA volume
 * See audio_pa_set_volume() for argument description
 */
typedef int (*audio_pa_set_volume_api)(const struct device *dev, int volume);

/**
 * @typedef audio_pa_get_volume_api
 * @brief Callback API to get audio PA volume
 * See audio_pa_get_volume() for argument description
 */
typedef int (*audio_pa_get_volume_api)(const struct device *dev, int *volume);

/**
 * @typedef audio_pa_set_fade_api
 * @brief Callback API to set audio PA fade time and step
 * See audio_pa_set_fade() for argument description
 */
typedef int (*audio_pa_set_fade_api)(const struct device *dev,
		enum audio_pa_fade_dir dir, uint32_t time, uint32_t step);

/**
 * @brief Audio PA driver API
 */
struct audio_pa_driver_api {
	audio_pa_open_api open;
	audio_pa_close_api close;
	audio_pa_start_api start;
	audio_pa_stop_api stop;
	audio_pa_calibrate_api calibrate;
	audio_pa_set_volume_api set_volume;
	audio_pa_get_volume_api get_volume;
	audio_pa_set_fade_api set_fade;
};

/**
 * @brief Enable audio PA.
 *
 * @param dev Pointer to device structure.
 * @param param Pointer to audio_pa_param structure.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_open(const struct device *dev,
		const struct audio_pa_param *param)
{
	const struct audio_pa_driver_api *api = dev->api;

	return api->open(dev, param);
}

/**
 * @brief Disable audio PA.
 *
 * @param dev Pointer to device structure.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_close(const struct device *dev)
{
	const struct audio_pa_driver_api *api = dev->api;

	return api->close(dev);
}

/**
 * @brief Start audio PA.
 *
 * @param dev Pointer to device structure.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_start(const struct device *dev)
{
	const struct audio_pa_driver_api *api = dev->api;

	return api->start(dev);
}

/**
 * @brief Stop audio PA.
 *
 * @param dev Pointer to device structure.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_stop(const struct device *dev)
{
	const struct audio_pa_driver_api *api = dev->api;

	return api->stop(dev);
}

/**
 * @brief Audio PA calibration
 *
 * Must play mute file and establish audio link before calling this API.
 *
 * This API will caculate re (equivalent resistance) and f0 (resonant frequency)
 * and store these in NVRAM.
 *
 * @param dev Pointer to device structure.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_calibrate(const struct device *dev)
{
	const struct audio_pa_driver_api *api = dev->api;

	if (api->calibrate) {
		return api->calibrate(dev);
	}

	return -ENOTSUP;
}

/**
 * @brief Set audio PA volume.
 *
 * @param dev Pointer to device structure.
 * @param volume Volume to set measured in dB.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_set_volume(const struct device *dev, int volume)
{
	const struct audio_pa_driver_api *api = dev->api;

	if (api->set_volume) {
		return api->set_volume(dev, volume);
	}

	return -ENOTSUP;
}

/**
 * @brief Get audio PA volume.
 *
 * @param dev Pointer to device structure.
 * @param volume Address to store the volume measured in dB.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_get_volume(const struct device *dev, int *volume)
{
	const struct audio_pa_driver_api *api = dev->api;

	if (api->get_volume) {
		return api->get_volume(dev, volume);
	}

	return -ENOTSUP;
}

/**
 * @brief Set audio PA fade time and step.
 *
 * @param dev Pointer to device structure.
 * @param dir Fade direction.
 * @param time Fade time in milliseconds, set 0 to disable fade.
 * @param step Fade step in dB, set 0 to use default value.
 *
 * @retval 0 on success else negative errno code.
 */
static inline int audio_pa_set_fade(const struct device *dev,
		enum audio_pa_fade_dir dir, uint32_t time, uint32_t step)
{
	const struct audio_pa_driver_api *api = dev->api;

	if (api->set_fade) {
		return api->set_fade(dev, dir, time, step);
	}

	return -ENOTSUP;
}

#ifdef __cplusplus
}
#endif

/**
 * @} end defgroup audio_pa_apis
 */

#endif  /* HAL_ACTIONS_INCLUDE_DRIVERS_AUDIO_PA_H_ */
