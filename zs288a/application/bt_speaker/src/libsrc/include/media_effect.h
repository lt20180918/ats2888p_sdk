#ifndef MEDIA_EFFECT_H
#define MEDIA_EFFECT_H
#include <media_player.h>

typedef struct 
{

#ifdef CONFIG_TOOL

	struct acts_ringbuf *recv_cache_session;
	struct acts_ringbuf *send_cache_session;
	struct acts_ringbuf *system_cmd_session;
	struct acts_ringbuf *dump_rb_session;
	struct al_tool_burn_bin_context *burn_bin_context;
#endif

}aadt_session_set_t;

void media_tool_init(aadt_session_set_t* session_set, media_player_t *player, int stream_type);

void media_tool_exit(aadt_session_set_t* session_set);


void media_music_effect_set_geq(const char * adt_file_name, const char * flow_name, const char * geq_type_name, 
								media_player_t *player);
void media_music_effect_set_usereq(const char * adt_file_name, const char * flow_name, 
	                            struct eq_band_setting *bands, int bands_num, media_player_t *player);

void media_voice_us_effect_set_geq(const char * adt_file_name, const char * flow_name, const char * geq_type_name, 
								media_player_t *player);
void media_voice_us_effect_set_usereq(const char * adt_file_name, const char * flow_name, 
	                            struct eq_band_setting *bands, int bands_num, media_player_t *player);

void media_voice_ds_effect_alc_onoff(const char * adt_file_name, const char * flow_name, 
								int alc_onoff, media_player_t *player);

int media_music_set_usr_effect_test(media_player_t *player, int offset, int val); 

int media_set_usr_effect_dgain_gain(const char * adt_file_name, const char * flow_name, int gain, media_player_t *player);

int media_set_usr_effect_svol_level(const char * adt_file_name, const char * flow_name, int level, media_player_t *player);

void media_effect_set_usereq(const char * adt_file_name, const char * flow_name, geq_point_t *bands, int bands_num, media_player_t *player);

int media_set_usr_effect_deq_gain(const char * adt_file_name, const char * flow_name, int gain, media_player_t *player);

int media_set_usr_effect_phase_adjust_degree(const char * adt_file_name, const char * flow_name, int degree, media_player_t *player);

#endif