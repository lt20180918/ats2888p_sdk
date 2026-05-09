/*
 * Copyright (c) 2019 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief system monkey test.
 */
#include <os_common_api.h>
#include <mem_manager.h>
#include <msg_manager.h>
#include <zephyr/syscalls/random.h>
#include <stdio.h>
#include <string.h>
//#include <shell/shell.h>
#include <stdlib.h>
#include <drivers/input/input_dev.h>
#include <input_keypad.h>
#include <drivers/power_supply.h>
#include <soc.h>

#include <zephyr/kernel.h>
#if 0
#include <mbedtls/aes.h>
#include <mbedtls/sha1.h>
#include <mbedtls/sha256.h>
#include <mbedtls/entropy.h>
#include <mbedtls/ctr_drbg.h>
#endif

#include "monkey_test_private.h"

static monkey_key_map_t key_code_map[MONEKY_KEY_CODE_NUM] = {
	{MONKEY_KEY_MODE, KEY_MENU},
	{MONKEY_KEY_PAIR, KEY_PAIR},
	{MONKEY_KEY_TWS, KEY_TWS},
	{MONKEY_KEY_ACAST, KEY_ACAST},
	{MONKEY_KEY_PREV, KEY_PREVIOUSSONG},
	{MONEKY_KEY_NEXT, KEY_NEXTSONG},
	{MONKEY_KEY_PLAY, KEY_PLAY},
	{MONKEY_KEY_REC, KEY_REC},
	{MONKEY_KEY_LIVE, KEY_LIVE},
	//{KEY_ADFU},
	
};

static monkey_key_map_t key_type_map[MONEKY_KEY_TYPE_NUM] = {
	{MONKEY_KEY_SHORT_UP, KEY_TYPE_SHORT_UP},
	{MONKEY_KEY_LONG_DOWN, KEY_TYPE_LONG_DOWN},
};

extern void input_event_process(struct app_msg *msg);

static void _input_report(u16_t key_code, u32_t key_type)
{
	struct app_msg  msg = {0};
	msg.type   = MSG_INPUT_EVENT;
	msg.cmd = INPUT_EVENT_KEY;
	msg.value  = key_type | key_code;
	//send_async_msg("main", &msg);
	input_event_process(&msg);
}

static uint32_t _hardware_randomizer_gen_rand(void)
{
	//int ret = 0;
	//static uint8_t data_buf[8];
	uint32_t trng_low = 0;
	//uint32_t trng_high = 0;

	trng_low = random();
	//sys_rand_get(&trng_low, sizeof(trng_low));
#if 0
	ret = mbedtls_ctr_drbg_random(&monkey_context.ctr_drbg,
                                  data_buf,
                                  sizeof(data_buf));
	if (ret != 0) {
		SYS_LOG_INF("monkey random num generate failed\n");
	}
	else{
		trng_low = data_buf[0] | data_buf[1]<<8 | data_buf[2]<<16 | data_buf[3]<<24;
		trng_high = data_buf[4] | data_buf[5]<<8 | data_buf[6]<<16 | data_buf[7]<<24;

		printk("trng_low: %d\n", trng_low);
		printk("trng_high: %d\n", trng_high);
	}
#endif

#if 0
	se_trng_init();
	se_trng_process(&trng_low, &trng_high);
	se_trng_deinit();
#endif 

	return trng_low;
}

static void _monkey_work(struct k_work *work)
{
#ifdef MONKEY_TEST_DVFS
	monkey_context.dvfs_level_change_interval++;
	if (monkey_context.dvfs_level_change_interval > DVFS_LEVEL_CHANGE_INTERVAL) {
		monkey_context.dvfs_level_change_interval = 0;
		dvfs_unset_level(monkey_context.dvfs_level, "monkey");
		monkey_context.dvfs_level = dvfs_level_table[_hardware_randomizer_gen_rand() % sizeof(dvfs_level_table)];
		printk("monkey set dvfs level: %d\n", monkey_context.dvfs_level);
		dvfs_set_level(monkey_context.dvfs_level, "monkey");
	}
#endif

#ifdef MONKEY_TEST_KEY
	/* reduce stress of msg manager */
	if (++monkey_context.inputs[MONKEY_KEY].interval >= 2) {
		uint32_t monkey_key_code = _hardware_randomizer_gen_rand() % MONEKY_KEY_CODE_NUM;
		uint32_t monkey_key_type = _hardware_randomizer_gen_rand() % MONEKY_KEY_TYPE_NUM;

		printk("monkey_key_code: %d\n", monkey_key_code);
		printk("monkey_key_type: %d\n", monkey_key_type);

		for(int i=0; i<MONEKY_KEY_TYPE_NUM; i++){
			if(monkey_key_type == key_type_map[i].key_enum){
				monkey_key_type = key_type_map[i].key_property;
			}
		}

		for(int i=0; i<MONEKY_KEY_CODE_NUM; i++)
		{
			if(monkey_key_code == key_code_map[i].key_enum){
				monkey_key_code = key_code_map[i].key_property;
				_input_report(monkey_key_code, monkey_key_type);
			}
		}
	
		monkey_context.inputs[MONKEY_KEY].interval = 0;
		//monkey_context.inputs[MONKEY_KEY].finished = 1;
	}
#endif

	if (monkey_context.monkey_start) {
		k_work_reschedule_for_queue(&monkey_context.monkey_work_q, &monkey_context.monkey_work, Z_TIMEOUT_MS(INPUT_EVENT_INTERVAL));
		//k_work_reschedule(&monkey_context.monkey_work, Z_TIMEOUT_MS(INPUT_EVENT_INTERVAL));
	}
}

int system_monkey_test_start(void)
{
#ifdef MONKEY_TEST_DVFS
	monkey_context.dvfs_level = dvfs_get_current_level();
	//dvfs_lock();
#endif
	monkey_context.dvfs_level_change_interval = 0;
	if (!monkey_context.monkey_start) {
		k_work_reschedule_for_queue(&monkey_context.monkey_work_q,&monkey_context.monkey_work, Z_TIMEOUT_MS(INPUT_EVENT_INTERVAL));
		//k_work_reschedule(&monkey_context.monkey_work, Z_TIMEOUT_MS(INPUT_EVENT_INTERVAL));
		monkey_context.monkey_start = 1;
		os_printk("monkey start ...\n");
	} else {
		os_printk("monkey already start ...\n");
	}
	return 0;
}

int system_monkey_test_stop(void)
{
	if (monkey_context.monkey_start) {
		k_work_cancel_delayable(&monkey_context.monkey_work);
		monkey_context.monkey_start = 0;
		os_printk("monkey stop ...\n");
	} else {
		os_printk("monkey not start ...\n");
	}
#ifdef MONKEY_TEST_DVFS
	//dvfs_unlock();
#endif
	return 0;
}

static int _system_monkey_init(const struct device * dev)
{
	ARG_UNUSED(dev);
	k_work_queue_start(&monkey_context.monkey_work_q,
			monkey_work_q_stack, K_THREAD_STACK_SIZEOF(monkey_work_q_stack), 2, NULL);

	k_work_init_delayable(&monkey_context.monkey_work, _monkey_work);

	monkey_context.monkey_start = 0;

	for (int i = 0; i < NUM_MONKEY_INPUTS; i++) {
		monkey_context.inputs[i].finished = 1;
	}
	
#if 0
	/* init entropy structs and register actions entropy source */
	int ret = 0;
	const char *pers = "trng_test";
	
	mbedtls_entropy_init(&monkey_context.entropy);
	/* init ctr drbg structs */
	mbedtls_ctr_drbg_init(&monkey_context.ctr_drbg);
	ret = mbedtls_ctr_drbg_seed(&monkey_context.ctr_drbg,
                                mbedtls_entropy_func,
                                &monkey_context.entropy,
                                pers,
                                strlen(pers));
	if (ret != 0) {
		printk("Mbedtls init failed\n");
	}
#endif
	printk("monkey init finished\n");
	return 0;
}

SYS_INIT(_system_monkey_init, APPLICATION, 5);

