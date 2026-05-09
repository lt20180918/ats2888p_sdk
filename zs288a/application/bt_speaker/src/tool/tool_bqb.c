#include <misc/util.h>
#include <misc/byteorder.h>
#include <dsp_hal.h>
#include <stdint.h>
#include <stdbool.h>
#include "tool_app.h"
#include "tool_bqb.h"
#include "app_defines.h"
#include "watchdog_hal.h"

#include "tool_app_inner.h"

#define LINK_TRY_MAX_NUM    30

static bool bqb_request_complete = true;

static u16_t cmd_length = 0;
static u16_t param_length = 0;
static u8_t *p_bqb_rw_buffer = NULL;
static char *bqb_current_app = APP_ID_TRANSM_BQB;

extern void bqb_app_start(char* app_id);
extern void App_ProfileStop(void);
extern void App_ProfileStart(void);
extern void bt_manager_update_engine_ready_for_transmitter(void);
extern void bt_manager_event_engine_ready_for_transmitter(void);

static void bqb_request_callback(struct app_msg *msg_ptr, int result, void *ptr)
{
    if(msg_ptr->ptr){
        SYS_LOG_INF("param_free: %p\r\n", msg_ptr->ptr);
        free(msg_ptr->ptr);
        msg_ptr->ptr = NULL;
    }
    bqb_request_complete = true;
}

void bqb_request(uint32_t bqb_request, void *ptr, uint8_t len)
{
    void   *fg_app;
    struct app_msg msg = {0};

    fg_app = app_manager_get_current_app();

    if (fg_app){
        bqb_request_complete = false;

        SYS_LOG_INF("%d\n", bqb_request);
        msg.type = MSG_BT_BQB_REQUEST;
        msg.cmd = bqb_request;
        msg.reserve = len;
        msg.callback = bqb_request_callback;
        msg.ptr = (void *)ptr;
        send_async_msg(fg_app, &msg);
    } else{
        SYS_LOG_WRN("discard msg: %d\n", bqb_request);
    }
}

s32_t bqb_write_ready_status(u16_t cmd, void *data_buffer, u32_t data_len)
{
    s32_t ret_val = 0;
    stub_ext_param_t ext_param;

    ext_param.opcode = cmd;
    ext_param.payload_len = 0;
    ext_param.rw_buffer = (u8_t *)data_buffer;

    ret_val = stub_ext_write(g_tool_data.dev_stub, &ext_param);

    if (!ret_val) {
        //SYS_LOG_DBG("");
    }

    return ret_val;
}

s32_t bqb_read_data(u16_t cmd, void *data_buffer, u32_t data_len)
{
    s32_t ret_val = 0;

#if 0
    stub_ext_param_t ext_param;

    ext_param.opcode = cmd;
    ext_param.payload_len = 0;
    ext_param.rw_buffer = (u8_t *)data_buffer;

    ret_val = stub_ext_write(act_tool_data.dev_stub, &ext_param);

    if (!ret_val) {
        ext_param.payload_len = (u16_t)data_len;

        k_sleep(50);

        ret_val = stub_ext_read(act_tool_data.dev_stub, &ext_param);
        if (ret_val) {
            SYS_LOG_INF("bqb read err\n");
        }
        else {
            print_hex("data :", data_buffer, data_len);
        }
    }
#else
    ret_val = (int8)stub_get_data(g_tool_data.dev_stub, STUB_CMD_BQB_READ_DATA, p_bqb_rw_buffer, data_len);
    if(!ret_val)
    {
        print_hex("read_data:", p_bqb_rw_buffer, data_len);
    }
#endif

    return ret_val;
}


static s32_t bqb_read_link(u32_t timeout_cnt)
{
    int8 ret = -1;
    static uint16 cnt = 0;

    ret = (int8)stub_get_data(g_tool_data.dev_stub, STUB_CMD_BQB_LINK_DATA, p_bqb_rw_buffer, STUB_CMD_BQB_LINK_DATA_LEN);
    cnt++;
    if (ret != 0) {
        if (cnt > timeout_cnt) {
            SYS_LOG_INF("bqb read link over time!\n");
            return -1;
        }else {
            SYS_LOG_INF("bqb read link again!\n");
            return -2;
        }
    }

    //初始值
    ret = -1;
    if((p_bqb_rw_buffer[0] == 0xae) && (p_bqb_rw_buffer[1] == ((STUB_CMD_BQB_LINK_DATA>>8)&0xff))) {
        //link ok
        ret = 1;

        cmd_length = (u16_t)(p_bqb_rw_buffer[3]<<8) + (u16_t)(p_bqb_rw_buffer[2]);
        param_length = (u16_t)(p_bqb_rw_buffer[5]<<8) + (u16_t)(p_bqb_rw_buffer[4]);
        if(cmd_length == 2)
        {
            //action
            ret = 2;
            print_hex("read_link:", p_bqb_rw_buffer, STUB_CMD_BQB_LINK_DATA_LEN);
        }
    }
    return ret;
}

s32_t bqb_cmd_deal(u8_t *data_buffer)
{
	u16_t cmd;
	u32_t type;
    void *fg_app;
	u32_t t, time_s;
    u16_t param_len = 0;
    u8_t *param_dst = NULL;
    u8_t *param_src = NULL;
	bqb_data_t *p_bqb_data;
    p_bqb_data = (bqb_data_t *)data_buffer;
    bt_manager_context_t*  bt_manager = bt_manager_get_context();

	cmd = ((u16_t)data_buffer[10]<<8) +data_buffer[11];
	type = ((u32_t)data_buffer[2]<<24) +((u32_t)data_buffer[3]<<16) +((u32_t)data_buffer[4]<<8) +data_buffer[5];
    param_len = ((u16_t)data_buffer[9]<<8) +data_buffer[8];
    if(param_length != param_len)
    {
        SYS_LOG_ERR("Data cmd don't match!");
        goto exit;
    }

    for(int i=0; i<sizeof(bqb_req_list)/sizeof(bqb_req_t); i++)
    {
        if( (bqb_req_list[i].event != INVALID_EVENT)&&\
			(bqb_req_list[i].type == type) &&\
			(bqb_req_list[i].cmd == cmd) )
        {
            //clist pair list
            if(bqb_req_list[i].event == MSG_BQB_TESTCASE_START)
            {
                SYS_LOG_INF("%04x testcase_start", type);
                bt_manager_connect_ctrl_stop(NULL, true);
                bt_manager_engine_ctrl(NULL, MSG_BTENGINE_CLR_PAIRED_LIST_SYNC, 2);
                os_sleep(10);
            }

            time_s = os_uptime_get_32();

            //Prepare the environment
            u32_t bqb_mode = bqb_get_current_test_mode();
            bqb_set_current_test_mode(bqb_req_list[i].mode);
            bqb_set_current_test_case(bqb_req_list[i].type);
            u32_t bqb_mode_new = bqb_get_current_test_mode();
            if(bqb_mode != bqb_mode_new)
            {
                SYS_LOG_INF("mode: %d", bqb_mode_new);

                if((bqb_mode_new == BQB_A2DP_SRC) || (bqb_mode_new == BQB_AVRCP_CT) /*|| (bqb_mode_new == BQB_BLE_SR)*/) {
                    bqb_current_app = APP_ID_TRANSM_BQB;
                }else if(bqb_mode_new == BQB_HFP_AG) {
                    bqb_current_app = APP_ID_TRANSM_AG;
                }else {
                    bqb_current_app = APP_ID_BTMUSIC;
                }
again:
                fg_app = app_manager_get_current_app();
                if ((!fg_app) || (memcmp(fg_app, bqb_current_app, strlen(fg_app)) != 0)) {
                    //power offing
                    if(bt_manager->bt_engine_is_exiting) {
                        goto exit;
                    }

                    //HFP hf test
                    if((fg_app) && (memcmp(fg_app, APP_ID_BTCALL, strlen(fg_app)) != 0)) {
                        bqb_app_start(bqb_current_app);
                        k_sleep(1000);
                        SYS_LOG_DBG("again1");
                        goto again;
                    }
                }

                if((bqb_mode_new == BQB_A2DP_SRC) || (bqb_mode_new == BQB_HFP_AG))
                {
                    App_ProfileStop();
                    App_ProfileStart();
                    bt_manager_update_engine_ready_for_transmitter();
                    bt_manager_event_engine_ready_for_transmitter();
                }
            }

            //msg dispatch
            if(param_len > 0) {
                param_src = &data_buffer[12];
                param_dst = (u8_t *)malloc(param_len);
                if(!param_dst) {
                    SYS_LOG_ERR("malloc fail!");
                    goto exit;
                }
                SYS_LOG_INF("param_malloc: %p\r\n", param_dst);

                memcpy(param_dst, param_src, param_len);
                print_hex("param_ptr", param_dst, param_len);
            }

			bqb_request(bqb_req_list[i].event, param_dst, param_len);
			t = get_diff_time(os_uptime_get_32(), time_s);
			while(t < bqb_req_list[i].timeout)
			{
				if(bqb_request_complete == true)
					break;

				os_sleep(10);
			}
        }
    }

exit:
    return 0;
}

static void tool_bqb_reset_to_normal_mode(void)
{
    bt_manager_engine_ctrl(NULL, MSG_BTENGINE_CLR_PAIRED_LIST_SYNC, 2);
    os_sleep(50);

    watchdog_stop();
    watchdog_start(100);
    while(1);
}

void tool_bqb_loop(void)
{
	enum _State
	{
		STAT_NONE,
		STAT_READY,
        STAT_LINK,
		STAT_DATA,
	};

	void *fg_app;
    int ret_val = 0;
    u8_t err_cnt = 0;
    static u8_t bqb_tool_init = 0;
	static u8_t buftmp[10] = {0};
    static enum _State fsm_state = STAT_READY;
    bt_manager_context_t*  bt_manager = bt_manager_get_context();

    printk("bqb malloc memory start:\n");
    p_bqb_rw_buffer = malloc(sizeof(bqb_data_t));
    if (p_bqb_rw_buffer == NULL) {
        SYS_LOG_INF("malloc bqb rw err");
        return;
    }

    memset(p_bqb_rw_buffer, 0, sizeof(bqb_data_t));

	while (1)
	{
again:
        fg_app = app_manager_get_current_app();
        if ((!fg_app) || (memcmp(fg_app, bqb_current_app, strlen(fg_app)) != 0)) {
            //power offing
            if(bt_manager->bt_engine_is_exiting) {
                goto exit;
            }

            //HFP test
            if((fg_app) && (memcmp(fg_app, APP_ID_BTCALL, strlen(fg_app)) != 0)) {
                k_sleep(300);
                bqb_app_start(bqb_current_app);
                SYS_LOG_DBG("again");
                goto again;
            }
        }

        switch(fsm_state)
        {
            case STAT_READY:
            {
                ret_val = bqb_write_ready_status(STUB_CMD_BQB_WRITE_READY, p_bqb_rw_buffer, 0);
                if (!ret_val) {
                    fsm_state = STAT_LINK;
                }
                break;
            }
            case STAT_LINK:
            {
                ret_val = bqb_read_link(LINK_TRY_MAX_NUM);
                if(ret_val == -1) {
                    SYS_LOG_ERR("link ack err!");
                    tool_bqb_reset_to_normal_mode();
                }else if((ret_val == -2) || (ret_val == 1)) {
                    if(!bqb_tool_init) {
                        k_sleep(50);
                        fsm_state = STAT_READY;
                    }
                }else if(ret_val == 2) {
                    bqb_tool_init = 1;
                    fsm_state = STAT_DATA;
                }else {
                    SYS_LOG_ERR("link ret err!");
                }
                break;
            }
            case STAT_DATA:
            {
                ret_val = bqb_read_data(STUB_CMD_BQB_READ_DATA, p_bqb_rw_buffer, cmd_length +param_length +12);
                if (!ret_val) {

                    err_cnt = 0;
					ret_val = 0;

                    print_hex("buftmp:", buftmp, sizeof(buftmp));
                    print_hex("&p_bqb_rw_buffer[2]:", &p_bqb_rw_buffer[2], sizeof(buftmp));

					if(memcmp(buftmp, &p_bqb_rw_buffer[2], sizeof(buftmp)) != 0) {
						memcpy(buftmp, &p_bqb_rw_buffer[2], sizeof(buftmp));
						ret_val = bqb_cmd_deal(p_bqb_rw_buffer);
					}

                    if (ret_val) {
                        goto exit;
                    }else {
                        fsm_state = STAT_LINK;
                    }
                }else {
                    SYS_LOG_INF("BQB ERROR");
                    if(++err_cnt > 5) {
                        goto exit;
                    }
                }
                break;
            }
            default:
            {
                SYS_LOG_ERR("fsm_state err!");
                break;
            }
        }

   		k_sleep(20);
	}
exit:
    printk("bqb free memory now!\n");
    free(p_bqb_rw_buffer);
    p_bqb_rw_buffer = NULL;
}

