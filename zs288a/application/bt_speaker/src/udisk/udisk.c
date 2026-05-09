#include "udisk.h"
#include <bt_manager.h>
#include <bt_player.h>
#include <storage/disk_access.h>

static struct udisk_app_t *p_udisk_app;

#define PAGE_SIZE	CONFIG_MASS_STORAGE_BUF_SIZE
static u8_t data_buf[PAGE_SIZE*2] __aligned(4);



/*
Returns: 0, if succeed   errCode, if failed
*/
int udisk_storage_media_init(void)
{
	int ret;

	if (disk_access_init("SD") != 0) {
		printk("Storage init ERROR!\n");
		return -1;
	}

	/* Register string descriptor */
	ret = usb_device_register_string_descriptor(MANUFACTURE_STR_DESC,
					CONFIG_APP_MASS_STORAGE_MANUFACTURER,
					strlen(CONFIG_APP_MASS_STORAGE_MANUFACTURER));
	if (ret) {
			return ret;
	}

	ret = usb_device_register_string_descriptor(PRODUCT_STR_DESC,
					CONFIG_APP_MASS_STORAGE_PRODUCT,
					strlen(CONFIG_APP_MASS_STORAGE_PRODUCT));
	if (ret) {
			return ret;
	}

	ret = usb_device_register_string_descriptor(DEV_SN_DESC,
					CONFIG_APP_MASS_STORAGE_SN,
					strlen(CONFIG_APP_MASS_STORAGE_SN));
	if (ret) {
			return ret;
	}

	/* Register device descriptor */
	usb_device_register_descriptors(mass_storage_fs_descriptor, mass_storage_hs_descriptor, COUNTOF(mass_storage_hs_descriptor));

	ret=usb_mass_storage_init(NULL, data_buf, PAGE_SIZE*2);

	return ret;
}

int usb_mass_storage_app_deinit(void)
{
	return 0;
}


static void udisk_exit_by_pc_cmd(void)
{
    struct app_msg msg = {0};

    msg.type = MSG_SWITCH_APP;
	msg.value = BTPLAYER_MODE_BR_MUSIC;
    send_async_msg(APP_ID_BTPLAYER, &msg);
}


static int _udisk_init()
{
	int ret = 0;

    p_udisk_app = app_mem_malloc(sizeof(struct udisk_app_t));
    if (!p_udisk_app) {
        SYS_LOG_ERR("udisk mem_malloc failed.\n");
        ret = -ENOMEM;
        return ret;
    }

    memset(p_udisk_app, 0, sizeof(struct udisk_app_t));

#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
    soc_dvfs_set_level(SOC_DVFS_LEVEL_ALL_PERFORMANCE, APP_ID_USOUND_SINGLE);
#endif
	/* usb hardware init */
	board_usb_init();

    ret = udisk_storage_media_init(); 
    if(!ret){
		SYS_LOG_INF("USB massive storage device enable.\n");
	
    }

    return ret;
}

static int _udisk_exit()
{
	SYS_LOG_INF("%s %d\n", __func__, __LINE__);

    if (!p_udisk_app) {
        goto exit;
    }


#ifdef CONFIG_SOC_DVFS_DYNAMIC_LEVEL
    soc_dvfs_unset_level(SOC_DVFS_LEVEL_ALL_PERFORMANCE, APP_ID_USOUND_SINGLE);
#endif

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
#endif

    app_mem_free(p_udisk_app);
    p_udisk_app = NULL;
	
	usb_mass_storage_app_deinit();//#todo
    exit:
		SYS_LOG_INF("udisk exited.\n");
		return 0;
}

static int _udisk_proc_msg(struct app_msg* msg)
{
	switch (msg->type)
    {
        //deal with BT message
        case MSG_BT_EVENT:
		udisk_bt_event_proc(msg);

        break;

        case MSG_INPUT_EVENT:
        udisk_input_event_msg_proc(msg);
        break;

        case MSG_SDCARD_INSERT:		
		//usb_mass_storage_add_lun(MSC_DISK_SD);	
        break;

        case MSG_SDCARD_DRAWOUT:	
        //usb_mass_storage_remove_lun();
        break;

        case 0://MSG_UDISK_SWITCH_TO_STUB: 
        os_sleep(20);
        udisk_exit_by_pc_cmd();
        break;

        default:
		SYS_LOG_ERR("unknown cmd.\n");
        break;
    }
	return 0;
}


struct udisk_app_t *udisk_get_app(void)
{
    return p_udisk_app;
}

static uint32_t _udisk_get_state()
{/*
	if(mass_storage_get_running_state())
	{
        return UDISK_STATUS_RUNNING;
    }
    else
	{
        return UDISK_STATUS_STANDBY;
    }
 */
 return 0;
}

BTPLAYER_MODE_DEFINE(BTPLAYER_MODE_UDISK, BTPLAYER_UDISK_PRIORITY, _udisk_init, _udisk_exit, 
		_udisk_proc_msg, _udisk_get_state);

