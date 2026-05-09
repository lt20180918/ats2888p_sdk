/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief audio system.
*/
#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <audio_system.h>
#include <audio_record.h>
#include <audio_track.h>
#include <audio_hal.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <property_manager.h>


#define CFG_AUDIO_VOLUME           "AUDIO_VOLUME"
#define CFG_TTS_VOLUME            	"TTS_VOLUME"
#define CFG_TIP_VOLUME            	"TIP_VOLUME"
#define CFG_GUITAR_VOLUME         "GUITAR_VOLUME"
#define CFG_USOUND_LIVE_DOWN_VOLUME 	"USOUND_LIVE_DOWN_VOLUME"
#define CFG_USOUND_LIVE_UP_VOLUME 	"USOUND_LIVE_UP_VOLUME"
#define CFG_SYSTEM_VOLUME         "SYSTEM_VOLUME"
#define CFG_MONITOR_VOLUME         "MONITOR_VOLUME"
#define CFG_LINEOUT_VOLUME         "LINEOUT_VOLUME"

#define CFG_MIC_LOW_FREQ_VOLUME         "MIC_VOLUME_LOW_FREQ"
#define CFG_MIC_HIGH_FREQ_VOLUME 	      "MIC_VOLUME_HIGH_FREQ"
#define CFG_GUITAR_LOW_FREQ_VOLUME     	"GUITAR_VOLUME_LOW_FREQ"
#define CFG_GUITAR_HIGH_FREQ_VOLUME     "GUITAR_VOLUME_HIGH_FREQ"
#define CFG_MUSIC_LOW_FREQ_VOLUME       "MUSIC_VOLUME_LOW_FREQ"
#define CFG_MUSIC_HIGH_FREQ_VOLUME      "MUSIC_VOLUME_HIGH_FREQ"


#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "audio system"

struct audio_system_t *audio_system;

int audio_system_set_output_sample_rate(int value)
{
	if (!audio_system)
		return -ESRCH;

	audio_system->output_sample_rate = value;

	return 0;
}

int audio_system_get_output_sample_rate(void)
{
	if (!audio_system)
		return -ESRCH;

	return audio_system->output_sample_rate;
}

int audio_system_set_stream_mute(int stream_type, int mute)
{
	struct audio_track_t *audio_track = NULL;
	int ret = -ESRCH;

	if (!audio_system)
		return -ESRCH;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		audio_track = audio_system->audio_track_pool[i];
		if (audio_track && audio_track->stream_type == stream_type) {
			ret = audio_track_set_mute(audio_track, mute);
		}
	}

	return ret;
}

int audio_system_get_stream_mute(int stream_type)
{
	struct audio_track_t *audio_track = NULL;
	int ret = -ESRCH;

	if (!audio_system)
		return -ESRCH;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		audio_track = audio_system->audio_track_pool[i];
		if (audio_track && audio_track->stream_type == stream_type) {
			ret = audio_track_get_volume(audio_track);
			break;
		}
	}

	return (ret == 0) ? 1 : 0;
}

int audio_system_mute_microphone(int value)
{
	struct audio_record_t *audio_record = NULL;

	if (!audio_system)
		return -ESRCH;

	audio_system->microphone_muted = value;

	for (int i = 0; i < MAX_AUDIO_RECORD_NUM; i++) {
		audio_record = audio_system->audio_record_pool[i];
		if (audio_record) {
			audio_record->muted = audio_system->microphone_muted;
		}
	}

	return 0;
}

int audio_system_get_microphone_muted(void)
{
	if (!audio_system)
		return -ESRCH;

	return audio_system->microphone_muted ? 1 : 0;
}

int audio_system_register_track(struct audio_track_t *audio_track)
{
	if (!audio_system)
		return -ESRCH;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		if (!audio_system->audio_track_pool[i]) {
			audio_system->audio_track_pool[i] = audio_track;
			audio_system->audio_track_num++;
			SYS_LOG_INF(" %p index %d\n", audio_track, i);
			break;
		}
	}

	return 0;
}

int audio_system_update_share_track_num(struct audio_track_t *audio_track, int8_t value)
{
	if (!audio_system)
		return -ESRCH;

	if (value == 0)
	    return audio_system->share_track_num;

	audio_system->share_track_num += value;

	if (audio_system->share_track_num < 0)
	    audio_system->share_track_num = 0;

	SYS_LOG_INF("num:%d", audio_system->share_track_num);

	return audio_system->share_track_num;
}

int audio_system_mutex_lock(void)
{
	if (!audio_system)
		return -ESRCH;

	return os_mutex_lock(&audio_system->audio_system_mutex, OS_FOREVER);
}

int audio_system_mutex_unlock(void)
{
	if (!audio_system)
		return -ESRCH;

	os_mutex_unlock(&audio_system->audio_system_mutex);
	return 0;
}

struct audio_track_t *audio_system_get_track(void)
{
	if (!audio_system)
		return NULL;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		if (audio_system->audio_track_pool[i]) {
			return audio_system->audio_track_pool[i];
		}
	}

	return NULL;
}

struct audio_track_t *audio_system_get_track_by_streamtype(int stream_type)
{
	if (!audio_system)
		return NULL;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		if (audio_system->audio_track_pool[i]) {
		    if (audio_system->audio_track_pool[i]->stream_type == stream_type)
			    return audio_system->audio_track_pool[i];
		}
	}

	return NULL;
}

struct audio_track_t *audio_system_get_music_track(void)
{
	if (!audio_system)
		return NULL;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		if (audio_system->audio_track_pool[i]) {
		    if (audio_system->audio_track_pool[i]->stream_type != AUDIO_STREAM_TTS
				&& audio_system->audio_track_pool[i]->stream_type != AUDIO_STREAM_TIP
				&& audio_system->audio_track_pool[i]->stream_type != AUDIO_STREAM_SUBWOOFER) {
			    return audio_system->audio_track_pool[i];
			}
		}
	}

	return NULL;
}

int audio_system_unregister_track(struct audio_track_t *audio_track)
{
	int ret = -ENXIO;

	if (!audio_system)
		return -ESRCH;

	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		if (audio_system->audio_track_pool[i] == audio_track) {
			audio_system->audio_track_pool[i] = NULL;
			audio_system->audio_track_num--;
			SYS_LOG_INF(" %p index %d\n", audio_track, i);
			ret = 0;
			break;
		}
	}

	return 0;
}

int audio_system_register_record(struct audio_record_t *audio_record)
{
	int ret = -EAGAIN;

	if (!audio_system)
		return -ESRCH;

	for (int i = 0; i < MAX_AUDIO_RECORD_NUM; i++) {
		if (!audio_system->audio_record_pool[i]) {
			audio_system->audio_record_pool[i] = audio_record;
			audio_system->audio_record_num++;
			SYS_LOG_INF(" %p index %d\n", audio_record, i);
			ret = 0;
			break;
		}
	}

	return ret;
}

int audio_system_unregister_record(struct audio_record_t *audio_record)
{
	int ret = -ENXIO;

	if (!audio_system)
		return -ESRCH;

	for (int i = 0; i < MAX_AUDIO_RECORD_NUM; i++) {
		if (audio_system->audio_record_pool[i] == audio_record) {
			audio_system->audio_record_pool[i] = NULL;
			SYS_LOG_INF(" %p index %d\n", audio_record, i);
			audio_system->audio_record_num--;
			ret = 0;
			break;
		}
	}
	return ret;
}

static void _audio_system_get_volume_config(const char *name, uint8_t *volume)
{
#ifdef CONFIG_PROPERTY
	char temp[8];

	memset(temp, 0, sizeof(temp));

	int ret = property_get(name, temp, sizeof(temp));

	if (ret >= 0) {
		*volume = atoi(temp);
	} else {
	    *volume = DEFAULT_VOLUME;
	}

	SYS_LOG_INF(" %s  %d\n", name, *volume);
#endif

}

static int _audio_system_save_volume(const char *name, uint8_t volume)
{
	char temp[5];

	if (!audio_policy_check_save_volume_to_nvram()) {
		return 0;
	}

	snprintf(temp, sizeof(temp), "%d", volume);

#ifdef CONFIG_PROPERTY
	return property_set(name, temp, strlen(temp) + 1);
#else
	return 0;
#endif
}

static int _audio_system_get_mixvol_config(const char *name, uint8_t *mixvol)
{
#ifdef CONFIG_PROPERTY
	char temp[8];

	memset(temp, 0, sizeof(temp));

	int ret = property_get(name, temp, sizeof(temp));

	if (ret >= 0) {
		*mixvol = atoi(temp);
	} else {
	    *mixvol = 100;
	}

	SYS_LOG_INF(" %s  %d\n", name, *mixvol);
#endif
	return 0;
}

int audio_system_save_mixvol_config(u8_t mixvol)
{
	return _audio_system_save_volume(CFG_MIXER_VOLUME, mixvol);
}

static int is_bgmusic_stream_type(int stream_type)
{
    int ret = 0;

    switch(stream_type) {
    case AUDIO_STREAM_MUSIC:
    case AUDIO_STREAM_LOCAL_MUSIC:
    case AUDIO_STREAM_LINEIN:
    case AUDIO_STREAM_I2S_RX0:
    case AUDIO_STREAM_I2S_RX1:
    case AUDIO_STREAM_SPDIF_RX:
    case AUDIO_STREAM_USOUND:
    case AUDIO_STREAM_TWS:
    case AUDIO_STREAM_TWS_MIC:
    case AUDIO_STREAM_AURACAST:
    case AUDIO_STREAM_AURACAST_MIC:
    case AUDIO_STREAM_LE_AUDIO:
    case AUDIO_STREAM_LE_AUDIO_MUSIC:
    case AUDIO_STREAM_LE_AUDIO_GAME:
        ret = 1;
        break;
    default:
        break;
    }
    return ret;
}

int audio_system_set_stream_volume(int stream_type, int volume)
{
	struct audio_track_t *audio_track = NULL;
    int max_volume = audio_policy_get_max_volume(stream_type);
    int min_volume = audio_policy_get_min_volume(stream_type);
	int ret = 0;

	if (!audio_system) {
		return -ESRCH;
	}

	//uniform volume
	if (is_bgmusic_stream_type(stream_type)) {
		stream_type = AUDIO_STREAM_DEFAULT;
	}
    if (volume >= max_volume) {
		volume = max_volume;
        ret = MAX_VOLUME_VALUE;
	} else if (volume <= min_volume) {
		volume = min_volume;
        ret = MIN_VOLUME_VALUE;
	}
    SYS_LOG_INF("stream_type:%d volume:%d", stream_type, volume);

	os_mutex_lock(&audio_system->audio_system_mutex, OS_FOREVER);
	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		audio_track = audio_system->audio_track_pool[i];
		if (audio_track) {
			if ((audio_track->stream_type == AUDIO_STREAM_TTS) && audio_policy_check_tts_fixed_volume()) {
                continue;
			}
            if ((audio_track->stream_type == AUDIO_STREAM_TIP) && audio_policy_check_tip_fixed_volume()) {
                continue;
			}

			if (audio_track->stream_type == stream_type || stream_type == AUDIO_STREAM_DEFAULT) {
				audio_track_set_volume(audio_track, volume);
			}
		}
	}
	os_mutex_unlock(&audio_system->audio_system_mutex);

	if (stream_type == AUDIO_STREAM_VOICE || stream_type == AUDIO_STREAM_DEFAULT) {
	    audio_system->audio_volume.voice_volume = volume;
	}

	if (stream_type == AUDIO_STREAM_MUSIC || stream_type == AUDIO_STREAM_DEFAULT) {
	    audio_system->audio_volume.music_volume = volume;
	}

    if (stream_type == AUDIO_STREAM_SYSTEM) {
	    audio_system->audio_volume.system_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_MONITOR) {
	    audio_system->audio_volume.monitor_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_LINEOUT) {
	    audio_system->audio_volume.lineout_volume = volume;
	}

    if (stream_type == AUDIO_STREAM_USOUND_LIVE_DOWN) {
	    audio_system->audio_volume.usound_live_down_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_USOUND_LIVE_UP) {
	    audio_system->audio_volume.usound_live_up_volume = volume;
	}

	if (stream_type == AUDIO_STREAM_MIC_IN) {
	    audio_system->audio_volume.mic_in_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_GUITAR) {
	    audio_system->audio_volume.guitar_volume = volume;
	}

    if (stream_type == AUDIO_STREAM_MIC_LOW_FREQ) {
	    audio_system->audio_volume.mic_lf_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_MIC_HIGH_FREQ) {
	    audio_system->audio_volume.mic_hf_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_GUITAR_LOW_FREQ) {
	    audio_system->audio_volume.guitar_lf_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_GUITAR_HIGH_FREQ) {
	    audio_system->audio_volume.guitar_hf_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_MUSIC_LOW_FREQ) {
	    audio_system->audio_volume.music_lf_volume = volume;
	}
    if (stream_type == AUDIO_STREAM_MUSIC_HIGH_FREQ) {
	    audio_system->audio_volume.music_hf_volume = volume;
	}

	if (is_bgmusic_stream_type(stream_type) || (stream_type == AUDIO_STREAM_VOICE) || (stream_type == AUDIO_STREAM_DEFAULT)) {
        SYS_LOG_INF("volume: %d %d ret %d ok\n", volume, stream_type, ret);

        if (volume < audio_system->min_volume)
		    volume = audio_system->min_volume;
	    if(volume > audio_system->max_volume)
		    volume = audio_system->max_volume;

		if (!audio_policy_check_tts_fixed_volume()) {
			audio_system->audio_volume.tts_volume = volume;
			//SYS_LOG_INF("tts volume: %d ok\n", volume);
		}
        if (!audio_policy_check_tip_fixed_volume()) {
			audio_system->audio_volume.tip_volume = volume;
			//SYS_LOG_INF("tip volume: %d ok\n", volume);
		}
	}

	if (!audio_policy_check_save_volume_to_nvram()) {
		return ret;
	}

#ifdef CONFIG_PROPERTY
	property_set(CFG_AUDIO_VOLUME, (char*)&audio_system->audio_volume, sizeof(audio_system->audio_volume));
#endif

	return ret;
}

int audio_system_set_stream_volume_db(int stream_type, int volume_db)
{
	struct audio_track_t *audio_track = NULL;
	int ret = 0;

	if (!audio_system)
		return -ESRCH;

	os_mutex_lock(&audio_system->audio_system_mutex, OS_FOREVER);
	for (int i = 0; i < MAX_AUDIO_TRACK_NUM; i++) {
		audio_track = audio_system->audio_track_pool[i];
		if (audio_track &&
					 (audio_track->stream_type == stream_type
						|| stream_type == AUDIO_STREAM_DEFAULT)) {
			audio_track_set_volume_db(audio_track, volume_db);
		}
	}
	os_mutex_unlock(&audio_system->audio_system_mutex);

	SYS_LOG_INF("volume_db: %d %d ret %d ok\n", volume_db, stream_type, ret);
	return ret;
}

int audio_system_get_current_volume(int stream_type)
{
	int volume = 0;

	if (!audio_system)
		return -ESRCH;

	volume = audio_system_get_stream_volume(stream_type);
	return volume;
}

int audio_system_get_current_pa_volume(int stream_type)
{
	int volume = 0;
	int pa_volume = 0;

	if (!audio_system)
		return -ESRCH;

	volume = audio_system_get_stream_volume(stream_type);
	pa_volume = audio_policy_get_pa_volume(stream_type, volume);
	return pa_volume;
}

int audio_system_get_current_da_volume(int stream_type)
{
	int volume = 0;
	int da_volume = 0;

	if (!audio_system)
		return -ESRCH;

	volume = audio_system_get_stream_volume(stream_type);
	da_volume = audio_policy_get_da_volume(stream_type, volume);
	return da_volume;
}

int audio_system_get_stream_volume(int stream_type)
{
	int volume = 0;

	if (!audio_system)
		return -ESRCH;
	//uniform volume
	if ((is_bgmusic_stream_type(stream_type))) {
		stream_type = AUDIO_STREAM_DEFAULT;
	}

	switch (stream_type) {
	case AUDIO_STREAM_VOICE:
		volume = audio_system->audio_volume.voice_volume;
		break;
	case AUDIO_STREAM_TTS:
	case AUDIO_STREAM_TIP:
		volume = audio_system->audio_volume.tts_volume;
		break;
    case AUDIO_STREAM_USOUND_LIVE_DOWN:
	    volume = audio_system->audio_volume.usound_live_down_volume;
    	break;
    case AUDIO_STREAM_USOUND_LIVE_UP:
	    volume = audio_system->audio_volume.usound_live_up_volume;
    	break;
	case AUDIO_STREAM_MIC_IN:
	    volume = audio_system->audio_volume.mic_in_volume;
	    break;
	case AUDIO_STREAM_GUITAR:
	    volume = audio_system->audio_volume.guitar_volume;
	    break;
    case AUDIO_STREAM_SYSTEM:
        volume = audio_system->audio_volume.system_volume;
        break;
    case AUDIO_STREAM_MONITOR:
        volume = audio_system->audio_volume.monitor_volume;
        break;
    case AUDIO_STREAM_LINEOUT:
        volume = audio_system->audio_volume.lineout_volume;
        break;

    case AUDIO_STREAM_MIC_LOW_FREQ:
        volume = audio_system->audio_volume.mic_lf_volume;
        break;
    case AUDIO_STREAM_MIC_HIGH_FREQ:
        volume = audio_system->audio_volume.mic_hf_volume;
        break;
    case AUDIO_STREAM_GUITAR_LOW_FREQ:
        volume = audio_system->audio_volume.guitar_lf_volume;
        break;
    case AUDIO_STREAM_GUITAR_HIGH_FREQ:
        volume = audio_system->audio_volume.guitar_hf_volume;
        break;
    case AUDIO_STREAM_MUSIC_LOW_FREQ:
        volume = audio_system->audio_volume.music_lf_volume;
        break;
    case AUDIO_STREAM_MUSIC_HIGH_FREQ:
        volume = audio_system->audio_volume.music_hf_volume;
        break;

	default:
		volume = audio_system->audio_volume.music_volume;
		break;
	}

	return volume;
}

int audio_system_set_mixvol(int incre, int is_set)
{
	u8_t new_val, old_val = audio_system->mixvol_perc;

	if (!audio_system)
		return -ESRCH;

	if (is_set) {
		new_val = incre;
	} else {
		new_val = old_val + incre;
	}

	if (new_val >= 100) {
		new_val = (u8_t)(incre > 0 ? 100 : 0);
	}
	audio_system->mixvol_perc = new_val;

	return ((new_val != old_val) ? 0 : -1);
}

u8_t audio_system_get_mixvol(void)
{
	if (!audio_system)
		return -ESRCH;

	return audio_system->mixvol_perc;
}

int audio_system_set_bgmratio(u8_t ratio)
{
	if (!audio_system)
		return -ESRCH;
	if (ratio > 100) {
		ratio = 100;
	}

	if (audio_system->bgm_ratio != ratio) {
		audio_system->bgm_ratio  = ratio;
		return 0;
	}

	return -1;
}

u8_t audio_system_get_bgmratio(void)
{
	if (!audio_system)
		return -ESRCH;

	return audio_system->bgm_ratio;
}

int audio_system_set_input_channel_gain(int stream_type, int channel, int a_gain, int d_gain)
{
	struct audio_record_t *audio_record = NULL;
	int ret = -ESRCH;

	if (!audio_system)
		return -ESRCH;
	for (int i = 0; i < MAX_AUDIO_RECORD_NUM; i++) {
		audio_record = audio_system->audio_record_pool[i];
		if (audio_record && audio_record->stream_type == stream_type) {
			ret = audio_record_set_channel_gain(audio_record, channel, a_gain, d_gain);
		}
	}

	return ret;
}

static struct audio_system_t global_audio_system;

int aduio_system_init(void)
{
    int ret;
    audio_volume_t *audio_volume;

	audio_system = &global_audio_system;
    audio_volume = &audio_system->audio_volume;

	memset(audio_system, 0, sizeof(struct audio_system_t));

	os_mutex_init(&audio_system->audio_system_mutex);

    _audio_system_get_volume_config(CFG_TTS_MIN_VOL, &audio_system->min_volume);
    _audio_system_get_volume_config(CFG_TTS_MAX_VOL, &audio_system->max_volume);

#ifdef CONFIG_PROPERTY
    ret = property_get(CFG_AUDIO_VOLUME, (char*)audio_volume, sizeof(audio_system->audio_volume));
    if(ret != sizeof(audio_system->audio_volume)) {
    	_audio_system_get_volume_config(CFG_BTPLAY_VOLUME, &audio_volume->music_volume);
    	_audio_system_get_volume_config(CFG_BTCALL_VOLUME, &audio_volume->voice_volume);
    	_audio_system_get_volume_config(CFG_TTS_VOLUME, &audio_volume->tts_volume);
        _audio_system_get_volume_config(CFG_TIP_VOLUME, &audio_volume->tip_volume);
        _audio_system_get_volume_config(CFG_USOUND_LIVE_DOWN_VOLUME, &audio_volume->usound_live_down_volume);
        _audio_system_get_volume_config(CFG_USOUND_LIVE_UP_VOLUME, &audio_volume->usound_live_up_volume);

    	_audio_system_get_volume_config(CFG_SYSTEM_VOLUME, &audio_volume->system_volume);
        _audio_system_get_volume_config(CFG_MONITOR_VOLUME, &audio_volume->monitor_volume);
        _audio_system_get_volume_config(CFG_LINEOUT_VOLUME, &audio_volume->lineout_volume);
    	_audio_system_get_volume_config(CFG_MIC_IN_VOLUME, &audio_volume->mic_in_volume);
        _audio_system_get_volume_config(CFG_GUITAR_VOLUME, &audio_volume->guitar_volume);

        _audio_system_get_volume_config(CFG_MIC_LOW_FREQ_VOLUME, &audio_volume->mic_lf_volume);
        _audio_system_get_volume_config(CFG_MIC_HIGH_FREQ_VOLUME, &audio_volume->mic_hf_volume);
        _audio_system_get_volume_config(CFG_GUITAR_LOW_FREQ_VOLUME, &audio_volume->guitar_lf_volume);
        _audio_system_get_volume_config(CFG_GUITAR_HIGH_FREQ_VOLUME, &audio_volume->guitar_hf_volume);
        _audio_system_get_volume_config(CFG_MUSIC_LOW_FREQ_VOLUME, &audio_volume->music_lf_volume);
        _audio_system_get_volume_config(CFG_MUSIC_HIGH_FREQ_VOLUME, &audio_volume->music_hf_volume);
    } else {
        SYS_LOG_INF("volume music: %d, btcall: %d, tts: %d, tip: %d, live down: %d, live up: %d\n",
            audio_volume->music_volume, audio_volume->voice_volume, audio_volume->tts_volume,
            audio_volume->tip_volume, audio_volume->usound_live_down_volume, audio_volume->usound_live_up_volume);
        SYS_LOG_INF("volume system: %d, monitor: %d, line out: %d, mic: %d, guitar: %d\n",
            audio_volume->system_volume, audio_volume->monitor_volume, audio_volume->lineout_volume,
            audio_volume->mic_in_volume, audio_volume->guitar_volume);
        SYS_LOG_INF("volume mic lf: %d, mic hf: %d, guitar lf: %d, guitar hf: %d, music lf: %d, music hf: %d\n",
            audio_volume->mic_lf_volume, audio_volume->mic_hf_volume,
            audio_volume->guitar_lf_volume, audio_volume->guitar_hf_volume,
            audio_volume->music_lf_volume, audio_volume->music_hf_volume);
    }
#endif // CONFIG_PROPERTY

	_audio_system_get_mixvol_config(CFG_MIXER_VOLUME, &audio_system->mixvol_perc);

	audio_system_set_mixvol(audio_system->mixvol_perc, 1);
	audio_system_set_bgmratio(100);
#ifdef CONFIG_FIXED_48KHZ_AUDIO_OUTPUT
	audio_system_set_output_sample_rate(48);
#endif
#ifdef CONFIG_FIXED_96KHZ_AUDIO_OUTPUT
	audio_system_set_output_sample_rate(96);
#endif

#if CONFIG_AUDIO_ACTS
    /* init audio hal */
    hal_audio_out_init();

	hal_audio_in_init();
#endif
	/* audio_flinger_init(); */

	return 0;
}
