/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "auracast_bms.h"
#include "broadcast.h"
#include "live.h"

static auracast_bms_t *p_auracast_bms = NULL;

#define DEFAULT_CONTEXTS	(BT_AUDIO_CONTEXT_UNSPECIFIED | \
				BT_AUDIO_CONTEXT_MEDIA)

static struct bt_broadcast_qos source_qos = {
	.packing = BROADCAST_PACKING,
	.framing = BT_AUDIO_UNFRAMED,
	.phy = BT_AUDIO_PHY_2M,
	.rtn = 2,
	.max_sdu = BROADCAST_SDU,
	/* max_transport_latency, unit: ms */
	.latency = BROADCAST_LAT,
	/* sdu_interval, unit: us */
	.interval = BROADCAST_SDU_INTERVAL,
	/* presentation_delay, unit: us */
	.delay = BCST_QOS_DELAY,
	/* processing_time, unit: us */
	.processing = 7000,
};


auracast_bms_t* auracast_bms_get_info(void)
{
	return p_auracast_bms;
}

int auracast_bms_source_inited(void)
{
	return p_auracast_bms == NULL ? 0 : 1;
}

static int auracast_bms_source_para_init(void *p_create_param, void *p_big_param, void *p_subgroup_2)
{
	struct bt_manager_bms_create_param *param = (struct bt_manager_bms_create_param *)p_create_param;
	struct bt_broadcast_source_big_param *big_param = (struct bt_broadcast_source_big_param *)p_big_param;
	struct bt_broadcast_subgroup_2 *subgroup = (struct bt_broadcast_subgroup_2 *)p_subgroup_2;

	if (!p_auracast_bms) {
		SYS_LOG_ERR("p_auracast_bms");
		return -1;
	}

	p_auracast_bms->qos = &source_qos;	
#if (BROADCAST_NUM_BIS == 2)
	subgroup->num_bis = 2;
#else
	subgroup->num_bis = 1;
#endif
	subgroup->format = BT_AUDIO_CODEC_LC3;
	subgroup->frame_duration = BROADCAST_DURATION;
	subgroup->blocks = 1;
	subgroup->sample_rate = 48;
	subgroup->octets = BROADCAST_OCTETS;
#if (BROADCAST_NUM_BIS != 2)
#if (BROADCAST_CH == 2)
	subgroup->locations = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;
#else
	subgroup->locations = BT_AUDIO_LOCATIONS_FL;
#endif
#endif
	subgroup->language = BT_LANGUAGE_UNKNOWN;
	subgroup->contexts = DEFAULT_CONTEXTS;

#if (BROADCAST_NUM_BIS == 2)
	subgroup->bis[0].locations = BT_AUDIO_LOCATIONS_FL;
	subgroup->bis[1].locations = BT_AUDIO_LOCATIONS_FR;
#endif

	big_param->iso_interval = BROADCAST_ISO_INTERVAL;
	big_param->max_pdu = BROADCAST_PDU;
	big_param->nse = BROADCAST_NSE;
	big_param->bn = BROADCAST_BN;
	big_param->irc = BROADCAST_IRC;
	big_param->pto = BROADCAST_PTO;


#if ENABLE_ENCRYPTION
	param->encryption = true;
	param->broadcast_code[0] = 0x55;
	param->broadcast_code[1] = 0xaa;
	memcpy(p_auracast_bms->broadcast_code, param->broadcast_code, 16);
#endif

	param->broadcast_id = broadcast_get_broadcast_id();
	if (param->broadcast_id == INVALID_BROADCAST_ID) {
		SYS_LOG_ERR("get broadcast failed\n");
		return -EINVAL;
	}
	param->local_name = broadcast_get_local_name();
	param->broadcast_name = broadcast_get_broadcast_name();
	param->qos = p_auracast_bms->qos;
	param->num_subgroups = 1;
	param->subgroup = subgroup;
	param->big_param = big_param;
	param->periodic_adv_interval = BROADCAST_PA_INTERVAL;

	return 0;
}

static void auracast_bms_create_handler(struct thread_timer *ttimer, void *expiry_fn_arg)
{
	struct bt_manager_bms_create_param param = { 0 };
	struct bt_broadcast_source_big_param big_param;
	struct bt_broadcast_subgroup_2 subgroup = { 0 };
	int ret;

	ret = auracast_bms_source_para_init(&param, &big_param, &subgroup);
	if (ret) {
		SYS_LOG_ERR("auracast_bms_source_para_init failed.");
	}

	ret = bt_manager_bms_create(&param);
	if (ret < 0) {
		SYS_LOG_ERR("failed.");
		thread_timer_start(&p_auracast_bms->delay_start_bms_timer, 200, 0);
	}

	p_auracast_bms->broadcast_retransmit_number = BROADCAST_TRANSMIT_NUMBER;
	SYS_LOG_INF("auracast_bms_source_init OK.");
	live_enter_tws_mode();
}

int auracast_bms_source_init(void)
{
	struct bt_manager_bms_create_param param = { 0 };
	struct bt_broadcast_source_big_param big_param;
	struct bt_broadcast_subgroup_2 subgroup = { 0 };
	int ret;

	if (p_auracast_bms) {
		return 0;
	}

	p_auracast_bms = app_mem_malloc(sizeof(auracast_bms_t));
	if (!p_auracast_bms) {
		SYS_LOG_ERR("malloc failed!\n");
		return -ENOMEM;
	}

	memset(p_auracast_bms, 0, sizeof(auracast_bms_t));
	thread_timer_init(&p_auracast_bms->delay_start_bms_timer, auracast_bms_create_handler, NULL);

	ret = auracast_bms_source_para_init(&param, &big_param, &subgroup);
	if (ret) {
		SYS_LOG_ERR("auracast_bms_source_para_init failed");
		return ret;
	}

	ret = bt_manager_bms_create(&param);
	if (ret < 0) {
		SYS_LOG_ERR("failed");
		thread_timer_start(&p_auracast_bms->delay_start_bms_timer, 200, 0);
		return ret;
	}

	p_auracast_bms->broadcast_retransmit_number = BROADCAST_TRANSMIT_NUMBER;

	SYS_LOG_INF("auracast_bms_source_init OK");
	live_enter_tws_mode();
	return 0;
}

int auracast_bms_source_exit(void)
{
	if (!p_auracast_bms) {
		return -1;
	}

#if AURACAST_ENABLE_PADV
	padv_tx_deinit();
#endif
		
	auracast_bms_stop_capture();
	auracast_bms_exit_capture();
		
	bt_manager_bms_disable(p_auracast_bms->broad_chan[0].handle);
	bt_manager_bms_release(p_auracast_bms->broad_chan[0].handle);

	if (thread_timer_is_running(&p_auracast_bms->delay_start_bms_timer))
		thread_timer_stop(&p_auracast_bms->delay_start_bms_timer);

	app_mem_free(p_auracast_bms);
	p_auracast_bms = NULL;
	SYS_LOG_INF("auracast_bms_source_exit OK");

	live_exit_tws_mode();
	return 0;
}


void auracast_bms_dump_app_data(void)
{
	print_buffer_lazy("auracast_bms", (void *)p_auracast_bms, sizeof(auracast_bms_t));
}

