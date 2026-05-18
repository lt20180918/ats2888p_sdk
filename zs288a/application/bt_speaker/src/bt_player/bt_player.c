
#define SYS_LOG_DOMAIN "bt_player"

#include <zephyr/logging/log.h>
#include <mem_manager.h>
#include <app_manager.h>
#include <srv_manager.h>
#include <msg_manager.h>
#include <sys_monitor.h>
#include <input_keypad.h>
#include <thread_timer.h>
#include <zephyr/kernel.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <bt_manager.h>
#include <media_type.h>
#include "app_defines.h"
#include "ui_event.h"
#include <sys_event.h>
#include <property_manager.h>
#include "bt_player_private.h"
#include "karaoke/karaoke.h"
#include "live/live.h"
#include "tws_bms.h"
#include "broadcast.h"


extern btplayer_mode_t __btplayer_mode_entry_table[];
extern btplayer_mode_t __btplayer_mode_entry_end[];

static btplayer_context_t btplayer_manager = {0};
struct bt_manager_tws_report tws_msg = {0};

#ifdef CONFIG_MEDIA_TEST_RESTART_PLAYER
#define TEST_RESTART_TIME_MIN	1000
#define TEST_RESTART_TIME_MAX	2000
int player_restart_work_handle(void)
{
	btplayer_context_t *ctx = btplayer_get_context();
	static uint32_t interval = 0;
	static uint32_t last = 0;
	uint32_t curr;
	uint32_t t;

	if (ctx->autotest_flag == 0) {
		return 0;
	}

	if (interval == 0) {
		interval = TEST_RESTART_TIME_MIN;
		last = k_uptime_get_32();
	}

	curr = k_uptime_get_32();
	t = curr -last;
	if (t >= interval) {
		SYS_LOG_INF("media restart @ %d", curr);
		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_MEDIA_RESTART, NULL, 0);

		last = curr;
		#if (TEST_RESTART_TIME_MAX > TEST_RESTART_TIME_MIN)
		interval = TEST_RESTART_TIME_MIN + (curr * (7*11*13*17)) % (TEST_RESTART_TIME_MAX - TEST_RESTART_TIME_MIN);
		SYS_LOG_INF("media restart interval %d", interval);
		#endif
	}

	return 0;
}
#endif

/*----------------------media encoding format convertion----------------------*/
enum media_type audio_codec_type_2_media_type(uint8_t coding_format)
{
	switch (coding_format) {
	case BT_AUDIO_CODEC_LC3:
		return NAV_TYPE;
	case BT_AUDIO_CODEC_CVSD:
		return CVSD_TYPE;
	case BT_AUDIO_CODEC_MSBC:
		return MSBC_TYPE;
	case BT_AUDIO_CODEC_AAC:
		return AAC_TYPE;
	case BT_AUDIO_CODEC_SBC:
		return SBC_TYPE;
	case BT_AUDIO_CODEC_LDAC:
		return LDAC_TYPE;
	default:
		break;
	}
	return UNSUPPORT_TYPE;
}

btplayer_context_t *btplayer_get_context(void)
{
	return &btplayer_manager;
}

static btplayer_mode_t *_btplayer_get_mode_ctx(btplayer_mode_e mode)
{
	btplayer_mode_t *mode_entry;

	if (mode != BTPLAYER_MODE_NONE) {
		for (mode_entry = __btplayer_mode_entry_table;
		     mode_entry < __btplayer_mode_entry_end;
		     mode_entry++) {
			if (mode == mode_entry->mode) {
				return mode_entry;
			}
		}
	}
	return NULL;
}

int btplayer_get_mode_priority(btplayer_mode_e mode)
{
	btplayer_mode_t *mode_ctx = _btplayer_get_mode_ctx(mode);
	if(mode_ctx)
		return mode_ctx->priority;
	else
		return BTPLAYER_NONE_PRIORITY;
}

/********************************************************************************************************/
static void _event_notify_cb(struct app_msg *msg, int result, void *arg)
{
	if (msg && msg->ptr)
		app_mem_free(msg->ptr);

	if (msg && msg->sync_sem) {
		os_sem_give(msg->sync_sem);
	}
}

int send_msg_to_btplayer(uint8_t type, int cmd, void *data, int len)
{
	btplayer_context_t *btplayer_context = btplayer_get_context();
	
	if(BTPLAYER_STATUS_INITED != btplayer_context->state_flag){
		SYS_LOG_INF("btplayer not inited\n");
		return -1;
	}
	
	struct app_msg  msg = {0};

	if (data && len) {
		msg.ptr = app_mem_malloc(len + 1);
		if (!msg.ptr)
			return -ENOMEM;
		memset(msg.ptr, 0, len + 1);
		memcpy(msg.ptr, data, len);
		msg.callback = _event_notify_cb;
	}

	msg.type = type;
	msg.cmd = cmd;

	if(send_async_msg(APP_ID_BTPLAYER, &msg) == false){
		if (msg.callback){
			app_mem_free(msg.ptr);
		}
		return -1;
	}

	return 0;
}


int send_sync_msg_to_btplayer(uint8_t type, int cmd, void *data)
{
	btplayer_context_t *btplayer_context = btplayer_get_context();

	if(BTPLAYER_STATUS_INITED != btplayer_context->state_flag){
		SYS_LOG_INF("btplayer not inited\n");
		return -1;
	}

	struct app_msg  msg = {0};
	os_sem return_notify;

	os_sem_init(&return_notify, 0, 1);

	msg.type = type;
	msg.cmd = cmd;
	msg.ptr = data;
	msg.sync_sem = &return_notify;
	msg.callback = _event_notify_cb;

	if(send_async_msg(APP_ID_BTPLAYER, &msg) == false){
		SYS_LOG_ERR("btplayer sync msg send failed %d--%d", type, cmd);
		return -1;
	}

	if (os_sem_take(&return_notify, OS_FOREVER) != 0) {
		SYS_LOG_ERR("btplayer sync msg wait timeout \n");
		return -2;
	}

	return 0;
}
/********************************************************************************************************/

int btplayer_set_mode(btplayer_mode_e mode)
{
	btplayer_context_t *ctx = btplayer_get_context();

	SYS_LOG_INF("%d", mode);

	if (ctx->auracast_force_role == BTPLAYER_AURACAST_ROLE_BMR && mode != BTPLAYER_MODE_AURACAST_BMR){
		SYS_LOG_INF("disallow switch in \"Force auracast bmr\"");
		return 0;
	}

	if(mode == BTPLAYER_LAST_MODE) {
		mode = ctx->last_mode;
	}

	send_msg_to_btplayer(MSG_SWITCH_APP, mode, NULL, 0);

	return 0;
}

int btplayer_sync_set_mode(btplayer_mode_e mode)
{
	btplayer_context_t *ctx = btplayer_get_context();

	SYS_LOG_INF("%d", mode);

	if(mode == BTPLAYER_LAST_MODE) {
		mode = ctx->last_mode;
	}

	//send_sync_msg_to_btplayer(MSG_SWITCH_APP, mode, NULL);
	
	struct app_msg  msg = {0};
	os_sem return_notify;

	msg.type = MSG_SWITCH_APP;
	msg.cmd = mode;
	msg.sync_sem = &return_notify;
	msg.reserve = 1;  /*#todo remove it*/
	msg.callback = _event_notify_cb;

	os_sem_init(&return_notify, 0, 1);

	if(send_async_msg(APP_ID_BTPLAYER, &msg) == false){
		SYS_LOG_ERR("btplayer sync msg send failed");
		return -1;
	}

	if (os_sem_take(&return_notify, 5000) != 0) {
		SYS_LOG_ERR("btplayer sync msg wait timeout\n");
		return -2;
	}

	return 0;
}


void btplayer_check_disk(const char *disk)
{
#ifdef CONFIG_RECORDER
    recorder_service_check_disk(disk);
    //record_play_check_disk(disk);
#endif
}

bool btplayer_get_recoding_state(void)
{
#ifdef CONFIG_RECORDER
    return recorder_service_running();
#else
    return 0;
#endif
}

btplayer_mode_e btplayer_get_mode(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if(BTPLAYER_STATUS_INITED == ctx->state_flag)
		return ctx->cur_mode;
	else
		return BTPLAYER_MODE_NONE;
}

btplayer_state_e btplayer_get_state(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->mode_ctx){
		return ctx->mode_ctx->get_state();
	}

	return BTPLAYER_STATE_NONE;
}

uint8_t btplayer_get_conf_tws_role(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	return ctx->conf_tws_role;
}

void bt_player_event_notify(btplayer_event_e event, void *param, int len)
{
	SYS_LOG_INF("event: %d", event);
	btplayer_manager.event_cb(event, param, len, btplayer_manager.usr_arg);
}

static void app_print(btplayer_mode_e mode)
{
    char *app_name = "unknown";
    switch (mode){
    case BTPLAYER_MODE_BR_MUSIC:
	app_name = "btmusic";
	break;
    case BTPLAYER_MODE_LINE_IN:
	app_name = "linein ";
	break;
    case BTPLAYER_MODE_SDCARD_PLAYER:
	app_name = "sdmusic";
	break;
    case BTPLAYER_MODE_USOUND:
	app_name = "  uac  ";
	break;
    case BTPLAYER_MODE_USB_PLAYER:
	app_name = "usbmusic";
	break;
    case BTPLAYER_MODE_RECORD:
	app_name = "record ";
	break;
    case BTPLAYER_MODE_TWS_BMR:
	app_name = "tws_bmr";
	break;
    case BTPLAYER_MODE_AURACAST_BMR:
	app_name = "aura_bmr";
	break;
	case BTPLAYER_MODE_SPDIF:
	app_name = "spdif_rx";
	break;
    default:
	break;
    }

    printk("**********************************************\n");
    printk("******************%s*******************\n", app_name);
    printk("**********************************************\n");
}

int btplayer_do_mode_switch(btplayer_mode_e mode)
{
	btplayer_context_t *ctx = btplayer_get_context();

	os_mutex_lock(&ctx->mutex, OS_FOREVER);

	if (ctx->mode_ctx) {
		ctx->mode_ctx->exit();
		SYS_LOG_INF("exit mode %d.", ctx->cur_mode);
	}
	ctx->last_mode = ctx->cur_mode;
	ctx->cur_mode = mode;

	if(mode == BTPLAYER_MODE_NONE) {
		ctx->mode_ctx = NULL;
	} else {
		ctx->mode_ctx = _btplayer_get_mode_ctx(mode);
		if(!ctx->mode_ctx) {
			ctx->cur_mode = BTPLAYER_MODE_NONE;
		}
	}

	if(ctx->mode_ctx) {
		SYS_LOG_INF("enter mode %d.\n", mode);
		ctx->mode_ctx->enter();
		app_print(mode);
	}

	os_mutex_unlock(&ctx->mutex);

	return 0;
}

static int _btplayer_msg_proc(struct app_msg *msg)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->mode_ctx){
		return ctx->mode_ctx->msg_proc(msg);
	}

	return 0;
}

static void _btplayer_mode_exit(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->mode_ctx){
		ctx->mode_ctx->exit();
		ctx->mode_ctx = NULL;
	}
}

static void _btplayer_exit(void)
{
	SYS_LOG_INF("start btplayer_exit\n");
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->mode_ctx){
		ctx->mode_ctx->exit();
		ctx->mode_ctx = NULL;
	}
	ctx->cur_mode = BTPLAYER_MODE_NONE;
	ctx->state_flag = BTPLAYER_STATUS_UNINITED;

#ifdef CONFIG_BT_MANAGER
	bt_manager_deinit();
	SYS_LOG_INF("bt_manager_deinit done\n");
#endif

#ifdef CONFIG_PROPERTY
	property_flush_req(NULL);
	property_flush_req_deal();
#endif

	app_manager_thread_exit(APP_ID_BTPLAYER);

	SYS_LOG_INF("exit ok\n");
}

#ifdef CONFIG_BT_MANAGER
static void _btplayer_wakelock_proc(msg_type msg_type)
{
	btplayer_context_t *btplayer_context = btplayer_get_context();

	switch(msg_type)
	{
		case MSG_SUSPEND_APP:
			//btplayer_context->mode_ctx->exit();
			SYS_LOG_INF("btplayer suspended\n");
			break;

		case MSG_RESUME_APP:
			//btplayer_context->mode_ctx->enter();
			SYS_LOG_INF("btplayer resumed -> %d\n",btplayer_context->cur_mode);
			break;

		default:
			SYS_LOG_ERR("error msg\n");
			break;
	}
}

static int _btplayer_wakelock_work_handle(void)
{
	static bool is_bt_locked = false;

	if(!bt_manager_enter_sleep_is_allowed() && !is_bt_locked)
	{
		SYS_LOG_INF("BT sstack lock NORMAL\n");
		is_bt_locked = true;
		sys_wakelock_lock(STANDBY_NORMAL);		/*lock for bt manager*/
		SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
	}
	else if(bt_manager_enter_sleep_is_allowed() && is_bt_locked)
	{
		SYS_LOG_INF("BT sstack unlock NORMAL\n");
		is_bt_locked = 0;
		sys_wakelock_unlock(STANDBY_NORMAL);
		SYS_LOG_INF("cur NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
	}

	return SYS_EVENT_NONE;
}
#endif
static void _btplayer_main_loop(void *parama1, void *parama2, void *parama3)
{
	btplayer_context_t *ctx = btplayer_get_context();
	struct app_msg msg = { 0 };
	bool terminated = false;

	SYS_LOG_INF("btplayer thread run");
	ctx->state_flag = BTPLAYER_STATUS_INITED;

#ifdef CONFIG_BT_MANAGER
	bt_manager_init(bt_event_callback);
#else
	extern int ipmsg_btc_powergate(int bt0_enable, int bt1_enable);
	ipmsg_btc_powergate(0, 0);
#endif

	while (!terminated) {
		if (receive_msg(&msg, thread_timer_next_timeout())) {
			SYS_LOG_INF("type %d, value %d\n", msg.type, msg.value);
			switch (msg.type) {
				case MSG_EXIT_APP:
					_btplayer_exit();
					terminated = true;
					break;

				case MSG_SWITCH_APP:
					if(msg.cmd != ctx->cur_mode) {
						if(BTPLAYER_MODE_IDLE == msg.cmd) {
							msg.cmd = BTPLAYER_MODE_BR_MUSIC;
						}
						else {
							bt_player_event_notify(BTPLAYER_EVENT_SWITCH_MODE, &msg.cmd, sizeof(msg.cmd));
						}
						btplayer_do_mode_switch(msg.cmd);
					}
					else {
						SYS_LOG_INF("already in mode: %d\n",msg.cmd);
					}
					break;

#ifdef CONFIG_BT_MANAGER
				case MSG_BT_READY:	//128
					SYS_LOG_INF("RCV MSG_BT_READY");
					os_sem_give(&ctx->player_run_sem);
					bt_manager_post_init_process();
					bt_player_event_notify(BTPLAYER_EVENT_BT_READY, NULL, 0);
					break;

				case MSG_BT_LEAUDIO_RESTART:
					bt_le_audio_exit();
					bt_le_audio_init();
					break;

				case MSG_SUSPEND_APP:
				case MSG_RESUME_APP:
					_btplayer_wakelock_proc(msg.type);
					break;
#endif
				case MSG_MODE_RESTART:
					btplayer_do_mode_switch(btplayer_get_mode());
					break;

				case MSG_RECORDER_START_STOP:
#ifdef CONFIG_RECORDER
					recorder_start_stop(msg.cmd);
#endif
					break;

				case MSG_RECORD_FILE_DEL:
					record_file_del(msg.ptr, msg.cmd);
					break;

				case MSG_KARAOKE_MEDIA_EVENT:
					karaoke_media_event_proc(&msg);
					break;

				case MSG_HOTPLUG_EVENT:
				case MSG_LIVE_EVENT:
					live_msg_proc(&msg);
					break;

				case MSG_BTPALYER_CLOSE:
					if (msg.cmd) {
						//close music media before poweroff
						_btplayer_mode_exit();
					}
					bms_source_exit();
					auracast_bms_source_exit();
					if (!msg.cmd) {
						//enter sleep
						karaoke_player_stop();
					}else{
						//power off
						//fix bt irq not come before poweroff
						karaoke_player_pause();
						karaoke_player_resume(TWS_PAWR_ROLE_NONE);
					}
#ifdef CONFIG_RECORDER
					recorder_start_stop(0);
#endif
					break;

				default:
					_btplayer_msg_proc(&msg);
					break;
			}
			if (msg.callback) {
				msg.callback(&msg, 0, NULL);
			}
		}
	}
}

int btplayer_media_close(void)
{
    send_sync_msg_to_btplayer(MSG_BTPALYER_CLOSE, 0, NULL);
    return 0;
}

int btplayer_media_open(void)
{
    karaoke_player_start();
    return 0;
}

// only for poweroff
int btplayer_media_exit(void)
{
    karaoke_player_exit();
    return 0;
}

static void _volume_work_handler(struct k_work *work)
{
	btplayer_context_t *ctx = btplayer_get_context();

	if (ctx->volume_flag > 0) {
		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_VOLUME_UP, NULL, 0);
	}else if(ctx->volume_flag < 0)
		send_msg_to_btplayer(MSG_MEDIA_EVENT, BTPLAYER_CMD_VOLUME_DOWN, NULL, 0);
	else
		SYS_LOG_WRN("volume_flag:%done\n", ctx->volume_flag);
	
	ctx->volume_flag = 0;
}

int btplayer_init(btplayer_event_callback_t cb, void *arg)
{
	btplayer_context_t *ctx = btplayer_get_context();
	int ret;

#ifdef CONFIG_BT_MANAGER
	/* bluetooth configuration parameters setting*/
	/* BT NAME & MAC are set here */
    if(_bt_manager_parameters_setting_part1() != 0) {
		return -1;
	}
    if(_bt_manager_parameters_setting_part2() != 0) {
		return -1;
	}
#endif
	memset(ctx , 0, sizeof(btplayer_context_t));
	ctx->cur_mode = BTPLAYER_MODE_NONE;
	ctx->last_mode = BTPLAYER_MODE_NONE;
	ctx->mode_num = (__btplayer_mode_entry_end - __btplayer_mode_entry_table);
	ctx->event_cb = cb;
	ctx->usr_arg = arg;

	//ctx->tws_msg_buffer = (uint8_t*)&tws_msg;

	os_mutex_init(&ctx->mutex);
	os_sem_init(&ctx->player_run_sem, 0, 1);
	os_mutex_init(&ctx->tws_msg_mutex);
	os_sem_init(&ctx->tws_msg_sem, 0, 1);
	app_manager_active_app(APP_ID_BTPLAYER);
	ret = os_sem_take(&ctx->player_run_sem, 1000);
	SYS_LOG_INF("bt_manager_init wait finished\n");
#ifdef CONFIG_BT_MANAGER
	sys_monitor_add_work(_btplayer_wakelock_work_handle);
#endif
#ifdef CONFIG_MEDIA_TEST_RESTART_PLAYER
	sys_monitor_add_work(player_restart_work_handle);
#endif

	karaoke_player_start();

	os_delayed_work_init(&ctx->volume_work, _volume_work_handler);
	SYS_LOG_INF("btplayer init finished\n");
	return ret;
}

void btplayer_deinit(void)
{
	btplayer_context_t *ctx = btplayer_get_context();

	ctx->poweroff_flag = 1;
	send_sync_msg_to_btplayer(MSG_BTPALYER_CLOSE, 1, NULL);
	send_sync_msg_to_btplayer(MSG_HOTPLUG_EVENT, BTPLAYER_CMD_USB_DRAWOUT, NULL);
	ctx->state_flag = BTPLAYER_STATUS_SHUTTING_DOWN;
	os_delayed_work_cancel(&ctx->volume_work);
	app_manager_exit_app(APP_ID_BTPLAYER);
}


char __aligned(ARCH_STACK_PTR_ALIGN) bt_player_stack_area[CONFIG_APP_STACKSIZE];

APP_DEFINE(bt_player, bt_player_stack_area, sizeof(bt_player_stack_area),
	CONFIG_APP_PRIORITY, NULL, NULL, NULL, _btplayer_main_loop);

