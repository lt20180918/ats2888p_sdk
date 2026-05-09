/*
 * Copyright (c) 2016 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief bt inquiry/page scan enable manager.
 *   this is manager device discoverable/connectable.
 */
#include "btsrv_inner.h"
#include "btsrv_br_connect_internal.h"
#include "btsrv_timer.h"

#define BTSRV_SCAN_DELAY_SET		1
#define BTSRV_SCAN_DELAY_RUN		200			/* 200ms */

enum {
	INQUIRY_GIAC,
	INQUIRY_LIAC,
};

enum {
	BT_STANDARD_SCAN = 0,
	BT_INTERLACED_SCAN = 1,
};

typedef enum {
	BTSRV_BR_CONN_SCAN_IDLE = 0,
	BTSRV_BR_CONN_SCAN_WRITING,
	BTSRV_BR_CONN_SCAN_RETRYING,
} btsrv_br_conn_scan_state_t;

typedef struct {
	uint8_t curr_iac;
	uint8_t retry_counter;
	uint8_t enable_scan_status;
	uint8_t state;
	bt_gap_scan_t scan;
	bt_gap_scan_t exp_scan;
	btsrv_br_conn_scan_param_t param;

#if BTSRV_SCAN_DELAY_SET
	uint8_t scan_timer_running:1;
	bt_timer_handle_t scan_timer;
#endif
} btsrv_br_scan_context_t;

static btsrv_br_scan_context_t *p_scan;

static btsrv_br_scan_context_t s_btsrv_br_scan_ctx;

static void btsrv_set_scan_complete_event_cb(uint8_t status, uint8_t *data, uint16_t len)
{
	BT_LOG_INF("%d",status);

	if (p_scan == NULL) {
		return;
	}

	p_scan->enable_scan_status = status;
	btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ENABLE_SCAN_CMPL, NULL, 0);
}

static void btsrv_scan_set_scan_mode(uint8_t iac_mode)
{
	if (iac_mode) {
		hostif_bt_br_write_iac(((iac_mode == INQUIRY_LIAC) ? true : false));
		p_scan->curr_iac = iac_mode;
	}

	if (p_scan->exp_scan & BT_GAP_SCAN_INQUIRY) {
		hostif_bt_br_write_inquiry_scan_activity(p_scan->param.inquiry_scan_interval, p_scan->param.inquiry_scan_window);
		if (!p_scan->param.inquiry_scan_type) {
			hostif_bt_br_write_inquiry_scan_type(BT_STANDARD_SCAN);
		}
		else {
			hostif_bt_br_write_inquiry_scan_type(BT_INTERLACED_SCAN);
		}
	}
	if (p_scan->exp_scan & BT_GAP_SCAN_PAGE) {
		hostif_bt_br_write_page_scan_activity(p_scan->param.page_scan_interval, p_scan->param.page_scan_window);
		if (!p_scan->param.page_scan_type) {
			hostif_bt_br_write_page_scan_type(BT_STANDARD_SCAN);
		} else {
			hostif_bt_br_write_page_scan_type(BT_INTERLACED_SCAN);
		}
	}

	p_scan->enable_scan_status = hostif_bt_br_write_scan_enable(p_scan->exp_scan, btsrv_set_scan_complete_event_cb);
	if (p_scan->enable_scan_status) {
		BT_LOG_ERR("Failed to write_scan_enable !!!");
		btsrv_message_send(BTSRV_MSG_MODULE_CONNECT, BTSRV_MSG_ID_ENABLE_SCAN_CMPL, NULL, 0);
	}
}

static void btsrv_scan_check_state(void)
{
	uint8_t iac_mode = INQUIRY_GIAC;

#if BTSRV_SCAN_DELAY_SET
	if (bt_timer_is_exist(p_scan->scan_timer)) {
		bt_timer_stop(p_scan->scan_timer);
	}
#endif
	btsrv_scan_set_scan_mode(iac_mode);
}

#if BTSRV_SCAN_DELAY_SET
static void btsrv_scan_timer_handler(void* user_data)
{
	p_scan->scan_timer_running = 1;
	btsrv_scan_check_state();
	p_scan->scan_timer_running = 0;

#ifdef CONFIG_SUPPORT_TWS
    btsrv_tws_update_visual_pair_mode();
#endif	
    BT_LOG_DBG("Delay Set:\n");
}

static void btsrv_scan_restart_timer(void)
{
	if (bt_timer_is_exist(p_scan->scan_timer)) {
		bt_timer_stop(p_scan->scan_timer);
	}
    BT_LOG_DBG("restart:\n");
	bt_timer_start(p_scan->scan_timer, BTSRV_SCAN_DELAY_RUN, 0);
}
#endif


void btsrv_br_conn_scan_do_enable(bool immediate)
{
#if BTSRV_SCAN_DELAY_SET
	if (immediate) {
		btsrv_scan_check_state();
	} else {
		btsrv_scan_restart_timer();
		return;
	}
#else
	btsrv_scan_check_state();
#endif

#ifdef CONFIG_SUPPORT_TWS
    btsrv_tws_update_visual_pair_mode();
#endif

}

static bt_status_t btsrv_br_conn_scan_do_disable()
{
	int ret = hostif_bt_br_write_scan_enable(BT_GAP_SCAN_DISABLED, btsrv_set_scan_complete_event_cb);
	if (ret) {
		btsrv_br_conn_evt_scan_cfm_t scan_cfm;
		scan_cfm.status = ret;
		scan_cfm.enable = p_scan->scan;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM, &scan_cfm);
	}
	return ret;
}

bt_status_t btsrv_br_conn_handle_enable_cmpl_evt(void)
{
	btsrv_br_conn_evt_scan_cfm_t scan_cfm;
	scan_cfm.status = BT_STATUS_SUCCESS;

	if (p_scan == NULL) {
		return BT_STATUS_INVALID_STATE;
	}
	
	if (p_scan->enable_scan_status) {
		switch (p_scan->state)
		{
			case BTSRV_BR_CONN_SCAN_IDLE:
				break;
			case BTSRV_BR_CONN_SCAN_WRITING:
				p_scan->state = BTSRV_BR_CONN_SCAN_RETRYING;
				p_scan->retry_counter = 3;
				if (p_scan->exp_scan == BT_GAP_SCAN_DISABLED) {
					btsrv_br_conn_scan_do_disable();
				} else {
					btsrv_br_conn_scan_do_enable(true);
				}
				break;
			case BTSRV_BR_CONN_SCAN_RETRYING:
				if (p_scan->retry_counter) {
					p_scan->retry_counter--;
				} else {
					p_scan->state = BTSRV_BR_CONN_SCAN_IDLE;
					scan_cfm.enable = p_scan->scan;
					btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM, &scan_cfm);
				}
				break;
		}
	} else {
		p_scan->scan = p_scan->exp_scan;
		p_scan->state = BTSRV_BR_CONN_SCAN_IDLE;
		scan_cfm.enable = p_scan->scan;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM, &scan_cfm);
	}
	return BT_STATUS_SUCCESS;
}


int btsrv_scan_init(void)
{
	p_scan = &s_btsrv_br_scan_ctx;
	bt_mem_set(p_scan, 0, sizeof(btsrv_br_scan_context_t));

	p_scan->scan = BT_GAP_SCAN_DISABLED;
	p_scan->state = BTSRV_BR_CONN_SCAN_IDLE;

#if BTSRV_SCAN_DELAY_SET
	static btsrv_timer_param_t s_scan_timer = {.handler = btsrv_scan_timer_handler, .user_data = NULL};
	p_scan->scan_timer = btsrv_timer_create(&s_scan_timer);
#endif
	return 0;
}

void btsrv_scan_deinit(void)
{
	if (p_scan == NULL) {
		return;
	}

#if BTSRV_SCAN_DELAY_SET
	while (p_scan->scan_timer_running) {
		bt_os_thread_sleep(10);
	}

	if (bt_timer_is_exist(p_scan->scan_timer)) {
		bt_timer_stop(p_scan->scan_timer);
		  BT_LOG_INF("scan_timer stop:\n");
	}
	bt_timer_destroy(p_scan->scan_timer);
#endif

	p_scan = NULL;
}

bt_status_t btsrv_br_conn_scan_enable(bt_gap_scan_t scan, btsrv_br_conn_scan_param_t* param)
{
	if (p_scan == NULL) {
		return BT_STATUS_INVALID_STATE;
	}

	if (scan == p_scan->scan) {
		btsrv_br_conn_evt_scan_cfm_t scan_cfm;
		scan_cfm.status = BT_STATUS_INVALID_STATE;
		scan_cfm.enable = scan;
		btsrv_br_conn_notify_evt(BTSRV_BR_CONN_EVT_SCAN_ENABLE_CFM, &scan_cfm);
		return BT_STATUS_INVALID_STATE;
	}

	if (param) {
		bt_mem_cpy(&p_scan->param, param, sizeof(btsrv_br_conn_scan_param_t));
	}
	p_scan->exp_scan = scan;
	p_scan->state = BTSRV_BR_CONN_SCAN_WRITING;
	if (BT_GAP_SCAN_DISABLED == scan) {
		btsrv_br_conn_scan_do_disable();
	} else {
		btsrv_br_conn_scan_do_enable(true);
	}
	return BT_STATUS_SUCCESS;
}

void btsrv_scan_dump_info(void)
{
	if (p_scan == NULL) {
		BT_LOG_INF("p_scan not init");
		return;
	}

	bt_printf("user_discoverable %d, user_connectable %d\n", p_scan->exp_scan & BT_GAP_SCAN_INQUIRY, p_scan->exp_scan & BT_GAP_SCAN_PAGE);
	bt_printf("curr_discoverable %d, curr_connectable %d\n\n", p_scan->scan & BT_GAP_SCAN_INQUIRY, p_scan->scan & BT_GAP_SCAN_PAGE);
}
