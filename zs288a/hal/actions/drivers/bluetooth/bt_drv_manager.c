#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/byteorder.h>

#include <drivers/bluetooth/bt_drv.h>
#ifdef CONFIG_TEMPCOMP
  #include <temp_comp.h>
#endif
#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
  #include <host_interface.h>
#endif
#ifdef CONFIG_ACTS_HRTIMER
  #include <drivers/hrtimer.h>
#endif

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(btdrv_manager, CONFIG_LOG_DEFAULT_LEVEL);

#if defined(CONFIG_BT_CTRL_BQB)
extern bool bt_bqb_is_in_test(void);
extern bool bt_bqb_is_test_cpu1(void);
extern int bt_bqb_vs_set_apll_temp_comp(uint8_t enable);
extern int bt_bqb_vs_do_apll_temp_comp(void);
#endif

#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
extern int bt_stack_vs_read_bb_reg(uint32_t addr, uint8_t size);
#endif

#ifdef CONFIG_ACTS_HRTIMER
#define CFG_BTC_MONITOR 1
#endif

#ifdef CFG_BTC_MONITOR
/* For current saft modify, use one independent thread, is better merge in log thread */
#define CONFIG_BT_MONITOR_PRIO (1)
#define CONFIG_BT_MONITOR_STACK_SIZE (800)
#define BT_MONTIR_HRTIMER_TIME		(1000*1000*300)		/* 300s */

uint32_t bt_runing_cnt = 0;
static bool bt_monitor_exit = false;
static struct hrtimer bt_monitor_hrtimer;
static K_SEM_DEFINE(bt_monnitor_sem, 0, 1);
static struct k_thread bt_monitor_thread_data;
static K_THREAD_STACK_DEFINE(bt_monitor_thread_stack, CONFIG_BT_MONITOR_STACK_SIZE);

static void bt_monitor_thread(void *p1, void *p2, void *p3);
static void bt_monitor_hrtimer_callback(struct hrtimer *timer, void *expiry_fn_arg);
#endif /*endif CFG_BTC_MONITOR*/

#define BT_HCI_OP_VS_WRITE_BB_REG				0xfc8a
#define BT_HCI_OP_VS_READ_BB_REG				0xfc8b
#define BT_HCI_OP_VS_WRITE_RF_REG				0xfc8c
#define BT_HCI_OP_VS_READ_RF_REG				0xfc8d
#define BT_HCI_OP_VS_SET_APLL_TEMP_COMP			0xfc30
#define BT_HCI_OP_VS_DO_APLL_TEMP_COMP			0xfc31

int btdrv_vs_write_bb_reg(uint32_t addr, uint32_t val)
{
	uint8_t tx_data[16];

    tx_data[0] = (uint8_t)BT_HCI_OP_VS_WRITE_BB_REG;
    tx_data[1] = (uint8_t)(BT_HCI_OP_VS_WRITE_BB_REG >> 8);
    tx_data[2] = 0x08;
    sys_put_le32(addr, &tx_data[3]);
    sys_put_le32(val, &tx_data[7]);

    return btdrv_send(HCI_CMD, tx_data, 11);
}

int btdrv_vs_read_bb_reg(uint32_t addr, uint8_t size)
{
	uint8_t tx_data[16];

    tx_data[0] = (uint8_t)BT_HCI_OP_VS_READ_BB_REG;
    tx_data[1] = (uint8_t)(BT_HCI_OP_VS_READ_BB_REG >> 8);
    tx_data[2] = 0x05;
    sys_put_le32(addr, &tx_data[3]);
    tx_data[7] = size;

    return btdrv_send(HCI_CMD, tx_data, 8);
}

int btdrv_vs_write_rf_reg(uint16_t addr, uint16_t val)
{
	uint8_t tx_data[16];

    tx_data[0] = (uint8_t)BT_HCI_OP_VS_WRITE_RF_REG;
    tx_data[1] = (uint8_t)(BT_HCI_OP_VS_WRITE_RF_REG >> 8);
    tx_data[2] = 0x04;
    sys_put_le16(addr, &tx_data[3]);
    sys_put_le16(val, &tx_data[5]);

    return btdrv_send(HCI_CMD, tx_data, 7);
}

int btdrv_vs_read_rf_reg(uint16_t addr, uint8_t size)
{
	uint8_t tx_data[16];

    tx_data[0] = (uint8_t)BT_HCI_OP_VS_READ_RF_REG;
    tx_data[1] = (uint8_t)(BT_HCI_OP_VS_READ_RF_REG >> 8);
    tx_data[2] = 0x03;
    sys_put_le16(addr, &tx_data[3]);
    tx_data[5] = size;

    return btdrv_send(HCI_CMD, tx_data, 6);
}

int btdrv_vs_set_apll_temp_comp(uint8_t enable)
{
	uint8_t tx_data[4];
	tx_data[0] = (uint8_t)BT_HCI_OP_VS_SET_APLL_TEMP_COMP;
	tx_data[1] = (uint8_t)(BT_HCI_OP_VS_SET_APLL_TEMP_COMP >> 8);
	tx_data[2] = 0x01;
	tx_data[3] = enable;

	return btdrv_send(HCI_CMD, tx_data, 4);
}

int btdrv_vs_do_apll_temp_comp(void)
{
	uint8_t tx_data[3];
	tx_data[0] = (uint8_t)BT_HCI_OP_VS_DO_APLL_TEMP_COMP;
	tx_data[1] = (uint8_t)(BT_HCI_OP_VS_DO_APLL_TEMP_COMP >> 8);
	tx_data[2] = 0x0;

	return btdrv_send(HCI_CMD, tx_data, 3);
}

void temp_notify_cb(int api_temp)
{
	static int bt_temp_comp_stage = 0;
	static int bt_comp_last_temp = 0;

	if (bt_temp_comp_stage == 0)
		bt_temp_comp_stage = 1;

	if (bt_temp_comp_stage == 1)
	{
		LOG_INF("api_temp: %d.%d", api_temp / 10, api_temp % 10);

		bt_temp_comp_stage = 2;
		bt_comp_last_temp  = api_temp;
	}
	else if (abs(api_temp - bt_comp_last_temp) >= 150)
	{
		LOG_INF("api_temp: %d.%d\n",  api_temp / 10, api_temp % 10);
		bt_comp_last_temp = api_temp;
		#if defined(CONFIG_BT_CTRL_BQB)
			if (bt_bqb_is_in_test() || bt_bqb_is_test_cpu1())
			{
				bt_bqb_vs_set_apll_temp_comp(true);
				bt_bqb_vs_do_apll_temp_comp();
				return;
			}
		#endif

		#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
			hostif_bt_vs_set_apll_temp_comp(true);
			hostif_bt_vs_do_apll_temp_comp();
		#else
			btdrv_vs_set_apll_temp_comp(true);
			btdrv_vs_do_apll_temp_comp();
		#endif
	}

	return;
}

#ifdef CFG_BTC_MONITOR
/* Just need trigger hci read, read timeout will trigger restart.  */
static void bt_monitor_check_runing(void)
{
#ifdef CONFIG_BT_CTRL_BQB
	if (bt_bqb_is_in_test() || bt_bqb_is_test_cpu1()) {
		return;
	}
#endif
	LOG_INF("bt monitor check in");

#ifdef CONFIG_SOC_SERIES_FALCON
	#define CHECK_READ_REG_ADDR 	0xC0176700
#else
	#define CHECK_READ_REG_ADDR 	0xc0176100
#endif

	int prio = 0;

	prio = k_thread_priority_get(k_current_get());

	if (prio >= 0) {
		k_thread_priority_set(k_current_get(), -1);
	}
	
#if defined(CONFIG_BT_HCI) || defined(CONFIG_BT_HCI_ACTS)
	bt_stack_vs_read_bb_reg(CHECK_READ_REG_ADDR, 1);
#else
	btdrv_vs_read_bb_reg(CHECK_READ_REG_ADDR, 1);
#endif

	if (prio >= 0) {
		k_thread_priority_set(k_current_get(), prio);
	}

	LOG_INF("bt monitor check out");

}

static void bt_monitor_thread(void *p1, void *p2, void *p3)
{
	static uint32_t pre_bt_runing_cnt = 0;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	LOG_INF("bt monitor thread started");
	bt_monitor_exit = false;
	while (1) {
		k_sem_take(&bt_monnitor_sem, K_FOREVER);

		if (bt_monitor_exit) {
			LOG_INF("bt monitor thread exit");
			bt_monitor_exit = false;
			return;
		}

		if (pre_bt_runing_cnt != bt_runing_cnt) {
			/* Bt core still runing, continue */
			pre_bt_runing_cnt = bt_runing_cnt;
			continue;
		}

		bt_monitor_check_runing();
		pre_bt_runing_cnt = bt_runing_cnt;
	}
	
}

static void bt_monitor_hrtimer_callback(struct hrtimer *timer, void *expiry_fn_arg)
{
	k_sem_give(&bt_monnitor_sem);
}
#endif

void bt_drv_manager_start(void)
{
#ifdef CONFIG_TEMPCOMP
	#ifdef CONFIG_SOC_SERIES_EAGLE
	soc_tempcomp_register_notify(temp_notify_cb, TYPE_CALIB_RF); /* 使能RF校准 */
	#endif
#endif

#ifdef CFG_BTC_MONITOR
	k_thread_create(&bt_monitor_thread_data, bt_monitor_thread_stack,
			K_THREAD_STACK_SIZEOF(bt_monitor_thread_stack),
			bt_monitor_thread, NULL, NULL, NULL,
			CONFIG_BT_MONITOR_PRIO, 0, K_NO_WAIT);
	k_thread_name_set(&bt_monitor_thread_data, "BT MONITOR");

	hrtimer_init(&bt_monitor_hrtimer, bt_monitor_hrtimer_callback, NULL);
	hrtimer_start(&bt_monitor_hrtimer, BT_MONTIR_HRTIMER_TIME, BT_MONTIR_HRTIMER_TIME);
#endif

}

void bt_drv_manager_stop(void)
{
#ifdef CONFIG_TEMPCOMP
	#ifdef CONFIG_SOC_SERIES_EAGLE
	soc_tempcomp_unregister_notify(temp_notify_cb, TYPE_CALIB_RF);
	#endif
#endif

#ifdef CFG_BTC_MONITOR
	hrtimer_stop(&bt_monitor_hrtimer);
	bt_monitor_exit = true;
	k_sem_give(&bt_monnitor_sem);
#endif
	LOG_INF("bt_drv_manager_stop exit");
}
