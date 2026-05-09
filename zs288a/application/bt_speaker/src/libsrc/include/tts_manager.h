/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file tts manager interface
 */
 

#ifndef __TTS_MANAGER_H__
#define __TTS_MANAGER_H__

/** tts file storage medium */
enum tts_storage_medium_e
{
	/** tts file storage in sdfs on nor*/
	TTS_STORAGE_SDFS = 1,
	/** tts file storage in fatfs on sdcard*/
	TTS_STORAGE_SDCARD = 2,
};

/** tts event */
typedef enum 
{
	TTS_EVENT_START_PLAY_TTS = 1,

	TTS_EVENT_START_PLAY_TIP = 2,
		
	TTS_EVENT_STOP_PLAY_TTS = 3,

	TTS_EVENT_STOP_PLAY_TIP = 4,
} tts_event_e;

/** tts config */
typedef struct tts_config 
{
	/** tts media storage type link:tts_storage_medium_e */
	uint32_t tts_storage_media;
	/** default path of tts file*/
	const uint8_t *tts_def_path;
}tts_config_t;

typedef void (*tts_player_callback)(tts_event_e, void**);

#ifdef CONFIG_TTS_MANAGER
/**
 * @brief: check if there are any tts is being played at present.
 *
 * @returns: 1, if there is a tts being played now.
 *           0, if no tts is being played.
 */
int tts_player_is_playing(void);

/**
 * @brief set tts volume
 *
 * @return the new volume after set. 
 *  new volume could be the same as before is volume limitation is reached.
 */
int tts_player_set_volume(int volume);

/**
 * @brief: start playing tts
 *
 * Start playing specified tts file. 
 * If there are other tts is being played at this function call, the new tts will
 * be added to a list and will be automatically played after current tts finished.
 *
 * @param file_name: tts file name to play
 * @param callback: tts_player_callback
 *                  this function will be invoked before tts playing start and after tts playing stop, set NULL if no need.
 * @param sync_time: bluetooth clock, used to sync play, set UINT64_MAX if no need
 * @param cb_arg: argument of tts_player_callback, it will be passed to tts_player_callback when invoked.
 * @param is_num_string: play number string or not, set true if file_name is a number string
 *
 * @return 0 if invoking successful.
 * @return errCode if invoking unsuccessful.
 */
int tts_player_play(const uint8_t *file_name, tts_player_callback callback, void *cb_arg, uint64_t sync_time, bool is_num_string);


/**
 * @brief: stop playing tts
 *
 * Stop tts playing immediatly and clear tts wait list.
 *
 */
void tts_player_stop(void);

/**
 * @brief tts manager init funcion
 *
 * This routine calls init tts manager ,called by main
 *
 * @return 0 if invoked succsess.
 * @return others if invoked failed.
 */

int tts_manager_init(const tts_config_t *config);


/**
 * @brief tts manager deinit funcion
 *
 * This routine calls deinit tts manager ,called by main ,release all tts manager resource.
 *
 * @return 0 if invoked succsess.
 * @return others if invoked failed.
 */

int tts_manager_deinit(void);
/**
 * @brief lock tts manager
 *
 * This routine is to lock tts manager, new tts will be droped if tts manager is locked
 * only affects tts, nothing to do with tip
 * If users do not want to play TTS for a period of time, call this routine to lock tts mangaer.
 *
 * @return N/A
 */

void tts_manager_lock(void);

/**
 * @brief unlock tts manager
 *
 * unlock tts manager
 *
 * @return N/A
 */

void tts_manager_unlock(void);

/**
 * @brief get tts manager state
 *
 * check if tts manager was locked
 *
 * @return true tts manager is locked
 * @return false tts manager is unlocked
 */

bool tts_manager_is_locked(void);

/**
 * @brief start playing tip tone
 *
 * This routine calls to play tip tone and stop the last one
 *
 * @param tip_name url for tip tone which tip user want to play
 * @param sync_time bluetooth clock, time to start play in bt clock, set to UINT64_MAX if no need sync
 * @param callback: tts_player_callback
 *                  this function will be invoked before tip playing start and after tip playing stop, set NULL if no need.
 * @param cb_arg: argument of tts_player_callback, it will be passed to tts_player_callback when invoked.
 *
 * @return 0 if invoked succsess.
 * @return others if invoked failed.
 */
int tip_player_play(uint8_t *tip_name, tts_player_callback callback, void *cb_arg, uint64_t sync_time);


/**
 * @brief stop playing tip tone
 *
 * This routine calls to interrupt current tip tone
 *
 * @return 0 if invoked succsess.
 * @return others if invoked failed.
 */
int tip_player_stop(void);

/**
 * @brief set tip tone volume
 *
 * @return the new volume after set. 
 *  new volume could be the same as before is volume limitation is reached.
 */
int tip_player_set_volume(int volume);

#else
inline int tts_player_is_playing(void)
{
	return -1;
}

inline int tts_player_set_volume(int volume)
{
	return -1;
}

inline int tts_player_play(const uint8_t *file_name, tts_player_callback callback, void *cb_arg, uint64_t sync_time, bool is_num_string)
{
	return -1;
}

inline void tts_player_stop(void)
{}

inline int tts_manager_init(const tts_config_t *config)
{
	return -1;
}

inline int tts_manager_deinit(void)
{
	return -1;
}

inline void tts_manager_lock(void)
{}

inline void tts_manager_unlock(void)
{}

inline bool tts_manager_is_locked(void)
{
	return 0;
}

inline int tip_player_play(uint8_t *tip_name, tts_player_callback callback, void *cb_arg, uint64_t sync_time)
{
	return -1;
}

inline int tip_player_stop(void)
{
	return -1;
}


inline int tip_player_set_volume(int volume)
{
	return -1;
}

#endif

#endif
