
#include <misc/util.h>
#include <misc/byteorder.h>
#include <dsp_hal.h>
#include <stdint.h>
#include <stdbool.h>
#include <media_player.h>
#include <audio_policy.h>
#include "tool_app_inner.h"
#include "audio_system.h"
#include "app_defines.h"
#include <logging/sys_log.h>
#define ACT_LOG_MODEL_ID ALF_MODEL_TOOL_COMMON_DAE

#define DAE_PARAM_SIZE   (1024)

extern void *audio_effect_get_param_addr(void);
extern int audio_effect_get_param_size(void);


static u8_t *p_dae_rw_buffer = NULL;
static u8_t *p_dae_debug_buffer = NULL;

s32_t dae_write_dae_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
    s32_t ret_val;
    s32_t timeout;

    stub_ext_param_t ext_param;

try_again:
    timeout = 0;
    ext_param.opcode = cmd;
    ext_param.payload_len = data_len;
    ext_param.rw_buffer = p_dae_rw_buffer;

    memcpy(&(ext_param.rw_buffer[6]), data_buffer, data_len);

    ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

    if (!ret_val) {
        //Wait for an ACK 100 ms
        while (1) {
            //Load ACK data, wait up to 100ms
            ext_param.payload_len = 0;
            ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);

            if (!ret_val) {
                if ((ext_param.rw_buffer[1] == 0x80)
                    && (ext_param.rw_buffer[2] == 0xfe)) {
                    break;
                }
            } else {
                k_busy_wait(10);
                timeout++;
                if (timeout == 10) {
                    //If the data reception fails, the data is resended
                    goto try_again;
                }
            }
        }
    }
    return 0;
}

s32_t dae_read_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
    s32_t ret_val;

    stub_ext_param_t ext_param;

    u8_t *read_buffer = (u8_t *) data_buffer;

    ext_param.opcode = cmd;
    ext_param.payload_len = 0;
    ext_param.rw_buffer = p_dae_rw_buffer;

    ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

    if (!ret_val) {

        ext_param.payload_len = (u16_t)data_len;

        ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);
        if (ret_val) {

            ACT_LOG_ID_INF(ALF_STR_dae_read_data__DAE_READ_ERRLC0XXN, 1,(data_len <<16) + cmd);

        } else {

            memcpy(read_buffer, &(ext_param.rw_buffer[6]), data_len);
            ext_param.opcode = STUB_CMD_COMMON_ACK;
            ext_param.payload_len = 0;
            ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

        }
    }

    return ret_val;
}

s32_t dae_write_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
    s32_t ret_val;
    s32_t timeout;

    stub_ext_param_t ext_param;

    ext_param.rw_buffer = malloc(256);
try_again:
    timeout = 0;
    ext_param.opcode = cmd;
    ext_param.payload_len = (u16_t)data_len;

    memcpy(&(ext_param.rw_buffer[6]), data_buffer, data_len);

    ret_val = stub_ext_write(tool_stub_dev_get(), &ext_param);

    if (!ret_val) {
        //Wait for an ACK 100 ms
        while (1) {
            //Load ACK data, wait up to 100ms
            ext_param.payload_len = 0;
            ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);

            if (!ret_val) {
                if ((ext_param.rw_buffer[1] == 0x80)
					&& (ext_param.rw_buffer[2] == 0xfe)) {
                    break;
                }
            } else {
                k_busy_wait(10);
                timeout++;
                if (timeout == 10) {
                    //If the data reception fails, the data is resended
                    goto try_again;
                }
            }
        }
    }

    free(ext_param.rw_buffer);

    return ret_val;
}

static s32_t dae_dae_deal(void)
{
    int ret_val = 0;

	media_player_t * dump_player = media_player_get_current_dumpable_player();

    if (!dump_player) {
        ret_val = -1;
        goto dae_exit;
    }

    ret_val = dae_read_data(STUB_CMD_COMMON_READ_DAE_PARAM, p_dae_debug_buffer, MALLEUS_DAE_PARAM_SIZE);
    if (!ret_val)
    {
//      audio_effect_music_param_print(p_dae_debug_buffer);
        //Audio Parameters Setting
        media_player_set_effect_param_update(dump_player, NULL, 0);
    }
dae_exit:
    return ret_val;
}

s32_t dae_cmd_deal(common_dae_status_t *dae_status, void *fg_app)
{

	if (dae_status->state == 1) {
        dae_dae_deal();
	} else {
		; //nothing for QAC
	}

    return 0;
}


void tool_common_dae_loop(void)
{
	common_dae_status_t dae_status;
	media_player_t * dump_player;
	void *fg_app;
	int ret_val = 0;
    u8_t reconnect_flag, err_cnt;

    reconnect_flag = 0;
    err_cnt = 0;

    p_dae_rw_buffer = malloc(2048);
    if (p_dae_rw_buffer == NULL) {
        ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__MALLOC_DAE_RW_ERR, 0);
        return;
    }

    p_dae_debug_buffer = malloc(1024);
    if (p_dae_debug_buffer == NULL) {
        ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__MALLOC_DAE_DEBUG_ERR, 0);
        return;
    }
    memset(p_dae_debug_buffer, 0, 1024);

again:
    fg_app = app_manager_get_current_app();
    if (!fg_app) {
        k_sleep(10);
        ACT_LOG_ID_DBG(ALF_STR_tool_common_dae_loop__AGAIN1, 0);
        goto again;
    }

    dump_player = media_player_get_current_dumpable_player();
    if (!dump_player) {
        k_sleep(10);
        ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__AGAIN2, 0);
        goto again;
    }

    ret_val = media_player_set_effect_addr(dump_player, p_dae_debug_buffer);
    if (ret_val)
    {
        ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__AGAIN3, 0);
        goto again;
    }

	while (1)
	{
		ret_val = dae_read_data(STUB_CMD_COMMON_READ_STATUS, &dae_status, sizeof(dae_status));

		if (!ret_val) {
            err_cnt = 0;
		    ret_val = dae_cmd_deal(&dae_status, fg_app);
            if (ret_val) {
                ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__AGAIN4, 0);
                goto again;
            }
		}
        else {
            ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__DAE_ERROR, 0);
            if(err_cnt > 5)
            {
                reconnect_flag = 1;
            }
            else
            {
                err_cnt++;
            }
        }

        if (memcmp(app_manager_get_current_app(), fg_app, strlen(fg_app)) != 0) {
            ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__AGAIN5, 0);
            goto again;
        }
        if (!media_player_get_current_dumpable_player()) {
            ACT_LOG_ID_INF(ALF_STR_tool_common_dae_loop__AGAIN6, 0);
            goto again;
        }

   		k_sleep(10);
	}
	media_player_set_effect_addr(dump_player, NULL);

    free(p_dae_rw_buffer);
    p_dae_rw_buffer = NULL;
    free(p_dae_debug_buffer);
    p_dae_debug_buffer = NULL;
}

