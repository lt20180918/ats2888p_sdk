/*
 * Copyright (c) 2020 Actions Technology Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <drivers/audio/audio_pa.h>
#include <audio_hal.h>

#define SMARTPA_DT_NODE   DT_ALIAS(smartpa)
#define SMARTPA_I2S_BUSID DT_PROP_OR(SMARTPA_DT_NODE, i2s_busid, -1)

static inline uint32_t _smartpa_channel_type(void)
{
#if SMARTPA_I2S_BUSID == 0
	return AUDIO_CHANNEL_I2STX;
#elif SMARTPA_I2S_BUSID == 1
	return AUDIO_CHANNEL_I2STX1;
#elif SMARTPA_I2S_BUSID == 2
	return AUDIO_CHANNEL_I2STX2;
#elif SMARTPA_I2S_BUSID == 3
	return AUDIO_CHANNEL_I2STX3;
#elif SMARTPA_I2S_BUSID == 4
	return AUDIO_CHANNEL_I2STX4;
#elif SMARTPA_I2S_BUSID == 5
	return IS_ENABLED(CONFIG_SOC_SERIES_FALCON) ?
			(AUDIO_CHANNEL_DAC|AUDIO_CHANNEL_I2STX5) : AUDIO_CHANNEL_I2STX5;
#else
	return AUDIO_CHANNEL_DAC;
#endif
}

void * hal_audio_pa_open(audio_pa_init_param_t *init_param)
{
	const struct device * dev = DEVICE_DT_GET_OR_NULL(SMARTPA_DT_NODE);
	if (!device_is_ready(dev))
		return NULL;

	if (init_param->channel_type != _smartpa_channel_type())
		return NULL;

	struct audio_pa_param pa_param = {
		.scene = AUDIO_PA_SCENE_MUSIC,
		.sample_rate = init_param->sample_rate,
		.bit_depth = init_param->data_width,
		.channel_num = (init_param->channel_mode == MONO_MODE) ? 1 : 2,
	};

	if (audio_pa_open(dev, &pa_param))
		return NULL;

	return (void *)dev;
}

void hal_audio_pa_close(void *handle)
{
	const struct device * dev = DEVICE_DT_GET_OR_NULL(SMARTPA_DT_NODE);
	if (handle == NULL || handle != dev)
		return;

	audio_pa_close(dev);
}

void hal_audio_pa_start(void *handle)
{
	const struct device * dev = DEVICE_DT_GET_OR_NULL(SMARTPA_DT_NODE);
	if (handle == NULL || handle != dev)
		return;

	audio_pa_start(dev);
}

void hal_audio_pa_stop(void *handle)
{
	const struct device * dev = DEVICE_DT_GET_OR_NULL(SMARTPA_DT_NODE);
	if (handle == NULL || handle != dev)
		return;

	audio_pa_stop(dev);
}
