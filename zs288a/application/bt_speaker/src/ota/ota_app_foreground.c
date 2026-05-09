/*
 * Copyright (c) 2019 Actions Semiconductor Co, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <thread_timer.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <app_defines.h>
#include <bt_manager.h>
#include <sys_manager.h>
#include <ota_upgrade.h>
#include <ota_backend.h>
#include <drivers/nvram_config.h>
#include "ota_app.h"
#include <zephyr/drivers/flash.h>
#include <bt_player.h>
#include "sys_standby.h"
#include "wakelock.h"
#include "app_msg.h"
#ifdef CONFIG_TTS_MANAGER
#include "tts_manager.h"
#endif
#include "../../src/main/main.h"

#ifdef CONFIG_DVFS
#include <drivers/dvfs.h>
#endif

#ifdef CONFIG_PROPERTY
#include <property_manager.h>
#endif

#ifdef CONFIG_OTA_BACKEND_BLUETOOTH
#include "ota_backend_bt.h"
#endif
#ifdef CONFIG_OTA_BACKEND_DISK
#include <zephyr/fs/fs.h>
#include "ota_backend_disk.h"
#include "ota_manifest.h"
#endif
#ifdef CONFIG_OTA_BACKEND_UART
#include "ota_uart_config.h"
#include <ota_backend_uart.h>
#include <crc.h>
#endif

#define CONFIG_OTA_STACK_SIZE 		(2048)
#define CONFIG_OTA_STATE_FLAG		"REC_OTA_FLAG"



#if defined(CONFIG_OTA_BACKEND_DISK) || defined(CONFIG_OTA_BACKEND_BLUETOOTH) || defined(CONFIG_OTA_BACKEND_UART)
static void *backend_bt = NULL;
static void *backend_disk = NULL;
static void *backend_uart = NULL;
#endif
io_stream_t sppble_stream_handle = NULL;
static int ota_proecess_flag = 0;
static ota_type_t g_ota_type =  OTA_TYPE_DISK;
static char *ota_thread_stack = NULL;
void *g_ota;
extern io_stream_t sppble_stream_tws_create(void *param);

#ifdef CONFIG_OTA_BACKEND_DISK
extern struct ota_image *ota_image_init(void);
extern int ota_image_open(struct ota_image *img);
extern int ota_image_bind(struct ota_image *img, struct ota_backend *backend);
extern int ota_image_close(struct ota_image *img);
extern int ota_image_unbind(struct ota_image *img, struct ota_backend *backend);
extern void ota_image_exit(struct ota_image *img);
#endif

os_sem ota_exit_sem;


/* When an upgrade is needed, call this function to send a message for the upgrade */
void ota_enter(ota_type_t type)
{
    SYS_LOG_INF("ota upgrade type %d\n", type);
    g_ota_type = type;
    struct app_msg msg = {0};
    msg.type = MSG_ENTER_OTA;
    send_async_msg("main", &msg);
}

void _ota_start(void)
{
	struct app_msg msg = {0};
	msg.type = MSG_OTA_START;
	send_async_msg("main", &msg);
}

void _ota_exit(void)
{
	struct app_msg msg = {0};
	msg.type = MSG_OTA_EXIT;
	send_async_msg("main", &msg);
}

bool ota_is_in_process(void)
{
	if(ota_proecess_flag) {
		return true;
	}
	return false;
}

void ota_set_process(bool flag)
{
	ota_proecess_flag = flag;
}

static void sys_reboot_by_ota(void)
{
	struct app_msg  msg = {0};
	msg.type = MSG_REBOOT;
	msg.cmd = REBOOT_REASON_OTA_FINISHED;
	send_async_msg("main", &msg);
}

static void _ota_app_notify(ota_state_e state)
{
	SYS_LOG_INF("ota state: %d", state);

	if (state == OTA_DONE) {
		nvram_config_set(CONFIG_OTA_STATE_FLAG, "yes", 4);
	}
}

#ifdef CONFIG_OTA_FAIL_REBOOT
static void _ota_reboot_and_play_fail_tts(void)
{
	btplayer_usb_ctrl(0);
	os_sleep(10);

	btplayer_media_open();
	os_sleep(500);

	ota_set_process(false);

	#ifdef CONFIG_TTS_MANAGER
	tts_player_stop();
	tts_event_notify(TTS_EVENT_START_PLAY_TTS, "ota_fail.act", false);
	os_sleep(50);
	int timeout = 0;
	while((tts_player_is_playing() == true) && (timeout++ < 50)) {
		os_sleep(100);
		printk("ota exit: tts playing, has been waiting for %d ms\n", timeout * 100);
	}

	if((timeout >= 50) && (tts_player_is_playing() == true)) {
		tts_player_stop();
		printk("ota exit: tts playing abort to stop\n");
	}
	#endif

	sys_reboot_by_ota();
}
#endif


#if defined(CONFIG_OTA_BACKEND_DISK) || defined(CONFIG_OTA_BACKEND_BLUETOOTH) || defined(CONFIG_OTA_BACKEND_UART)
/* ota backend callback */
static void ota_backend_callback(void *backend, int cmd, int state)
{
	SYS_LOG_INF("backend %p cmd %d state %d", backend, cmd, state);
	SYS_LOG_INF("backend_disk:%p  backend_uart:%p  backend_bt:%p",
			backend_disk, backend_uart, backend_bt);

	//char* current_app = app_manager_get_current_app();
	int current_mode = btplayer_get_mode();

	if (BTPLAYER_MODE_BR_CALL == current_mode) {
		SYS_LOG_WRN("btcall unsupport ota, skip...");
		return;
	}
	if (cmd == OTA_BACKEND_UPGRADE_STATE) 
	{
		if (state == OTA_STATE_OK) 
		{
			if(backend == backend_bt)
			{
				printf("ota backend bluetooth start\n");
				ota_enter(OTA_TYPE_BLUETOOTH);
				_ota_start();
			}
			else if(backend == backend_uart)
			{
				printf("ota backend uart start\n");
				_ota_start();
			}
			else if(backend == backend_disk)
			{
				printf("ota backend disk start\n");
				_ota_start();
			}
		}
		else
		{
			ota_upgrade_detach_backend(g_ota, backend);
		}
	} 
	else if (cmd == OTA_BACKEND_UPGRADE_PROGRESS) 
	{
		SYS_LOG_INF("upgrade progress ==> %d", state);
	}
}
#endif

#ifdef CONFIG_OTA_BACKEND_BLUETOOTH
/* UUID order using BLE format */

/*  ota uuid spp */
static const u8_t ota_spp_uuid[16] = {0xFB, 0x34, 0x9B, 0x5F, 0x80, \
	0x00, 0x00, 0x80, 0x00, 0x10, 0x00, 0x00, 0x03, 0xe0, 0x00, 0x00};

/* BLE */
/*	"e49a25f8-f69a-11e8-8eb2-f2801f1b9fd1" reverse order  */
#define OTA_SERVICE_UUID BT_UUID_DECLARE_128( \
				0xd1, 0x9f, 0x1b, 0x1f, 0x80, 0xf2, 0xb2, 0x8e, \
				0xe8, 0x11, 0x9a, 0xf6, 0xf8, 0x25, 0x9a, 0xe4)

/* "e49a25e0-f69a-11e8-8eb2-f2801f1b9fd1" reverse order */
#define OTA_CHA_RX_UUID BT_UUID_DECLARE_128( \
				0xd1, 0x9f, 0x1b, 0x1f, 0x80, 0xf2, 0xb2, 0x8e, \
				0xe8, 0x11, 0x9a, 0xf6, 0xe0, 0x25, 0x9a, 0xe4)

/* "e49a28e1-f69a-11e8-8eb2-f2801f1b9fd1" reverse order */
#define OTA_CHA_TX_UUID BT_UUID_DECLARE_128( \
				0xd1, 0x9f, 0x1b, 0x1f, 0x80, 0xf2, 0xb2, 0x8e, \
				0xe8, 0x11, 0x9a, 0xf6, 0xe1, 0x28, 0x9a, 0xe4)

static struct bt_gatt_attr ota_gatt_attr[] = {
	BT_GATT_PRIMARY_SERVICE(OTA_SERVICE_UUID),

	BT_GATT_CHARACTERISTIC(OTA_CHA_RX_UUID, BT_GATT_CHRC_WRITE | BT_GATT_CHRC_WRITE_WITHOUT_RESP,
						BT_GATT_PERM_WRITE, NULL, NULL, NULL),

	BT_GATT_CHARACTERISTIC(OTA_CHA_TX_UUID, BT_GATT_CHRC_NOTIFY,
				BT_GATT_PERM_READ | BT_GATT_PERM_WRITE, NULL, NULL, NULL),

	BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
};

static const ota_backend_bt_param_t bt_init_param = {
	.spp_uuid = ota_spp_uuid,
	.gatt_attr = &ota_gatt_attr[0],
	.attr_size = ARRAY_SIZE(ota_gatt_attr),
	.tx_chrc_attr = &ota_gatt_attr[3],
	.tx_attr = &ota_gatt_attr[4],
	.tx_ccc_attr = &ota_gatt_attr[5],
	.rx_attr = &ota_gatt_attr[2],
	.read_timeout = OTA_BT_READ_TIMEOUT,
	.write_timeout = OTA_BT_WRITE_TIMEOUT,
};

int ota_app_init_bluetooth(void)
{
	if (sppble_stream_handle)
	{
		SYS_LOG_INF("sppble exist! %p\n", sppble_stream_handle);
		ota_backend_stream_set(sppble_stream_handle);
		return 0;
	}

	SYS_LOG_INF("ota backend bluetooth init");

	backend_bt = ota_backend_bt_init(ota_backend_callback,
			(ota_backend_bt_param_t *)&bt_init_param, sppble_stream_tws_create, &sppble_stream_handle);

	if (!backend_bt) {
		SYS_LOG_INF("failed");
		return -ENODEV;
	}
	
	return 0;
}

#endif


#ifdef CONFIG_OTA_BACKEND_DISK
ota_backend_disk_param_t disk_init_param = {
	.fpath = OTA_FILE_IN_SDCARD,
};

int ota_disk_init(void)
{
	backend_disk = ota_backend_disk_init(ota_backend_callback, &disk_init_param);
	if (!backend_disk) {
		SYS_LOG_INF("failed to init disk ota");
		return -ENODEV;
	}
	ota_backend_callback(backend_disk, OTA_BACKEND_UPGRADE_STATE, OTA_STATE_OK);
	return 0;
}

static void ota_disk_deinit(void)
{
	if (backend_disk){
		ota_backend_disk_exit(backend_disk);
		backend_disk = NULL;
	}
}

bool check_ota_version_code(void)
{
	const struct fw_version *cur_ver;
	struct ota_manifest manifest;
	struct ota_image *ota_image;
	bool result = false;
	int err = 0;
	struct ota_backend *_backend_disk = ota_backend_disk_init(ota_backend_callback, &disk_init_param);

	ota_image = ota_image_init();
	ota_image_bind(ota_image, _backend_disk);
	err = ota_image_open(ota_image);
	if (err) {
		SYS_LOG_ERR("ota image open failed, err:%d", err);
		return false;
	}
	err = ota_manifest_parse_file(&manifest, ota_image, "ota.xml");
	if (err) {
		SYS_LOG_INF("cannot get manifest file in image, err:%d", err);
		return false;
	}
	cur_ver = fw_version_get_current();
	SYS_LOG_INF("image file version_code:0x%08X", manifest.fw_ver.version_code);
	SYS_LOG_INF("current file version_code:0x%08X", cur_ver->version_code);

	if(cur_ver->version_code != manifest.fw_ver.version_code) {
		SYS_LOG_INF("version_code are different, an upgrade is allowed");
		result = true;
	} else {
		SYS_LOG_INF("version_code is the same, an upgrade is not allowed");
		result = false;
	}
	ota_image_close(ota_image);
	ota_image_unbind(ota_image, _backend_disk);
	ota_image_exit(ota_image);

	if (_backend_disk){
		SYS_LOG_INF("ota_backend_disk_exit");
		ota_backend_disk_exit(_backend_disk);
		_backend_disk = NULL;
	}
	return result;
}

bool check_ota_file_exist(char *path)
{
	if(ota_is_in_process()) {
		SYS_LOG_INF("Disk: OTA is already running, not allowed to OTA again\r\n");
		return false;
	}
	if(path == NULL) {
		return false;
	}
	struct fs_dirent entry;
	if (fs_stat(path, &entry) == 0) {
		disk_init_param.fpath = path;
		SYS_LOG_INF("file: %s is exist, disk_init_param.fpath is %s",
			path, disk_init_param.fpath);
		return check_ota_version_code();
	}
	return false;
}

#endif

#ifdef CONFIG_OTA_BACKEND_UART
ota_backend_uart_param_t uart_init_param = {
	.write = ota_uart_buffer_write,
	.read = ota_uart_buffer_read,
	.clear = ota_uart_buffer_flush,
};
static int ota_uart_init(void)
{
	ota_uart_config_init("uart1", 3000000);

	backend_uart = ota_backend_uart_init(ota_backend_callback, &uart_init_param);
	if (!backend_uart) {
		SYS_LOG_INF("ota backend init failed");
		return -ENODEV;
	}
	return 0;
}
static int ota_uart_deinit(void)
{	
	if(backend_uart) {
		ota_backend_uart_exit(backend_uart);
		backend_uart = NULL;
		ota_uart_config_deinit();
	}
	return 0;
}
#endif


/* The entry function of the OTA processing thread */
static void ota_process_deal(void *p1, void *p2, void *p3)
{
	SYS_LOG_INF("Creating OTA extra process thread\n");

	ota_type_t _type = (ota_type_t)(uintptr_t)p1;
	int err = -1;
	char ota_flag[4] = {0};
	bool ota_status = false;

#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
	dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "ota"); //  DVFS_LEVEL_HIGH_PERFORMANCE
#endif

	ota_upgrade_param_t param;

	memset(&param, 0x0, sizeof(ota_upgrade_param_t));

	param.notify = _ota_app_notify;
	param.flag_use_recovery = 1;
	param.flag_use_recovery_app = 0;
	param.flag_erase_part_for_upg = 1;
	SYS_LOG_INF("version control %d ", CONFIG_ENABLE_VERSION_CONTROL);

	if (!CONFIG_ENABLE_VERSION_CONTROL)
		param.no_version_control = 1;

	g_ota = ota_upgrade_init(&param);
	if (!g_ota) {
		SYS_LOG_INF("init failed");
		return;
	}

#ifdef CONFIG_OTA_BACKEND_BLUETOOTH
	if(OTA_TYPE_BLUETOOTH == _type) {
		err = ota_upgrade_attach_backend(g_ota, backend_bt);
	}
#endif
#ifdef CONFIG_OTA_BACKEND_DISK
	if(OTA_TYPE_DISK == _type) {
		err = ota_upgrade_attach_backend(g_ota, backend_disk);
	}
#endif
#ifdef CONFIG_OTA_BACKEND_UART
	if(OTA_TYPE_UART == _type) {
		err = ota_upgrade_attach_backend(g_ota, backend_uart);
	}
#endif

	if(err) {
		SYS_LOG_INF("unable to attach backend. errCode: %d\n", err);
		return;
	}

	/* Start upgrade. Return 0 if upgrade is successful */
	printk("ota_upgrade_start\n");

 	if (ota_upgrade_start(g_ota)) {
	
		nvram_config_get(CONFIG_OTA_STATE_FLAG, ota_flag, 4);
		if (memcmp(ota_flag, "no", strlen("no"))) {
			nvram_config_set(CONFIG_OTA_STATE_FLAG, "no", 4);
		}
		ota_status = false;
		SYS_LOG_INF("ota fail.");
	} else {
		ota_status = true;
		SYS_LOG_INF("ota suss.");
	}

#ifdef CONFIG_DVFS_DYNAMIC_LEVEL
		dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "ota");
#endif

	os_thread_priority_set(k_current_get(), -1);

	if(ota_status == false) {
		SYS_LOG_INF("ota_process_deal exit\n");
		#ifdef CONFIG_OTA_FAIL_REBOOT
		_ota_reboot_and_play_fail_tts();
		#else
		_ota_exit();
		#endif
	} else {
		SYS_LOG_INF("ota_process_deal sys reboot by ota\n");
		sys_reboot_by_ota();
	}
	SYS_LOG_INF("give ota_exit_sem\n");
	os_sem_give(&ota_exit_sem);
}

int ota_start(ota_type_t type)
{
	if (ota_thread_stack)
	{
		SYS_LOG_ERR("OTA ERR!");
		return -EALREADY;
	}

	ota_thread_stack = app_mem_malloc(CONFIG_OTA_STACK_SIZE);
	if (!ota_thread_stack) {
		SYS_LOG_ERR("ota thread stack mem_malloc failed");
		return -ENOMEM;
	}

	os_tid_t ota_tid = (os_tid_t)os_thread_create(ota_thread_stack, CONFIG_OTA_STACK_SIZE,
		ota_process_deal, (void *)((uintptr_t)type), NULL, NULL, CONFIG_APP_PRIORITY + 1, 0, 0);
	os_thread_name_set(ota_tid, "ota_thread");

	printk("ota thread created done, tid: %p\n", ota_tid);
	return 0;
}



static void _btota_bt_event_proc(struct app_msg *msg)
{
	SYS_LOG_INF("cmd 0x%x",msg->cmd);

	switch (msg->cmd) {

//      	case BT_TWS_DISCONNECTED:
//      	{
//      		SYS_LOG_INF("OTA->bt event->TWS_DISCONNECTED\n");
//      		break;
//      	}

		default:
		{
			SYS_LOG_INF("invalid msg->cmd 0x%x.",msg->cmd);
			break;
		}
	}
}



int ota_init(ota_type_t type)
{
	int ret = -1;
	SYS_LOG_INF("type = %d", type);

#ifdef CONFIG_OTA_BACKEND_DISK
	if(type == OTA_TYPE_DISK) {
		ret = ota_disk_init();
	}
#endif

#ifdef CONFIG_OTA_BACKEND_UART
	if(type == OTA_TYPE_UART) {
		ret = ota_uart_init();
	}
#endif

	if (ret < 0) {
		SYS_LOG_ERR("Failed to init type %d OTA backend", type);
		#ifdef CONFIG_OTA_FAIL_REBOOT
		_ota_reboot_and_play_fail_tts();
		#else
		_ota_exit();
		#endif
		return -1;
	}

	SYS_LOG_INF("Init type %d OTA backend done", type);

	return 0;
}


void ota_deinit(ota_type_t type)
{
	SYS_LOG_INF("type %d deinit", type);
#ifdef CONFIG_OTA_BACKEND_DISK
	if(type == OTA_TYPE_DISK) {
		ota_disk_deinit();
	}
#endif
#ifdef CONFIG_OTA_BACKEND_UART
	if(type == OTA_TYPE_UART) {
		ota_uart_deinit();
	}
#endif
	if (ota_thread_stack) {
		app_mem_free(ota_thread_stack);
		ota_thread_stack = NULL;
	}
	SYS_LOG_INF("ota deinit done");
}




//================================================OTA SCENE============================================
void ota_app_main(void)
{
	struct app_msg msg = {0};
	bool terminaltion = false;
	bool reboot_flag = false;

	sys_wakelock_lock(STANDBY_NORMAL);
	os_sem_init(&ota_exit_sem, 0, 1);

	printk("%s type = %d\n", __func__, g_ota_type);

	if(g_ota_type != OTA_TYPE_BLUETOOTH){
		/* Bluetooth is initialized elsewhere */
		ota_init(g_ota_type);
	}

	while (!terminaltion) {
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			int result = 0;

			SYS_LOG_INF("msg type %d", msg.type);
			switch (msg.type) {
			case MSG_OTA_START:
				ota_start(g_ota_type);
				break;

			case MSG_OTA_EXIT:
				SYS_LOG_INF("ota application exit!");
				terminaltion = true;
				break;
			
			case MSG_TTS_EVENT:
				printk("[%s] MSG_TTS_EVENT\n", __func__);
				if(tws_sync_control(&msg)) {
					tts_event_process(&msg);  
				}
				break;

			case MSG_HOTPLUG_EVENT:
				#if 0
				printk("[%s] MSG_HOTPLUG_EVENT\n", __func__);
				if(tws_sync_control(&msg)) {
					hotplug_event_process(&msg);
				} else {
					hotplug_event_process_in_silence(&msg);
				}
				#else
				SYS_LOG_INF("hotplug event cmd %d, but not to process", msg.cmd);
				#endif
				break;

 			case MSG_BT_EVENT:
				_btota_bt_event_proc(&msg);
				break;

			case MSG_INPUT_EVENT:
				SYS_LOG_INF("input event cmd %d, but not to process", msg.cmd);
				break;

			case MSG_UI_EVENT:
				SYS_LOG_INF("ui event cmd %d, but not to process", msg.cmd);
				break;

			// After a successful upgrade and restart, enter this case
			case MSG_REBOOT:
				SYS_LOG_INF("rcv reboot msg\n");
				os_sleep(100);
				reboot_flag = true;
				terminaltion = true;
				break;

			default:
				SYS_LOG_ERR("unknown: 0x%x!", msg.type);
				break;
			}

			if (msg.callback != NULL)
				msg.callback(&msg, result, NULL);
		}

		if (!terminaltion) {
		    thread_timer_handle_expired();
		}
	}
	sys_wakelock_unlock(STANDBY_NORMAL);

	if (os_sem_take(&ota_exit_sem, 2000) != 0) {
		SYS_LOG_INF("take ota_exit_sem timeout");
	} else {
		SYS_LOG_INF("take ota_exit_sem success");
		ota_deinit(g_ota_type);
	}

	if(reboot_flag == true) {
        SYS_LOG_INF("ota scene reboot");
		/* Whether the upgrade is successful or fails, it will end up here */
		property_flush(NULL);
		sys_pm_reboot(0);
    }
}

