
#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include "mem_manager.h"
#include <dsp.h>
#include "dsp_hal.h"
#include "dsp_session_hal.h"
#include "media_player_params.h"
#include "media_player.h"
#include "media_player_parser.h"
#include "func_audio_playback.h"

player_context_t g_player_context;

void *media_player_open(player_type_e type, player_param_t *param)
{
    player_handle_t *player;
    player_context_t *ctx = &g_player_context;
    dsp_session_param_t session_param;

    printk("player open <%d>\n", type);
    
    if (ctx->player_table[type]) {
        printk("player <%d> exist\n", type);
        ctx->player_table[type]->used_count ++;
        return (void *)ctx->player_table[type];
    }

    if (!param)
        return NULL;

    player = (player_handle_t *)mem_malloc(sizeof(player_handle_t));
    if (!player) {
        printk("malloc player fail\n");
        return NULL;
    }
    memset(player, 0, sizeof(player_handle_t));

    for (int i= 0; i < DSP_TYPE_MAX; i ++) {
        if ((param->dsp_core & (1 << i)) != 0) {
            player->session_table[i] = dsp_open_global_session(i, &session_param);
        }
    }

    player->type = type;
    ctx->player_table[type] = player;
    ctx->player_table[type]->used_count ++;

    printk("player open finish\n");
    
    return (void *)player;
}

int media_player_close(void *handle)
{
    player_handle_t *player = (player_handle_t *)handle;
    player_context_t *ctx = &g_player_context;

    printk("player close <%p>\n", handle);
    
    if (!player)
        return -1;

    player->used_count --;
    if (player->used_count > 0) {
        printk("player is busy\n");
        return 0;
    }
        
 
    for (int i = 0; i < PIPELINE_MAX; i++) {
        player_pipeline_t *pipeline = player->pipeline_table[i];
        if (!pipeline)
            continue;

         mem_free((void *)pipeline);
         player->pipeline_table[i] = NULL;
    }

    for (int i = 0; i < DSP_TYPE_MAX; i++) {
        dsp_session_t *session = player->session_table[i];
        if (!session)
            continue;
        dsp_close_global_session(session);
        player->session_table[i] = NULL;
    }

    ctx->player_table[player->type] = NULL;
    mem_free((void *)player);
    printk("player close finish\n");
    
    return 0;
}

int media_player_play(void *handle)
{
    int i;
    
    printk("player play <%p>\n", handle);
    
    if (!handle) {
        printk("handle invalid\n");
        return -1;
    }
    
    player_handle_t *player = (player_handle_t *)handle;
    for (i = 0; i < PIPELINE_MAX; i++) {
        player_pipeline_t *pipeline = player->pipeline_table[i];
        if (!pipeline)
            continue;
            
        dsp_session_t *session = pipeline->session;
        if (!session)
            continue;

        dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_START, (void *)&pipeline->pipeline_id, sizeof(int));
    }

    for (i = 0; i < PARSER_ID_MAX; i++) {
        player_parser_t *parser = player->parser_table[i];
        if (parser) {
            parser->status = PARSER_STATUS_START;
        }
    }

    return 0;
}

int media_player_stop(void *handle)
{
    int i;
    printk("player stop <%p>\n", handle);
    
    if (!handle) {
        printk("handle invalid\n");
        return -1;
    }

    player_handle_t *player = (player_handle_t *)handle;
    
    for (i = 0; i < PARSER_ID_MAX; i++) {
        player_parser_t *parser = player->parser_table[i];
        if (parser) {
            parser->status = PARSER_STATUS_STOP;
        }
    }

    for (i = 0; i < PIPELINE_MAX; i++) {
        player_pipeline_t *pipeline = player->pipeline_table[i];
        if (!pipeline)
            continue;
            
        dsp_session_t *session = pipeline->session;
        if (!session)
            continue;

        dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_STOP, (void *)&pipeline->pipeline_id, sizeof(int));
    }

    return 0;
}

int media_player_pause(void *handle)
{
    printk("player pause <%p>\n", handle);
    
    if (!handle) {
        printk("handle invalid\n");
        return -1;
    }

    player_handle_t *player = (player_handle_t *)handle;
    for (int i = 0; i < PIPELINE_MAX; i++) {
        player_pipeline_t *pipeline = player->pipeline_table[i];
        if (!pipeline)
            continue;
            
        dsp_session_t *session = pipeline->session;
        if (!session)
            continue;

        dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_PAUSE, (void *)&pipeline->pipeline_id, sizeof(int));
    }

    return 0;
}

int media_player_resume(void *handle)
{
    printk("player resume <%p>\n", handle);
    
    if (!handle) {
        printk("handle invalid\n");
        return -1;
    }

    player_handle_t *player = (player_handle_t *)handle;
    for (int i = 0; i < PIPELINE_MAX; i++) {
        player_pipeline_t *pipeline = player->pipeline_table[i];
        if (!pipeline)
            continue;
            
        dsp_session_t *session = pipeline->session;
        if (!session)
            continue;

        dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_RESUME, (void *)&pipeline->pipeline_id, sizeof(int));
    }

    return 0;
}

int media_player_create_pipeline(void *handle, dsp_pipeline_param_t *param)
{
    player_pipeline_t *pipeline;
    
    if ((!handle) || (!param)) {
        printk("pipeline param invalid\n");
        return -1;
    }

    printk("create pipeline <%d>\n", param->pipeline_id);

    player_handle_t *player = (player_handle_t *)handle;
    pipeline = player->pipeline_table[param->pipeline_id];
    if (pipeline) {
        printk("pipeline <%d> exist\n", param->pipeline_id);
        pipeline->used_count ++;
        return 0;
    }

    pipeline = (player_pipeline_t *)mem_malloc(sizeof(player_pipeline_t));
    if (!pipeline) {
        printk("malloc pipeline fail\n");
        return -1;
    }
    memset(pipeline, 0, sizeof(player_pipeline_t));

    int core_type = DSP_TYPE_HP;
    if (param->run_core == RUN_CORE_DSPLP)
        core_type = DSP_TYPE_LP;
        
    dsp_session_t *session = player->session_table[core_type];
    if (!session)
        return -1;

    pipeline->pipeline_id = param->pipeline_id;
    pipeline->session = session;
    pipeline->core_type = core_type;
    player->pipeline_table[param->pipeline_id] = pipeline;
    pipeline->used_count ++;

    dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_CREATE, (void *)param, sizeof(dsp_pipeline_param_t));

    printk("create pipeline finish\n");
    
    return 0;
}

int media_player_delete_pipeline(void *handle, dsp_pipeline_id_e id)
{
    printk("del pipeline <%d>\n", id);
    
    if ((!handle) || (id >= PIPELINE_MAX)) {
        printk("param invalid\n");
        return -1;
    }
    
    player_handle_t *player = (player_handle_t *)handle;
    player_pipeline_t *pipeline = player->pipeline_table[id];

    if (!pipeline) {
        printk("pipeline is null\n");
        return -1;
    } 

    pipeline->used_count --;
    if (pipeline->used_count > 0) {
        printk("pipeline is busy\n");
        return 0;
    }

    dsp_session_t *session = player->session_table[pipeline->core_type];
    if (session) {
        int pipeline_id = (int)id;
        dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_STOP, (void *)&pipeline_id, sizeof(int));
        dsp_session_submit_command_sync(session, DSP_CMD_PIPELINE_DESTROY, (void *)&pipeline_id, sizeof(int));
    }

    mem_free((void *)pipeline);
    player->pipeline_table[id] = NULL;

    printk("del pipeline finish\n");

    return 0;
}

int media_player_layout_pipeline(void *handle, dsp_func_param_t *param)
{
    if ((!handle) || (!param)) {
        printk("handle invalid\n");
        return -1;
    }

    printk("player layout func <%d,%d>\n", param->pipeline_id, param->func_id);
    
    player_handle_t *player = (player_handle_t *)handle;
    player_pipeline_t *pipeline = player->pipeline_table[param->pipeline_id];
    if (!pipeline)
        return -1;
    if (!pipeline->session)
        return -1;
    
    dsp_session_submit_command_sync(pipeline->session, DSP_CMD_PIPELINE_ADD_FUNC, (void *)param, sizeof(dsp_func_param_t));
    return 0;
}

int media_player_config_pipeline(void *handle, dsp_config_cmd_t *config_param)
{
    if ((!handle) || (!config_param)) {
        printk("handle invalid\n");
        return -1;
    }
    
    printk("player config func <%d,%d>\n", config_param->pipeline_id, config_param->func_id);
    
    player_handle_t *player = (player_handle_t *)handle;
    player_pipeline_t *pipeline = player->pipeline_table[config_param->pipeline_id];
    if (!pipeline)
        return -1;
    if (!pipeline->session)
        return -1;
    
    dsp_session_submit_command_sync(pipeline->session, DSP_CMD_PIPELINE_CONFIG_FUNC, (void *)config_param, sizeof(dsp_config_cmd_t));

    return 0;
}

void *media_player_create_ringbuffer(void *handle, dsp_pipeline_id_e pipeline_id, uint32_t buffer_len, uint32_t mem_id)
{
    if (!handle)
        return NULL;

    player_handle_t *player = (player_handle_t *)handle;
    player_pipeline_t *pipeline = player->pipeline_table[pipeline_id];
    if (!pipeline)
        return NULL;

    if (!pipeline->session)
        return NULL;

    return dsp_session_create_ringbuffer(pipeline->session, buffer_len, mem_id);
}

int media_player_destroy_ringbuffer(void *handle, dsp_pipeline_id_e pipeline_id, uint32_t mem_id)
{
    if (!handle)
        return -1;

    player_handle_t *player = (player_handle_t *)handle;
    player_pipeline_t *pipeline = player->pipeline_table[pipeline_id];
    if (!pipeline)
        return -1;

    if (!pipeline->session)
        return -1;

    return dsp_session_destory_ringbuffer(pipeline->session, mem_id);
}



