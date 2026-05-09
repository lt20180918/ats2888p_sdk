#ifndef MEDIA_EFFECT_PRIVATE_H
#define MEDIA_EFFECT_PRIVATE_H
#include <media_effect.h>
#include <media_player.h>
#include <mem_manager.h>
#include <zephyr/kernel.h>

int adt_file_match_geq(const char * adt_file_name, const char * flow_name, const char * geq_type_name, void **geq_params_ret);

int adt_file_match_flow(const char * adt_file_name, const char * flow_name);

#endif
