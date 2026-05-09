
#ifndef _LIVE_H_
#define _LIVE_H_

#ifdef CONFIG_SYS_LOG
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "live"
#include <zephyr/logging/log.h>
#endif


#include <string.h>
#include <media_player.h>
#include <ringbuff_stream.h>
#include <audio_system.h>
#include <audio_policy.h>
#include <hotplug_manager.h>
#include <uacv1_hal.h>

#include "media_mem.h"
#include "bt_player_private.h"
#include "app_defines.h"


typedef struct usound_bg_info {
	u16_t mute : 1;
	u16_t playing : 1;
	u16_t download_start : 1;
	u16_t volume_level;
}usound_bg_info_t;

typedef struct live_context {
	media_player_t *player_up;
	u32_t rec_play_pause : 1;
	u32_t usound_mode : 1;
	u32_t playing : 1;
	u32_t need_resume_play : 1;
	u32_t media_opened : 1;
	u32_t volume_req_type : 2;		//?
	u32_t volume_req_level : 8;
	u32_t current_volume_level : 8;
	io_stream_t upload_stream;      //mic_record_stream --- usb_hid_hal.c usb_upload_stream

	uac_event_cb_t cb;
	usound_bg_info_t usound_bg_info;

	media_player_t *player;
	struct thread_timer monitor_timer;
	io_stream_t download_stream;		//speaker_stream --- download_stream
	struct audio_record_t *audio_record;
	u8_t sample_bits;
}live_context_t;


enum {
	MSG_LIVE_STREAM_START = BTPLAYER_CMD_MAX,
	MSG_LIVE_STREAM_STOP,
	MSG_LIVE_UPLOAD_START,
	MSG_LIVE_UPLOAD_STOP,
	MSG_LIVE_UPLOAD_RESTART,
};

live_context_t* live_get_context(void);

void live_enter_tws_mode(void);
void live_exit_tws_mode(void);
void live_msg_proc(struct app_msg *msg);
void live_register_uac_cb(uac_event_cb_t cb);
usound_bg_info_t * live_get_usound_bg_info(void);


void live_event_proc(struct app_msg *msg);

int live_download_start_play(void);
void live_download_stop_play(void);

int live_upload_start_play(void);
void live_upload_stop_play(void);

#endif	/* _LIVE_H_ */
