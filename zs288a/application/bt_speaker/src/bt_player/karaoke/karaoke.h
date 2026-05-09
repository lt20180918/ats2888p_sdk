
#ifndef _KARAOKE_H_
#define _KARAOKE_H_

#ifdef CONFIG_SYS_LOG
#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "karaoke"
#include <zephyr/logging/log.h>
#endif

#include <media_player.h>
#include <audio_system.h>
#include <volume_manager.h>
#include <audio_policy.h>
#include <string.h>
#include <bt_manager.h>

#include "broadcast.h"

typedef enum{
        FADE_STATE_NONE,
        FADE_STATE_IN,
        FADE_STATE_OUT,
}karaoke_fade_state_e;

typedef struct mic_prio_info{
        u16_t bgm_mute : 1;
        u16_t mic_energy_count;
        struct thread_timer mic_prio_timer;
}mic_prio_t;

typedef struct karaoke_context {
	media_player_t *player;
    struct audio_record_t *i2s_rx_record;

    u16_t playing : 1;
    u16_t mic_inserted : 1;
    u16_t guitar_inserted : 1;
    u16_t vocal_remove : 1;
    u16_t mic_prio_en : 1;
    u16_t mic_effect_type : 4;
    u16_t mic_info_type : 4;
    u16_t bgm_ratio;
    u16_t fade_cnt;
    u16_t fade_state;
    mic_prio_t mic_prio;
}karaoke_context_t;

bool karaoke_player_get_vocal_remove_state(void);


void karaoke_palyer_bgmusic_fade_in(void);
void karaoke_palyer_bgmusic_fade_out(void);
void karaoke_player_fade_out(void);
void karaoke_player_fade_in(void);
void karaoke_player_pause(void);
void karaoke_player_resume(int tws_role);
int karaoke_player_start(void);
void karaoke_player_stop(void);
void karaoke_player_exit(void);
void karaoke_media_event_proc(struct app_msg *msg);

void karaoke_media_set_mic_state(bool mic_state);
bool karaoke_media_get_mic_state(void);
void karaoke_media_set_guitar_state(bool guitar_state);
bool karaoke_media_get_guitar_state(void);
bool karaoke_media_get_mic_pro_state(void);
bool karaoke_media_get_vocal_remove_state(void);

#endif	/* _KARAOKE_H_ */
