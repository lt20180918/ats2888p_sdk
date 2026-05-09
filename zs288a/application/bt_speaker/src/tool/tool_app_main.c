#include "tool_private.h"
#ifdef CONFIG_ACTIONS_HOST_BQB
#include <ctype.h>
#else
//#include "tool_bqb.h"
#endif
#include <zephyr/logging/log.h>
#include <soc_regs.h>

#define CONFIG_TOOL_STACK_SIZE 	1536

#define CMU_DSPCLK 0xc00010bc

act_tool_data_t g_tool_data;

extern bool whether_usb_stub_drv_ready(void);

#ifdef CONFIG_ACTIONS_HOST_BQB
extern void tool_bqb_loop(void);
extern void bqb_app_start(void);
extern void auto_reconnect_stop(uint32_t stop_reconnect_phone, uint32_t stop_reconnect_tws);
#endif

/*to deal with USB CDC stack overread problem & the shortage of memory capacity*/
u8_t *p_tool_rw_buffer = NULL;

static void tool_opcode_ack(u16_t opcode)
{
//      SYS_LOG_INF("sending opcode ack: 0x%x\n", opcode);
	u8_t buff_temp[8];
	stub_ext_param_t ext_param;
	ext_param.opcode = opcode;
	ext_param.rw_buffer = buff_temp;
	ext_param.payload_len = 0;
	stub_ext_write(tool_stub_dev_get(), &ext_param);
}

int pc_connect_probe(u16_t tool_type)
{
	int pc_type = 0;

	memset(p_tool_rw_buffer, 0, 1);
	int ret = stub_get_data(g_tool_data.dev_stub, STUB_CMD_OPEN, p_tool_rw_buffer, 1);

	if (ret != 0)
	{
		SYS_LOG_DBG("get pc type failed\n");
		pc_type = STUB_PC_TOOL_INVALID;
	}
	else{
//      	printk("rw_buffer: 0x%012x\n", p_tool_rw_buffer[0]);
		
		memcpy(&pc_type, p_tool_rw_buffer, 1);
//		printk("pc_type: 0x%04x\n", pc_type);
		
		//驱动的_stub_usb_read保证接收数据的有效性
		if(pc_type && (pc_type != STUB_PC_TOOL_ASQT_MODE))
		{
			//tool_opcode_ack((tool_type << 8)|0xfe);
			tool_opcode_ack((pc_type << 8)|0xfe);
		}
	}
	

	return pc_type;
}

static uint16_t pm_get_work_freq(void)
{
	uint32_t corepll = (sys_read32(COREPLL_CTL) & 0x7F) * 8;
	uint32_t cmu_dspclk = sys_read32(CMU_DSPCLK);
	uint32_t clk_src = cmu_dspclk & 0x7;
	uint32_t clk_div = (cmu_dspclk >> 4) & 0xF;
	uint32_t dspclk = 0;

	switch(clk_src) {
	case 1: //hosc
		dspclk = 32;
		break;
	case 2: //corepll
		dspclk = corepll;
		break;
	case 5: //spll96M
        	dspclk = 96;
        	break;
	default:
        	break;
	}

	switch(clk_div) {
	case 14: //1.5
        	dspclk = dspclk * 2 / 3;
        	break;
	case 15: //2.5
        	dspclk = dspclk * 2 / 5;
        	break;
	default: //clk_div+1
        	dspclk = dspclk / (clk_div+1);
		break;
	}
	return dspclk;
}

void tool_get_dsp_freq_info(system_info_t *system_info)
{
	if(!system_info)
		return;

	dsp_info_t *dsp_info;
	void *dump_player = media_player_get_current_karaoke_player();
	if (!dump_player)
		return;

	dsp_info = media_player_get_dsp_info(dump_player);
	system_info->dsp_Mhz = pm_get_work_freq();

	system_info->dae_Mhz = dsp_info->freq.dae_mhz;
	system_info->mse_Mhz = dsp_info->freq.mse_mhz;
	system_info->dec_Mhz = dsp_info->freq.dec_mhz;
	system_info->res_Mhz = dsp_info->freq.res_mhz;
	uint32_t work_freq = system_info->dsp_Mhz * dsp_info->freq.work_percent / 100;

	system_info->al_total_Mhz = work_freq;
	system_info->warn_percent = 90;// higher than 98%
	system_info->error_percent = 92;//higher than 99%

	system_info->adt_mse_total_size = dsp_info->dsp_adt_mse_total_size * 2;
	system_info->adt_mse_remain_size = dsp_info->dsp_adt_mse_remain_size * 2;
	system_info->adt_dae_total_size = dsp_info->dsp_adt_dae_total_size * 2;
	system_info->adt_dae_remain_size = dsp_info->dsp_adt_dae_remain_size * 2;

	SYS_LOG_DBG("dsp_Mhz:%d, mse %d, dae %d, dec %d, res %d sum:%d work_percent:%d\n",
        system_info->dsp_Mhz, system_info->mse_Mhz, system_info->dae_Mhz, system_info->dec_Mhz,
        system_info->res_Mhz, system_info->al_total_Mhz, dsp_info->freq.work_percent);
}

void get_dsp_load(void)
{
	system_info_t info;
	tool_get_dsp_freq_info(&info);
}

#ifdef CONFIG_TOOL_RETT
void tool_rett_ack(void)
{
	tool_opcode_ack(STUB_CMD_RETT_ACK);
}
#endif
#ifdef CONFIG_TOOL_ASET
void tool_aset_ack(void)
{
	tool_opcode_ack(STUB_CMD_ASET_ACK);
}
#endif

#ifdef CONFIG_TOOL_COMMON_DAE
static void tool_common_ack(void)
{
	u8_t buff_temp[8];
	stub_ext_param_t ext_param;
	ext_param.opcode = STUB_CMD_COMMON_ACK;
	ext_param.rw_buffer = buff_temp;
	ext_param.payload_len = 0;
	stub_ext_write(tool_stub_dev_get(), &ext_param);
}
#endif

#ifdef CONFIG_ACTIONS_ATT
static void tool_create_att_thread(void)
{
	struct app_msg	msg = {0};

    msg.type = MSG_START_APP;
    msg.ptr = APP_ID_BTMUSIC;
	msg.reserve = 0xfe;
	send_async_msg(APP_ID_MAIN, &msg);

}
#endif

static void tool_process_deal(void *p1, void *p2, void *p3)
{
#if TOOL_INIT_SYNC
	int timeout_cnt = 0;
#endif

	g_tool_data.dev_stub = act_stub_open(CONFIG_STUB_DEV_USB_NAME);
	if (!g_tool_data.dev_stub) {
		SYS_LOG_INF("stub device open failed.\n");
		goto out_exit;
	}
	
#ifdef CONFIG_STUB_DEV
	while (!whether_usb_stub_drv_ready()) {
		SYS_LOG_INF("waiting stub dev ready\n");
		os_sleep(100);
	}
#endif

	while (!g_tool_data.quit) 
	{
		os_sleep(100);
		g_tool_data.type = pc_connect_probe(0);
		SYS_LOG_INF("PC TOOL TYPE: %d\n", g_tool_data.type);
		
		switch (g_tool_data.type) 
		{
#ifdef CONFIG_TOOL_ASQT
			case STUB_PC_TOOL_ASQT_MODE:
			{
				ACT_LOG_ID_INF(ALF_STR_tool_process_deal__ASQT, 0);
				os_sem_give(&g_tool_data.init_sem);
				tool_asqt_loop();
				break;
			}
#endif

#ifdef CONFIG_TOOL_ASET
			case STUB_PC_TOOL_ASET_EQ_MODE:
			{
				os_sem_give(&g_tool_data.init_sem);
				//tool_aset_ack();
				tool_aset_loop();
				break;
			}
#endif

#ifdef CONFIG_TOOL_RETT
			case STUB_PC_TOOL_RETT_REVERB_MODE:
			{
				os_sem_give(&g_tool_data.init_sem);
				//tool_rett_ack();
				tool_rett_loop();
				break;
			}
#endif

#ifdef CONFIG_TOOL_AADT

			case STUB_PC_TOOL_AADT_MODE:
			{
				os_sem_give(&g_tool_data.init_sem);
				tool_aadt_loop();
				break;
			}
#endif

#ifdef CONFIG_TOOL_ECTT
			case STUB_PC_TOOL_ECTT_MODE:
			{
				ACT_LOG_ID_INF(ALF_STR_tool_process_deal__ECTT, 0);
				os_sem_give(&g_tool_data.init_sem);
				tool_ectt_loop();
				break;
			}
#endif

#ifdef CONFIG_TOOL_COMMON_DAE
			case STUB_PC_TOOL_COMMON_DAE_MODE:
			{
				tool_common_ack();
				ACT_LOG_ID_INF(ALF_STR_tool_process_deal__COMMON_DAEN, 0);
				tool_common_dae_loop();
				break;
			}
#endif

#ifdef CONFIG_ACTIONS_ATT
			case STUB_PC_TOOL_ATT_MODE:
			{
				ACT_LOG_ID_INF(ALF_STR_tool_process_deal__ATT, 0);
				tool_create_att_thread();
				break;
			}
#endif

#ifdef CONFIG_ACTIONS_HOST_BQB
            case STUB_PC_TOOL_BQB_MODE:
        	{
                //stop auto_reconnect
                auto_reconnect_stop(true, true);
                bqb_app_start();
                //reinit
                SYS_LOG_INF("HOST BQB\n");
                tool_bqb_loop();
                break;
        	}
#endif

			case STUB_PC_TOOL_INVALID :
			{
				/* sleep 100 ms, then check again */
				os_sleep(100);

#if TOOL_INIT_SYNC
				if (timeout_cnt++ > 10) {
					os_sem_give(&g_tool_data.init_sem);
					ACT_LOG_ID_WRN(ALF_STR_tool_process_deal__CONNECT_TO_PC_TOOL_T, 0);
					g_tool_data.quit = 1;
				}
#endif
				break;
			}

			default:
			{
				os_sleep(100);
				SYS_LOG_WRN("Wrong PC tool type. stub_pc_type = %d", g_tool_data.type);
				break;
			}
		}
	}

	act_stub_close(&g_tool_data.dev_stub);
	g_tool_data.dev_stub = NULL;
out_exit:
#ifdef CONFIG_TOOL_RETT
	tool_rett_free_al_buffer();
#endif
#ifdef CONFIG_TOOL_ASET
	tool_aset_free_al_buffer();
#endif
#ifdef CONFIG_TOOL_AADT
	tool_aadt_free_al_buffer();
#endif
	os_thread_priority_set(k_current_get(), -1);
	g_tool_data.quited = 1;
}

int tool_init(void)
{
	if (g_tool_data.stack){
		SYS_LOG_ERR("tool_main already inited\n");
		return -EALREADY;
	}

	g_tool_data.stack = app_mem_malloc(CONFIG_TOOL_STACK_SIZE);
	if (!g_tool_data.stack) {
		SYS_LOG_ERR("tool_main stack malloc failed\n");
		return -ENOMEM;
	}
	if(!p_tool_rw_buffer){
		p_tool_rw_buffer = app_mem_malloc(TOOL_RW_BUFFER_SIZE);
		if (!p_tool_rw_buffer) {
			SYS_LOG_ERR("p_tool_rw_buffer malloc failed\n");
			return -ENOMEM;
		}
	}

	os_sem_init(&g_tool_data.init_sem, 0, 1);

	g_tool_data.quit = 0;
	g_tool_data.quited = 0;
	g_tool_data.type = 0;
	os_thread_create(g_tool_data.stack, CONFIG_TOOL_STACK_SIZE,
			 tool_process_deal, NULL, NULL, NULL, 8, 0, OS_NO_WAIT);

#if TOOL_INIT_SYNC
	os_sem_take(&g_tool_data.init_sem, OS_FOREVER);
#endif
	SYS_LOG_INF("tool init finished\n");
	return g_tool_data.type;
}

void tool_deinit(void)
{
	if (!g_tool_data.stack)
		return;

	g_tool_data.quit = 1;
	while (!g_tool_data.quited)
		os_sleep(1);

	if(p_tool_rw_buffer){
		app_mem_free(p_tool_rw_buffer);
		p_tool_rw_buffer = NULL;
	}

	app_mem_free(g_tool_data.stack);
	g_tool_data.stack = NULL;
}
