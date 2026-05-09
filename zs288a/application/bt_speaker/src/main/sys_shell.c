/*
 * Copyright (c) 2024 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file system shell
 */

#define SYS_LOG_NO_NEWLINE
#ifdef SYS_LOG_DOMAIN
#undef SYS_LOG_DOMAIN
#endif
#define SYS_LOG_DOMAIN "system_shell"

#include <os_common_api.h>
#include <mem_manager.h>
#include <stdio.h>
#include <string.h>
#include <zephyr/shell/shell.h>
#include <stdlib.h>
#include <limits.h>
#include <property_manager.h>
#ifdef CONFIG_MEDIA_PLAYER
#include <media_player.h>
#endif
#include <bt_manager.h>
#include <wakelock.h>
#include "main.h"
#include "media_effect.h" 
#include "audio_system.h"
#include "volume_manager.h"
#include "bt_player_private.h"

/*------------------------ shell cmd system ----------------------------*/

extern void mem_manager_dump_ext(int dump_detail, const char* match_value);

static int shell_set_wakelock_test_mode(const struct shell *shell, size_t argc, char **argv)
{
	int ret = 0;
	enum {
		STANDBY_S3_INDEX = 0,
		STANDBY_S2_INDEX = 1,
		STANDBY_S1_INDEX = 2,
		STANDBY_NORMAL_INDEX = 3,
	};
		
	wakelock_set_auto_powerdown(false);
	SYS_LOG_INF("deactivate wakelock auto powerdown\n");

	wakelock_change_remain_time(STANDBY_NORMAL_INDEX, 100);
	wakelock_change_remain_time(STANDBY_S1_INDEX, 50);
	wakelock_change_remain_time(STANDBY_S2_INDEX, 50);
	SYS_LOG_INF("wakelock NORMAL state remain time set to %d(ms)\n", 100);
	SYS_LOG_INF("wakelock S1 state remain time set to %d(ms)\n", 50);
	SYS_LOG_INF("wakelock S2 state remain time set to %d(ms)\n", 50);

	bt_manager_br_set_visual(true, true, false);
	SYS_LOG_INF("bt manager configured\n");

	return ret;
}


/* -h */
static int shell_set_wakelock_auto_powerdown(const struct shell *shell, size_t argc, char **argv)
{
	int ret = -EINVAL;
	if(2 == argc)
	{
		if(!strcmp(argv[1], "active"))
		{
			wakelock_set_auto_powerdown(true);
			printk("activate wakelock auto powerdown\n");
			ret = 0;
		}
		else if(!strcmp(argv[1], "deactive"))
		{
			wakelock_set_auto_powerdown(false);
			printk("deactivate wakelock auto powerdown\n");
			ret = 0;
		}
	}
	if(-EINVAL == ret)
		SYS_LOG_INF("invalid parameters\n");
	
	return ret;
}

/* -t */
static int shell_set_wakelock_remain_time(const struct shell *shell, size_t argc, char **argv)
{
	int ret = -EINVAL;
	enum {
		STANDBY_S3_INDEX = 0,
		STANDBY_S2_INDEX = 1,
		STANDBY_S1_INDEX = 2,
		STANDBY_NORMAL_INDEX = 3,
	};
	
	if(3 == argc)
	{
		int time = atoi(argv[2]);
	
		if(!strcmp(argv[1], "normal") && time >= 0){
			wakelock_change_remain_time(STANDBY_NORMAL_INDEX, time);
			printk("wakelock NORMAL state remain time set to %d(ms)\n", time);
			ret = 0;
		}
		else if(!strcmp(argv[1], "s1") && time >= 0){
			wakelock_change_remain_time(STANDBY_S1_INDEX, time);
			printk("wakelock S1 state remain time set to %d(ms)\n", time);
			ret = 0;
		}
		else if(!strcmp(argv[1], "s2") && time >= 0){
			wakelock_change_remain_time(STANDBY_S2_INDEX, time);
			printk("wakelock S2 state remain time set to %d(ms)\n", time);
			ret = 0;
		}
		else if(!strcmp(argv[1], "s3") && time >= 0){
			wakelock_change_remain_time(STANDBY_S3_INDEX, time);
			printk("wakelock S3 state remain time set to %d(ms)\n", time);
			printk("hit: this time is useless\n");
			ret = 0;
		}
	}
	
	if(-EINVAL == ret)
		SYS_LOG_INF("invalid parameters\n");
	
	return ret;
}

static int shell_show_wakelock_count(const struct shell *shell, size_t argc, char **argv)
{
	int ret = 0;
	static const char wakelock_state_map[][15] =
	{
		"STANDBY_NORMAL",
		"STANDBY_S1",
		"STANDBY_S2",
		"STANDBY_S3",
	};

	if(1 == argc)
		SYS_LOG_INF("cur STANDBY_NORMAL lock count: %d\n",sys_wakelock_check_lock_count(STANDBY_NORMAL));
	else if(2 == argc)
	{
		uint8_t index = atoi(argv[1]);
		if(index < 1 || index > 4)
		{
			printk("invalid state index. state range 1~4\n");
			ret = -1;
			return ret;
		}
		SYS_LOG_INF("cur %s lock count: %d\n", wakelock_state_map[index-1], sys_wakelock_check_lock_count(index));
	}
	else
	{
		printk("invalid param num\n");
		ret = -1;
	}
	return ret;
}

static int shell_set_config(const struct shell *shell, size_t argc, char **argv)
{
	int ret = 0;

	if (argc < 2) {
		SYS_LOG_INF("argc < 2\n");
		return 0;
	}

#ifdef CONFIG_PROPERTY
	if (argc < 3) {
		ret = property_set(argv[1], argv[1], 0);
	} else {
		ret = property_set(argv[1], argv[2], strlen(argv[2]));
	}
#endif
	if (ret < 0) {
		SYS_LOG_INF("%s failed %d\n", argv[1], ret);
		return -1;
	}
#ifdef CONFIG_PROPERTY
	property_flush(NULL);
#endif
	SYS_LOG_INF("%s : %s ok\n", argv[1], argv[2]);
	return 0;
}

#ifdef CONFIG_MEDIA_PLAYER
static int shell_set_effect_config(const struct shell *shell, size_t argc, char **argv)
{
	if (argc < 2) {
		printk("argc %d < 2\n",argc);
		return 0;
	}

    media_player_set_effect_bypass(atoi(argv[1]));

	SYS_LOG_INF("set_music_effect %s ok\n", argv[1]);
	return 0;
}

static int shell_set_voice_effect_config(const struct shell *shell, size_t argc, char **argv)
{
	if (argc < 2) {
		SYS_LOG_INF("argc %d < 2\n",argc);
		return 0;
	}

	media_player_set_voice_effect_bypass(atoi(argv[1]), atoi(argv[2]));

	SYS_LOG_INF("set_voice %s : %s ok\n", argv[1], argv[2]);
	return 0;
}
#endif /* CONFIG_MEDIA_PLAYER */

static int shell_dump_meminfo(const struct shell *shell, size_t argc, char **argv)
{
	if (argc == 1) {
		mem_manager_dump();
	} else if (argc == 2) {
		SYS_LOG_INF("argv[1] %s \n",argv[1]);
		mem_manager_dump_ext(atoi(argv[1]), NULL);
	} else if (argc == 3) {
		SYS_LOG_INF("argv[1] %s  argv[2] %s \n",argv[1], argv[2]);
		mem_manager_dump_ext(atoi(argv[1]), argv[2]);
	}

	return 0;
}


extern void usbd_audio_pro_private_cmd(uint8_t cmd_type, int *cmd_len, uint8_t *cmd_data);

static int shell_tool_test(const struct shell *shell, size_t argc, char **argv)
{
	int cmd_len = 4;
	uint8_t cmd[4] = {0xcb, 0x21, 0xcb, 0x22};
	uint8_t UAC_PC_TOOL_SWITCH_CMD = 1;
	usbd_audio_pro_private_cmd(UAC_PC_TOOL_SWITCH_CMD, &cmd_len, cmd);

	return 0;
}


extern int system_monkey_test_start(void);
extern int system_monkey_test_stop(void);

static void shell_monkey_test_cmd(const struct shell *shell, size_t argc, char **argv)
{
	if(2 != argc){
		printk("invalid arguments\n");
		return;
	}
#ifdef CONFIG_MONKEY_TEST
	if(!strcmp(argv[1], "--start")){
		system_monkey_test_start();
		printk("monkey test started\n");
	}
	else if(!strcmp(argv[1], "--stop")){
		system_monkey_test_stop();
		printk("monkey test stoped\n");
	}
	else{
		printk("invalid arguments\n");
	}
#endif
	return;
}

SHELL_STATIC_SUBCMD_SET_CREATE(wakelock_sub_cmd,
	SHELL_CMD(set_auto_powerdown, NULL, "set_auto_powerdown (active/deactive)", shell_set_wakelock_auto_powerdown),
	SHELL_CMD(set_remain_time, NULL, "set_remain_time (normal/s1/s2/s3), time(in ms)", shell_set_wakelock_remain_time),
	SHELL_CMD(set_test_mode, NULL, "set wakelock to test mode", shell_set_wakelock_test_mode),
	SHELL_CMD(show_ref_count, NULL, "show wakelock state lock ref count", shell_show_wakelock_count),	
	SHELL_SUBCMD_SET_END
);

SHELL_STATIC_SUBCMD_SET_CREATE(sub_system,
	SHELL_CMD(dumpmem, NULL, "dump mem info.", shell_dump_meminfo),
	SHELL_CMD(set_config, NULL, "set system config ", shell_set_config),
	SHELL_CMD(init_tool, NULL, "tool test", shell_tool_test),
#ifdef CONFIG_MEDIA_PLAYER
	SHELL_CMD(set_voice_effect, NULL, "set voice effect bypass ", shell_set_voice_effect_config),
	SHELL_CMD(set_music_effect, NULL, "set music effect bypass ", shell_set_effect_config),
#endif
	SHELL_CMD(wakelock, &wakelock_sub_cmd, "wakelock command set", NULL),
	SHELL_CMD(monkey_test, NULL, "monkey test control", shell_monkey_test_cmd),
	SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(system, &sub_system, "system commands", NULL);

/*------------------------ shell cmd app ----------------------------*/

static int shell_input_key_event(const struct shell *shell, size_t argc, char *argv[])
{
	if (argv[1] != NULL) {
		u32_t key_event;
		key_event = strtoul (argv[1], (char **) NULL, 0);
	
		struct app_msg  msg = {0};
		msg.type = MSG_KEY_INPUT;
		msg.value = key_event;
		send_async_msg("main", &msg);
	}
	return 0;
}

#ifdef CONFIG_BT_MANAGER
static int shell_dump_bt_info(const struct shell *shell, size_t argc, char *argv[])
{
	bt_manager_dump_info();
	return 0;
}


static int shell_bt_clear_paired_list(const struct shell *shell, size_t argc, char *argv[])
{
	bt_manager_br_clear_paired_list();
	return 0;
}


static int shell_bt_enter_pair_mode(const struct shell *shell, size_t argc, char *argv[])
{
	bt_manager_br_enter_pair_mode();
	return 0;
}


static int shell_br_set_connectable_and_discoverable(const struct shell *shell, size_t argc, char *argv[])
{
	int ret = -EINVAL;
	if(2 == argc)
	{
		if(!strcmp(argv[1], "on"))
		{
			bt_manager_br_set_visual(true, true, true);
			printk("br discoverable and connectable enable\n");
			ret = 0;
		}
		else if(!strcmp(argv[1], "off"))
		{
			bt_manager_br_set_visual(true, false, false);
			printk("br discoverable and  connectable disable\n");
			ret = 0;
		}
	}
	if(-EINVAL == ret)
		SYS_LOG_INF("invalid parameters\n");
	
	return ret;
}

static int shell_ble_enable_adv(const struct shell *shell, size_t argc, char *argv[])
{
	int ret = -EINVAL;
	if(2 == argc)
	{
		bt_manager_ble_init();

		if(!strcmp(argv[1], "on"))
		{
			bt_manager_ble_set_adv_enable(1);
			printk("ble adv enable\n");
			ret = 0;
		}
		else if(!strcmp(argv[1], "off"))
		{
			bt_manager_ble_set_adv_enable(0);
			printk("ble adv disable\n");
			ret = 0;
		}
	}
	if(-EINVAL == ret)
		SYS_LOG_INF("invalid parameters\n");
	
	return ret;
}
#endif

#include <bt_player.h>

static int shell_auracast(const struct shell *shell, size_t argc, char *argv[])
{
	u32_t test = 0;

	if (argc < 2) {
		SYS_LOG_INF("argc < 2\n");
		return 0;
	}

	test = strtoul (argv[1], (char **) NULL, 0);

	if (test == 0) {
		btplayer_auracast_enter(BTPLAYER_AURACAST_ROLE_NONE);
	}else if(test == 1){
		btplayer_auracast_enter(BTPLAYER_AURACAST_ROLE_BMS);
	}else if(test == 2){
		btplayer_auracast_enter(BTPLAYER_AURACAST_ROLE_BMR);
	}else if(test == 3){
		btplayer_auracast_exit();
	}else if(test == 4){
		btplayer_set_mode(BTPLAYER_MODE_BR_MUSIC);
	}else{
		;
	}

	return 0;
}

static int shell_bt_enter_tws_pair(const struct shell *shell, size_t argc, char *argv[])
{
	u32_t test = 0;
	u32_t role = 0;	
	const char send_data[5]={0x01,0x02,0x03,0x04,0x05};

	if (argc < 2) {
		SYS_LOG_INF("argc < 2\n");
		return 0;
	}
	
	test = strtoul (argv[1], (char **) NULL, 0);

	if (argc == 3) {
		role = strtoul (argv[2], (char **) NULL, 0);
	}

	if (test == 0){
		bt_manager_tws_pawr_start_pair(role);
	}else if(test == 1){
		bt_manager_tws_pawr_reconnect();
	}else if(test == 2){
		bt_manager_tws_pawr_role_switch(role);
	}else if(test == 3){
		bt_manager_tws_pawr_disconnect();
	}else if(test == 4){
		bt_manager_tws_pawr_stop_pair();
	}else if(test == 5){
		bt_manager_tws_pawr_send_message(0xcf, (char*)send_data, sizeof(send_data));
	}else if(test == 6){
		bt_manager_tws_pawr_clear_pair_info();
	}
		
	return 0;
}

static int shell_lcmusic_play_num(const struct shell *shell, size_t argc, char *argv[])
{
	int num = 0;

	num = strtoul (argv[1], (char **) NULL, 0);

	if (num < 0 || num > 9) {
		printk("num err:%d", num);
		return 0;
	}

	btplayer_set_play_num(num);
	return 0;
}

static int shell_mse_set_para(const struct shell *shell, size_t argc, char *argv[])
{
	int effect_type = 0;
	int para = 0;
    int cmd = 0;

	if (argc < 3) {
		SYS_LOG_INF("argc < 3\n");
		return 0;
	}
	
	effect_type = strtol (argv[1], (char **) NULL, 0);
	para = strtol (argv[2], (char **) NULL, 0);

	switch (effect_type) {
	case 0:
		cmd = BTPLAYER_CMD_MSE_REVERB_DEPTH;
		break;
    case 1:
		cmd = BTPLAYER_CMD_MSE_REVERB_DRY_GAIN;
		break;
    case 2:
		cmd = BTPLAYER_CMD_MSE_REVERB_LOWFRETIME;
		break;
    case 3:
		cmd = BTPLAYER_CMD_MSE_REVERB_MIDFRETIME;
		break;
    case 4:
		cmd = BTPLAYER_CMD_MSE_REVERB_HIGHFRETIME;
		break;
    case 5:
		cmd = BTPLAYER_CMD_MSE_MIC_DELAY;
		break;
    case 6:
		cmd = BTPLAYER_CMD_MSE_ECHO_GIAN;
		break;
    case 7:
		cmd = BTPLAYER_CMD_MSE_MIC_OUTVOL;
		break;
    case 8:
		cmd = BTPLAYER_CMD_MSE_MIC_INVOL;
		break;
    case 9:
		cmd = BTPLAYER_CMD_MSE_EFFECT_TONE;
		break;
    case 10:
		cmd = BTPLAYER_CND_MSE_ECHO_DECAY;
		break;
    default:
        break;
	}

    send_msg_to_btplayer(MSG_KARAOKE_MEDIA_EVENT, cmd, &para, sizeof(para));
	return 0;
}

static int shell_music_adt_api_test(const struct shell *shell, size_t argc, char *argv[])
{
	int offset = 0;
	int val = 0;

	offset = strtoul (argv[1], (char **) NULL, 0);
	val = strtoul (argv[2], (char **) NULL, 0);
	printk("offset %d val %d\n", offset, val);
	
	media_player_t *dump_player = media_player_get_current_dumpable_player();
	if (dump_player == NULL)
		return 0;
	//media_player_set_dsp_dae_adt_usr_param();
	media_music_set_usr_effect_test(dump_player, offset, val);
	return 0;
}

static int shell_user_eq(const struct shell *shell, size_t argc, char *argv[])
{
#if 1
    media_player_t *player;
    user_geq_para_t user_eq;
    geq_point_t eq_points_info[4];
    int type = 0;

	type = strtoul(argv[1], (char **) NULL, 0);

    player = media_player_get_current_karaoke_player();
    if(NULL == player) {
        return -1;
    }

    memset(eq_points_info, 0, sizeof(eq_points_info));
    user_eq.band_num = 4;
    user_eq.eq_points_info = eq_points_info;

    if(type) {
        for(int i=0; i<4; i++) {
            eq_points_info[i].cutoff = 1000 * i;
            eq_points_info[i].q = 70;
            eq_points_info[i].gain = 60;
            eq_points_info[i].type = 1;
        }
    }

	media_player_update_user_effect_param(player, &user_eq);
#else
    media_player_t *player;
    user_geq_para_t user_eq;
    geq_point_t eq_points_info[10];
    int type = 0;

	type = strtoul(argv[1], (char **) NULL, 0);

    player = media_player_get_current_dumpable_playback_player();
    if(NULL == player) {
        return -1;
    }

    memset(eq_points_info, 0, sizeof(eq_points_info));
    user_eq.band_num = 10;
    user_eq.eq_points_info = eq_points_info;

    if(type) {
        for(int i=0; i<10; i++) {
            eq_points_info[i].cutoff = 1000 * i;
            eq_points_info[i].q = 70;
            eq_points_info[i].gain = 60;
            eq_points_info[i].type = 1;
        }
    }

	media_player_update_user_effect_param(player, &user_eq);
#endif
    return 0;
}

static int shell_dynamic_eq(const struct shell *shell, size_t argc, char *argv[])
{
    media_player_t *player;
    user_deq_para_t deq;

    player = media_player_get_current_dumpable_playback_player();
    if(NULL == player) {
        return -1;
    }

    memset(&deq, 0, sizeof(deq));
    deq.version = 0;
    deq.band1_gain = strtoul(argv[1], (char **) NULL, 0);
    //deq.band2_gain = strtoul(argv[2], (char **) NULL, 0);
    //deq.band3_gain = strtoul(argv[3], (char **) NULL, 0);
    printk("deq: %d\n", deq.band1_gain);

	media_player_set_dynamic_eq_param(player, &deq);
    return 0;
}

static int shell_kara_fade(const struct shell *shell, size_t argc, char *argv[])
{
    media_player_t *player;
    int type = 0;
    int type2 = 0;

	type = strtoul(argv[1], (char **) NULL, 0);
    type2 = strtoul(argv[2], (char **) NULL, 0);

    player = media_player_get_current_karaoke_player();
    if(NULL == player) {
        return -1;
    }

    if(type2) {
        if(type) {
            media_player_bgmusic_fade_out(player, 60);
        } else {
            media_player_bgmusic_fade_in(player, 60);
        }
    } else {
        if(type) {
            media_player_fade_out(player, 60);
        } else {
            media_player_fade_in(player, 60);
        }
    }
    return 0;
}

static int shell_tts(const struct shell *shell, size_t argc, char *argv[])
{
    tts_event_notify(TTS_EVENT_START_PLAY_TTS, argv[1], false);
    return 0;
}

static int shell_out_mode(const struct shell *shell, size_t argc, char *argv[])
{
    media_player_t *player;
    int type = 0;

	type = strtoul(argv[1], (char **) NULL, 0);

    player = media_player_get_current_karaoke_player();
    if(NULL == player) {
        return -1;
    }

    media_player_set_effect_output_mode(player, type);
    return 0;
}

static int shell_volume(const struct shell *shell, size_t argc, char *argv[])
{
    int type = 0;
    int stream_type;
    int volume;

	type = strtoul(argv[1], (char **) NULL, 0);
    volume = strtoul(argv[2], (char **) NULL, 0);

    switch(type) {
    case 0:
        stream_type = AUDIO_STREAM_USOUND_LIVE_DOWN;
        break;
    case 1:
        stream_type = AUDIO_STREAM_USOUND_LIVE_UP;
        break;
    case 2:
        stream_type = AUDIO_STREAM_MONITOR;
        break;
    case 3:
        stream_type = AUDIO_STREAM_LINEOUT;
        break;
    default:
        stream_type = AUDIO_STREAM_SYSTEM;
        break;
    }
    system_volume_set(stream_type, volume, false);
    return 0;
}

static int shell_mixer(const struct shell *shell, size_t argc, char *argv[])
{
    media_player_t * dump_player = media_player_get_current_karaoke_player();
    mixer_param_t mix_params;
    int index;

	index = strtoul(argv[1], (char **) NULL, 0);
    mix_params.m_percent = strtoul(argv[2], (char **) NULL, 0);
    mix_params.s_percent = strtoul(argv[3], (char **) NULL, 0);
	mix_params.mixer_position = 0;

	audio_effect_policy_set_mixer_param(index, (void*)&mix_params, sizeof(mix_params));
    media_player_set_mixer_params(dump_player, index, &mix_params);
    return 0;
}

static int shell_vocal_remove(const struct shell *shell, size_t argc, char *argv[])
{
    media_player_t *dump_player = media_player_get_current_karaoke_player();
    short remove;
    short left_ratio;
    short right_ratio;
    short low_ratio;
    short high_ratio;

    if(!dump_player || (argc < 6)) {
        return -1;
    }

	remove = strtoul(argv[1], (char **) NULL, 0);
    left_ratio = strtoul(argv[2], (char **) NULL, 0);
    right_ratio = strtoul(argv[3], (char **) NULL, 0);
	low_ratio = strtoul(argv[4], (char **) NULL, 0);
    high_ratio = strtoul(argv[5], (char **) NULL, 0);
    printk("vocal_remove %d, left:%d, right:%d, low:%d, high:%d\n",
        remove, left_ratio, right_ratio, low_ratio, high_ratio);

    media_player_set_vocal_remove(dump_player, remove, left_ratio, right_ratio, low_ratio, high_ratio);
    return 0;
}

static int shell_degree(const struct shell *shell, size_t argc, char *argv[])
{
    media_player_t *player;

    player = media_player_get_current_dumpable_playback_player();
    if(NULL == player) {
        return -1;
    }

	int degree = strtoul(argv[1], (char **) NULL, 0);
    printk("degree: %d\n", degree);

    media_player_set_phase_degree_param(player, degree);
    return 0;
}


SHELL_STATIC_SUBCMD_SET_CREATE(acts_app_cmds,
	SHELL_CMD(set_config, NULL, "set system config", shell_set_config),
	SHELL_CMD(input, NULL, "input key event", shell_input_key_event),
#ifdef CONFIG_BT_MANAGER	
	SHELL_CMD(btinfo, NULL, "dump bt info", shell_dump_bt_info),
	SHELL_CMD(bt_clear_paired, NULL, "clear bt paired list", shell_bt_clear_paired_list),
	SHELL_CMD(bt_enter_pair, NULL, "bt enter pair mode", shell_bt_enter_pair_mode),
	SHELL_CMD(tws_pair, NULL, "bt enter tws pair mode (0: manual, 1: auto)", shell_bt_enter_tws_pair),

	SHELL_CMD(br, NULL, "on/off br connectable and discoverable", shell_br_set_connectable_and_discoverable),
	SHELL_CMD(ble_adv, NULL, "on/off ble adv", shell_ble_enable_adv),
#endif

	SHELL_CMD(auracast, NULL, "auracast", shell_auracast),	       

	SHELL_CMD(tws_pair, NULL, "bt enter tws pair mode (0: manual, 1: auto)", shell_bt_enter_tws_pair),

	SHELL_CMD(play_num, NULL, "play num", shell_lcmusic_play_num),
	SHELL_CMD(user_eq, NULL, "user eq", shell_user_eq),
	SHELL_CMD(deq, NULL, "deq", shell_dynamic_eq),
	SHELL_CMD(fade, NULL, "fade", shell_kara_fade),
	SHELL_CMD(tts, NULL, "tts", shell_tts),
	SHELL_CMD(outmode, NULL, "out mode", shell_out_mode),
	SHELL_CMD(vol, NULL, "volume", shell_volume),
	SHELL_CMD(mix, NULL, "mixer", shell_mixer),
	SHELL_CMD(vocal, NULL, "vocal remove", shell_vocal_remove),
	SHELL_CMD(degree, NULL, "degree", shell_degree),

	SHELL_CMD(mse, NULL, "mse para", shell_mse_set_para),

	SHELL_CMD(adt_test, NULL, "adt_test", shell_music_adt_api_test),

	SHELL_SUBCMD_SET_END
);


static int cmd_acts_app(const struct shell *shell, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_help(shell);
		return SHELL_CMD_HELP_PRINTED;
	}

	shell_error(shell, "%s unknown parameter: %s", argv[0], argv[1]);

	return -EINVAL;
}

SHELL_CMD_REGISTER(app, &acts_app_cmds, "Application shell commands", cmd_acts_app);

