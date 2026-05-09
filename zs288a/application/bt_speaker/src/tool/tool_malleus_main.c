#include "tool_app_inner.h"
#include "tool_bt_backend/tool_bt_backend.h"
#include <media_player.h>
#include <app_manager.h>

#define DAE_PARAM_SIZE (4*1024)
#define CONFIG_TOOL_STACK_SIZE 1536

#if 0
static const u8_t dae_spp_uuid[16] = {0x00,0x00,0xda,0xe0, \
	0x00,0x00,0x10,0x00,0x80,0x00,0x00,0x80,0x5F,0x9B,0x34,0xFB};
#endif

static const u8_t dae_spp_uuid[16] = {0x00,0x00,0x11,0x01,0x00,0x00,0x10,0x00,0x80,0x00,0x00,0x80,0x5F,0x9B,0x34,0xFB};
/* BLE */
/*	"e49adae0-f69a-11e8-8eb2-f2801f1b9fd1" */
#define OTA_SERVICE_UUID BT_UUID_DECLARE_128(0xe4,0x9a,0xda,0xe0,0xf6,0x9a,0x11,0xe8,\
		0x8e,0xb2,0xf2,0x80,0x1f,0x1b,0x9f,0xd1)
/* "e49adae1-f69a-11e8-8eb2-f2801f1b9fd1" */
#define OTA_CHA_TX_UUID BT_UUID_DECLARE_128(0xe4,0x9a,0xda,0xe1,0xf6,0x9a,0x11,0xe8,\
		0x8e,0xb2,0xf2,0x80,0x1f,0x1b,0x9f,0xd1)
/* "e49adae2-f69a-11e8-8eb2-f2801f1b9fd1" */
#define OTA_CHA_RX_UUID BT_UUID_DECLARE_128(0xe4,0x9a,0xda,0xe2,0xf6,0x9a,0x11,0xe8,\
		0x8e,0xb2,0xf2,0x80,0x1f,0x1b,0x9f,0xd1)
static struct le_gatt_attr dae_ble_gatt_attr[] = {
	BT_GATT_PRIMARY_SERVICE(OTA_SERVICE_UUID),
	BT_GATT_CHARACTERISTIC(OTA_CHA_TX_UUID,  ATT_READ | ATT_NOTIFY | ATT_EXTENDED_PROPERTIES, NULL, (EXPECT_ATT_MTU - 3), NULL),
	BT_GATT_CLIENT_CHRC_CONFIG(GATT_CLIENT_CHARACTERISTIC_CONFIGURATION_INDICATIONS_ENABLED, NULL),
	BT_GATT_CHARACTERISTIC(OTA_CHA_RX_UUID, ATT_READ | ATT_WRITE | ATT_WRITE_NORSP, NULL, (EXPECT_ATT_MTU - 3), NULL)
};

const static struct dae_backend_bt_init_param bt_init_param = {
	.spp_uuid = dae_spp_uuid,
	.le_gatt_attr = &dae_ble_gatt_attr[0],
	.tx_attr = &dae_ble_gatt_attr[1],
	.ccc_attr = &dae_ble_gatt_attr[2],
	.rx_attr = &dae_ble_gatt_attr[3],
};



dae_sppble_tool_data_t g_dae_sppble_tool;


static int dae_params_update(void)
{
	void* dump_player = NULL;
	int data_status = 0;
	int data_len = 0;
	int buffer_addr = 0;


	dump_player = media_player_get_current_dumpable_player();
	int ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_DATA_STATUS, 0, &data_status);

#if 0
    if(data_status == DAE_DATA_APPLIED){
        static void *excu_app = NULL;
        if(excu_app != dump_player){
            SYS_LOG_INF("exc %p, cur %p", excu_app,dump_player);

            if(dump_player){
                os_sleep(100);
				media_player_set_effect_addr(dump_player, (void *)buffer_addr);
                media_player_set_effect_param_update(dump_player, NULL, 0);
                excu_app = dump_player;
            }
            return 0;
        }
    }
#endif

    if(!dump_player)
	{
		return -1;
	}

    if(!ret && data_status == DAE_DATA_FISHED && dump_player)
	{
		ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_BUFFER_ADDR, 0, &buffer_addr);

		if(!ret && buffer_addr)
		{
			ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_DATA_LEN, 0, &data_len);
			if(!ret && data_len <= MALLEUS_DAE_PARAM_SIZE && data_len > 0)
			{
#if 0
				int sample_rate = 0;
				int ret = media_player_get_effect_input_sample_rate(dump_player, &sample_rate);
				if(!ret){
					static u8_t num = 0;
					dae_tool_burn_to_flash(num, sample_rate, (void *)buffer_addr, MALLEUS_DAE_PARAM_SIZE);
					num ++;
					if(num > 3){
						num = 0;
					}
				}
#endif

				media_player_set_effect_addr(dump_player, (void *)buffer_addr);
				media_player_set_effect_param_update(dump_player, NULL, 0);

				tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_SET_DATA_STATUS, DAE_DATA_APPLIED, NULL);
				SYS_LOG_INF("update_%d Byte success\n", MALLEUS_DAE_PARAM_SIZE);
				return 0;
			}
		}
	}
	return -1;
}

int audio_effect_get_dae_info(int eq_id, int sample_rate, void **buf, int *len)
{
    int data = 0;
    int buf_sr = 0;
    int ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_DATA_STATUS, 0, &data);
    ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_SAMPLE_RATE, 0, &buf_sr);
    if(data == DAE_DATA_APPLIED && buf_sr == sample_rate){
        int dae_buf = 0;
        int dae_len = 0;
        ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_BUFFER_ADDR, 0, &dae_buf);
        ret = tool_backend_ioctl(g_dae_sppble_tool.dae_backend_bt, DAE_BACKEND_IOCTL_GET_DATA_LEN, 0, &dae_len);
        if(dae_buf && dae_len){
            *buf = (void*)dae_buf;
            *len = dae_len;
            SYS_LOG_INF("used online data 0x%x, len %d", dae_len, dae_len);
            return 0;
        }
    }

    static char dae_data[MALLEUS_DAE_PARAM_SIZE];
    memset(dae_data, 0,  MALLEUS_DAE_PARAM_SIZE);
    int dae_len =  dae_get_user_effect_by_eq_id(eq_id, sample_rate, dae_data, sizeof(dae_data));

    if(dae_len <=0){
        return -1;
    }
    *buf = dae_data;
    *len = dae_len;
    return 0;

}

static void tool_sppble_process_deal(void *p1, void *p2, void *p3)
{

	printk("[%s]: start\n",__func__);

	int err = tool_backend_open(g_dae_sppble_tool.dae_backend_bt);
	if (err) {
		printk("[%s]: open dae backend err %d\n",__func__, err);
		return ;
	}

	u32_t processed_cmd = 0;

	while (g_dae_sppble_tool.working)
	{
		os_sleep(15);
		dae_process_command(&processed_cmd);
		if(processed_cmd){
			printk("[%s] processed_cmd 0x%x\n",__func__, processed_cmd);
		}

		dae_params_update();

	}

	os_sem_give(&g_dae_sppble_tool.close_sem);
}

int dae_sppble_state_change(u8_t state)
{
	printk("[%s]: Change dae_sppble_task %d\n",__func__, state);

	if(state){
		if (g_dae_sppble_tool.stack)
			return -EALREADY;

		g_dae_sppble_tool.stack = app_mem_malloc(CONFIG_TOOL_STACK_SIZE);

		if (!g_dae_sppble_tool.stack) {
			printk("[%s]: stack malloc failed \n",__func__);
			return -ENOMEM;
		}
        if(!g_dae_sppble_tool.working){
    		g_dae_sppble_tool.working = 1;
    		//os_sem_init(&g_dae_sppble_tool.close_sem, 0, 1);

    		os_thread_create(g_dae_sppble_tool.stack, CONFIG_TOOL_STACK_SIZE,
    				tool_sppble_process_deal, NULL, NULL, NULL, 11, 0, OS_NO_WAIT);

        }

	}else{
#if 0
		g_dae_sppble_tool.working = 0;
		os_sem_take(&g_dae_sppble_tool.close_sem, OS_MSEC(1000));

		if(g_dae_sppble_tool.stack){
			app_mem_free(g_dae_sppble_tool.stack);
			g_dae_sppble_tool.stack = NULL;
		}
		tool_backend_close(g_dae_sppble_tool.dae_backend_bt);
#endif
	}
	return 0;
}




static void dae_app_backend_callback(struct tool_backend *backend, int state)
{
	struct app_msg msg = {0};
	msg.type = MSG_SPPBLE_DAE_TOOL_CHANGE;
	//msg.ptr = APP_ID_BTMUSIC;
	msg.cmd = !!state;
	send_async_msg(APP_ID_MAIN, &msg);
}


int dae_app_init_bluetooth(void)
{
	//ACT_LOG_ID_INF(ALF_STR_ota_app_init_bluetooth__SPP_UUID, 0);
	print_buffer(bt_init_param.spp_uuid, 1, 16, 16, 0);

	g_dae_sppble_tool.dae_backend_bt = tool_backend_bt_init(dae_app_backend_callback,
			(struct dae_backend_bt_init_param *)&bt_init_param);
	if (!g_dae_sppble_tool.dae_backend_bt) {
		printk("[%s]: failed \n", __func__);
		return -ENODEV;
	}

	return 0;
}

