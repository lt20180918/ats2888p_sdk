
#include "bt_bytes.h"

#include "btsrv_pts_bap.h"
#include "btsrv_pts_conn_le.h"
#include "btsrv_pts_utils.h"
#include "btsrv_inner.h"


#define DEFAULT_CONTEXTS	(BT_AUDIO_CONTEXT_UNSPECIFIED | \
				BT_AUDIO_CONTEXT_CONVERSATIONAL | \
				BT_AUDIO_CONTEXT_MEDIA)

struct pts_broadcast_subgroup_1 {
	uint8_t num_bis;	/* BIS level */
	uint8_t format; /* BT Audio Codecs */
	uint8_t frame_duration; /* Frame_Duration */
	uint8_t blocks; /* Codec_Frame_Blocks_Per_SDU */
	uint16_t sample_rate;	/* unit: kHz */
	uint16_t octets;	/* Octets_Per_Codec_Frame */
	uint32_t locations; /* Audio Locations */
	uint32_t language;	/* Language types */
	uint16_t contexts;	/* Audio Context types */

	struct bt_broadcast_bis bis[1];
};

struct pts_broadcast_subgroup_2 {
	uint8_t num_bis;	/* BIS level */
	uint8_t format; /* BT Audio Codecs */
	uint8_t frame_duration; /* Frame_Duration */
	uint8_t blocks; /* Codec_Frame_Blocks_Per_SDU */
	uint16_t sample_rate;	/* unit: kHz */
	uint16_t octets;	/* Octets_Per_Codec_Frame */
	uint32_t locations; /* Audio Locations */
	uint32_t language;	/* Language types */
	uint16_t contexts;	/* Audio Context types */

	struct bt_broadcast_bis bis[2];
};

struct pts_bap_context_t s_ctx = {0};

static struct bt_broadcast_qos pts_source_qos = {
	.packing = BT_AUDIO_PACKING_INTERLEAVED,
	.framing = BT_AUDIO_UNFRAMED,
	.phy = BT_AUDIO_PHY_2M,
	.rtn = 2,
	.max_sdu = 100,
	/* max_transport_latency, unit: ms */
	.latency = 20,
	/* sdu_interval, unit: us */
	.interval = 10000,
	/* presentation_delay, unit: us */
	.delay = 40000,
	/* processing_time, unit: us */
	.processing = 9000,
};

static int pts_ext_rx(uint32_t handle, const uint8_t *buf, uint16_t len)
{
	BT_LOG_INF("rx pts ext,hdl: 0x%x,len:%d\n", handle, len);

	return 0;
}

static int pts_broadcast_sink_start(size_t argc, char *argv[])
{
	btif_broadcast_scan_stop();
	uint8_t local_name[33] = {0};

	if (argc < 2)
	{
		BT_LOG_INF("Used: btpts bap broadcast_sink_start xxx-xxxx(ps:PBP-E94B)\n");
		return -EINVAL;
	}

	uint32_t value = BT_AUDIO_LOCATIONS_FL | BT_AUDIO_LOCATIONS_FR;
	bt_mem_cpy(local_name, PTS_LOCAL_NAME, PTS_LOCAL_NAME_LEN);
	bt_mem_cpy(&local_name[PTS_LOCAL_NAME_LEN], argv[1], strlen(argv[1]));
	BT_LOG_INF("BS loc name:%s, len:%d\n", local_name, strlen(local_name));

	btif_broadcast_sink_sync_loacations(value);

	btif_broadcast_filter_local_name(local_name);

	btif_broadcast_sink_register_ext_rx_cb(pts_ext_rx);

	return btif_broadcast_scan_start();
}

static int pts_broadcast_sink_stop(size_t argc, char *argv[])
{
	btif_broadcast_scan_stop();
	return 0;
}

static int pts_broadcast_source_start(size_t argc, char *argv[])
{
	uint8_t local_name[33] = {0};

	struct bt_broadcast_source_create_param *param = { 0 };
	struct bt_broadcast_source_big_param big_param;
	struct bt_le_adv_param adv_param = { 0 };
	btsrv_le_pa_param_t per_adv_param = {0};

	struct bt_broadcast_qos *qos = &pts_source_qos;

	struct pts_broadcast_subgroup_2 subgroup = { 0 };

	uint16_t appearance = 0x885;	/* Audio Source + Broadcasting Device */
	int ret;
	uint8_t bis_num = 1;
	uint16_t setting_type = 1621;
	if (argc != 3)
	{
		BT_LOG_INF("Used: btpts bap broadcast_source_start x(bis_num) xxxx(cfg setting type)\n");
		return -EINVAL;
	}

	btsrv_pts_conn_le_stop_adv();
	hostif_bt_le_scan_stop();

	bis_num = strtoul(argv[1], NULL, 0);
	setting_type = strtoul(argv[2], NULL, 0);

	if (bis_num == 1) {
		subgroup.num_bis = 1;
		subgroup.locations = BT_AUDIO_LOCATIONS_FL;
	} else if (bis_num == 2) {
		subgroup.num_bis = 2;
		subgroup.bis[0].locations = BT_AUDIO_LOCATIONS_FL;
		subgroup.bis[1].locations = BT_AUDIO_LOCATIONS_FR;
	} else {
		BT_LOG_ERR("bis_num:%d\n",bis_num);
		return -EINVAL;
	}

	switch (setting_type) {
		case 811:
		case 812:
		{
			subgroup.sample_rate = 8;
			subgroup.frame_duration = BT_FRAME_DURATION_7_5MS;
			subgroup.octets = 26;
			qos->interval = 7500;
			qos->max_sdu = 26;
			qos->rtn = 2;
			qos->latency = 8;
			if (setting_type == 812) {
				qos->rtn = 4;
				qos->latency = 45;
			}
			break;
		}
		case 1611:
		case 1612:
		{
			subgroup.sample_rate = 16;
			subgroup.frame_duration = BT_FRAME_DURATION_7_5MS;
			subgroup.octets = 30;
			qos->interval = 7500;
			qos->max_sdu = 30;
			qos->rtn = 2;
			qos->latency = 8;
			if (setting_type == 1612) {
				qos->rtn = 4;
				qos->latency = 45;
			}
			break;
		}
		case 1621:
		case 1622:
		{
			subgroup.sample_rate = 16;
			subgroup.frame_duration = BT_FRAME_DURATION_10MS;
			subgroup.octets = 40;
			qos->interval = 10000;
			qos->max_sdu = 40;
			qos->rtn = 2;
			qos->latency = 10;
			if (setting_type == 1622) {
				qos->rtn = 4;
				qos->latency = 60;
			}
			break;
		}
		case 2411:
		case 2412:
		{
			subgroup.sample_rate = 24;
			subgroup.frame_duration = BT_FRAME_DURATION_7_5MS;
			subgroup.octets = 45;
			qos->interval = 7500;
			qos->max_sdu = 45;
			qos->rtn = 2;
			qos->latency = 8;
			if (setting_type == 2412) {
				qos->rtn = 4;
				qos->latency = 45;
			}
			break;
		}
		case 2421:
		case 2422:
		{
			subgroup.sample_rate = 24;
			subgroup.frame_duration = BT_FRAME_DURATION_10MS;
			subgroup.octets = 60;
			qos->interval = 10000;
			qos->max_sdu = 60;
			qos->rtn = 2;
			qos->latency = 10;
			if (setting_type == 2422) {
				qos->rtn = 4;
				qos->latency = 60;
			}
			break;
		}
		case 4811:
		case 4831:
		case 4851:
		{
			subgroup.sample_rate = 48;
			subgroup.frame_duration = BT_FRAME_DURATION_7_5MS;
			subgroup.octets = 75;
			qos->interval = 7500;
			qos->max_sdu = 75;
			qos->rtn = 4;
			qos->latency = 15;
			if (setting_type == 4831) {
				subgroup.octets = 90;
				qos->max_sdu = 90;
			} else if (setting_type == 4851) {
				subgroup.octets = 117;
				qos->max_sdu = 117;
			}
			break;
		}

		case 4821:
		case 4841:
		case 4861:
		{
			subgroup.sample_rate = 48;
			subgroup.frame_duration = BT_FRAME_DURATION_10MS;
			subgroup.octets = 100;
			qos->interval = 10000;
			qos->max_sdu = 100;
			qos->rtn = 4;
			qos->latency = 20;
			if (setting_type == 4841) {
				subgroup.octets = 120;
				qos->max_sdu = 120;
			} else if (setting_type == 4861) {
				subgroup.octets = 155;
				qos->max_sdu = 155;
			}

			break;
		}

		case 4812:
		case 4832:
		case 4852:
		{
			subgroup.sample_rate = 48;
			subgroup.frame_duration = BT_FRAME_DURATION_7_5MS;
			subgroup.octets = 75;
			qos->interval = 7500;
			qos->max_sdu = 75;
			qos->rtn = 4;
			qos->latency = 50;
			if (setting_type == 4832) {
				subgroup.octets = 90;
				qos->max_sdu = 90;
			} else if (setting_type == 4852) {
				subgroup.octets = 117;
				qos->max_sdu = 117;
			}
			break;
		}

		case 4822:
		case 4842:
		case 4862:
		{
			subgroup.sample_rate = 48;
			subgroup.frame_duration = BT_FRAME_DURATION_10MS;
			subgroup.octets = 100;
			qos->interval = 10000;
			qos->max_sdu = 100;
			qos->rtn = 4;
			qos->latency = 65;
			if (setting_type == 4842) {
				subgroup.octets = 120;
				qos->max_sdu = 120;
			} else if (setting_type == 4862) {
				subgroup.octets = 155;
				qos->max_sdu = 155;
			}

			break;
		}

		default:
			break;
	}

	qos->delay = 40000;

	subgroup.format = BT_AUDIO_CODEC_LC3;
	subgroup.blocks = 1;
	subgroup.language = BT_LANGUAGE_UNKNOWN;
	subgroup.contexts = DEFAULT_CONTEXTS;

	if (qos->interval == BT_FRAME_DURATION_7_5MS) {
		big_param.iso_interval = 6;
	} else {
		big_param.iso_interval = 8;
	}

	big_param.max_pdu = qos->max_sdu;
	big_param.nse = 4;
	big_param.bn = 1;
	big_param.irc = 4;
	big_param.pto = 0;

	/* 90ms or 100ms */
	per_adv_param.interval_min = 80;//100ms
	per_adv_param.interval_max = 80;//100ms

	/* BT_LE_EXT_ADV_NCONN */
	adv_param.id = BT_ID_PUBLIC;
	adv_param.interval_min = 256;//160ms
	adv_param.interval_max = 256;//160ms
	adv_param.options = BT_LE_ADV_OPT_EXT_ADV;
	adv_param.options |= BT_LE_ADV_OPT_USE_IDENTITY;
	adv_param.sid = BT_EXT_ADV_SID_BROADCAST;

	param = bt_mem_malloc(sizeof(*param));
	if (param == NULL) {
		BT_LOG_ERR("alloc failed\n");
		return -EINVAL;
	}

	param->broadcast_id = 0;
	bt_mem_cpy(local_name, "Broadcaster",11);
	param->local_name = local_name;
	param->broadcast_name = local_name;
	param->qos = qos;
	param->appearance = appearance;
	param->num_subgroups = 1;
	param->subgroup = (struct bt_broadcast_subgroup *)&subgroup;
	param->big_param = &big_param;
	param->pa_param = &per_adv_param;
	param->adv_param = &adv_param;

	ret = btif_broadcast_source_create(param);
	if (ret < 0) {
		BT_LOG_ERR("failed");
		goto exit;
	}
	s_ctx.bis_num = bis_num;

exit:
	bt_mem_free(param);
	return ret;
}


static int pts_broadcast_source_enable(size_t argc, char *argv[])
{
	btif_broadcast_source_enable(0);
	return 0;
}

static int pts_broadcast_source_reconfig(size_t argc, char *argv[])
{
	struct bt_broadcast_qos *qos = &pts_source_qos;

	struct pts_broadcast_subgroup_2 subgroup = { 0 };
	if (s_ctx.bis_num == 1) {
		subgroup.num_bis = 1;
		subgroup.locations = BT_AUDIO_LOCATIONS_FL;
	} else if (s_ctx.bis_num == 2) {
		subgroup.num_bis = 2;
		subgroup.bis[0].locations = BT_AUDIO_LOCATIONS_FL;
		subgroup.bis[1].locations = BT_AUDIO_LOCATIONS_FR;
	}
	subgroup.sample_rate = 48;
	subgroup.frame_duration = BT_FRAME_DURATION_10MS;
	subgroup.octets = 100;
	subgroup.format = BT_AUDIO_CODEC_LC3;
	subgroup.blocks = 1;
	subgroup.language = BT_LANGUAGE_UNKNOWN;
	subgroup.contexts = BT_AUDIO_CONTEXT_UNSPECIFIED|BT_AUDIO_CONTEXT_MEDIA;

	btif_broadcast_source_reconfig(0, qos, 1, (struct bt_broadcast_subgroup *)&subgroup);
	return 0;
}

static int pts_broadcast_source_stop(size_t argc, char *argv[])
{
	btif_broadcast_source_disable(0);
	btif_broadcast_source_release(0);

	return 0;
}

static int pts_broadcast_sync_encrypted(size_t argc, char *argv[])
{
	//uint8_t pts_broadcast_code[16] = {0x01,0x02,0x68,0x05,0x53,0xF1,0x41,0x5A,0xA2,0x65,0xBB,0xAF,0xC6,0xEA,0x03,0xB8};
	uint8_t pts_broadcast_code[16] = {0xB8,0x03,0xEA,0xC6,0xAF,0xBB,0x65,0xA2,0x5A,0x41,0xF1,0x53,0x05,0x68,0x02,0x01};
	btsrv_broadcast_sink_sync(s_ctx.broadcast_id, s_ctx.bis_indexes, pts_broadcast_code);
	return 0;
}

static btsrv_pts_subcmd_t s_btsrv_pts_bap_cmds[] = {
	{ "broadcast_sink_start", pts_broadcast_sink_start},
	{ "broadcast_sink_stop", pts_broadcast_sink_stop},
	{ "broadcast_source_start", pts_broadcast_source_start},
	{ "broadcast_source_enable", pts_broadcast_source_enable},
	{ "broadcast_source_reconfig", pts_broadcast_source_reconfig},
	{ "broadcast_source_stop", pts_broadcast_source_stop},
	{ "broadcast_source_sync_encrypted", pts_broadcast_sync_encrypted},
};

int btsrv_pts_bap_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid cmd\n");
		return -1;
	}
	char *cmd = argv[1];

	int num = sizeof(s_btsrv_pts_bap_cmds)/sizeof(s_btsrv_pts_bap_cmds[0]);
	uint32_t idx = 0;

	for (idx = 0; idx < num; idx++) {
		if (s_btsrv_pts_bap_cmds[idx].name && s_btsrv_pts_bap_cmds[idx].handler
			&& (!strcmp(cmd, s_btsrv_pts_bap_cmds[idx].name))) {
			s_btsrv_pts_bap_cmds[idx].handler(argc -1, &argv[1]);
			BT_LOG_INF("cmd:%s, num:%d,idx:%d\n", cmd, num, idx);
			break;
		}
	}

	return 0;
}


