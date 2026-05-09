#include "bt_os.h"

#include "btsrv_pts_conn_le.h"
#include "btsrv_pts_ascs.h"
#include "btsrv_inner.h"

#define NUM_ASCS_CHAN    4

struct pts_audio_chan {
	struct bt_audio_chan chan;
	uint8_t used : 1;
	uint8_t is_sink : 1;
};

typedef struct {
	struct bt_conn *conn;
	struct btsrv_pts_conn_cb conn_cbs;
	struct pts_audio_chan chan[NUM_ASCS_CHAN];
	struct bt_audio_preferred_qos qos;
	uint8_t enabled : 1;

} btsrv_pts_ascs_t;

static btsrv_pts_ascs_t s_pts_ascs_ctx = {0};

static struct pts_audio_chan *pts_ascs_new_chan(void)
{
	uint8_t idx;
	for (idx = 0; idx < NUM_ASCS_CHAN; idx++) {
		if (!s_pts_ascs_ctx.chan[idx].used) {
			s_pts_ascs_ctx.chan[idx].used = 1;
			return &s_pts_ascs_ctx.chan[idx];
		}
	}

	return NULL;
}

static struct pts_audio_chan *pts_ascs_get_chan_by_id(uint8_t ase_id)
{
	uint8_t idx;
	for (idx = 0; idx < NUM_ASCS_CHAN; idx++) {
		if (ase_id == s_pts_ascs_ctx.chan[idx].chan.id) {
			return &s_pts_ascs_ctx.chan[idx];
		}
	}

	return NULL;
}

static int pts_le_audio_qos_init(void)
{
	s_pts_ascs_ctx.qos.framing = BT_AUDIO_UNFRAMED_SUPPORTED;
	s_pts_ascs_ctx.qos.phy = BT_AUDIO_PHY_2M;
	s_pts_ascs_ctx.qos.rtn = 3;
	s_pts_ascs_ctx.qos.latency = 10;

	s_pts_ascs_ctx.qos.delay_min = 10000;
	s_pts_ascs_ctx.qos.delay_max = 40000;	/* 40ms at most */
	s_pts_ascs_ctx.qos.preferred_delay_min = 10000;
	s_pts_ascs_ctx.qos.preferred_delay_max = 40000;	/* 40ms at most */

	return 0;
}

int btsrv_pts_ascs_config_codec(void *data, int size)
{
	struct bt_audio_codec *codec = (struct bt_audio_codec *)data;
	struct pts_audio_chan *chan = pts_ascs_new_chan();
	if (!chan) {
		BT_LOG_ERR("no chan\n");
		return -1;
	}

	chan->chan.id = codec->id;
	chan->chan.handle = codec->handle;
	if (codec->dir == BT_AUDIO_DIR_SINK) {
		chan->is_sink = 1;
	}

	s_pts_ascs_ctx.qos.handle = codec->handle;
	s_pts_ascs_ctx.qos.id = codec->id;

	BT_LOG_INF("codec cfg,hdl:%x,id:%d,sink:%d\n",
				chan->chan.handle, chan->chan.id, chan->is_sink);
	return btif_audio_stream_prefer_qos(&s_pts_ascs_ctx.qos);
}

static int pts_set_prefered_qos(size_t argc, char *argv[])
{
	if (argc < 2)
	{
		BT_LOG_ERR("cmd err\n");
		return -EINVAL;
	}
	uint8_t ase_id = strtoul(argv[1], NULL, 0);

	s_pts_ascs_ctx.qos.handle = bt_conn_get_handle(s_pts_ascs_ctx.conn);
	s_pts_ascs_ctx.qos.id = ase_id;

	return btif_audio_stream_prefer_qos(&s_pts_ascs_ctx.qos);
}

int btsrv_pts_ascs_enable(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct pts_audio_chan *chan = pts_ascs_get_chan_by_id(rep->id);

	if (!chan) {
		BT_LOG_ERR("no chan\n");
		return -1;
	}

	if (chan->is_sink) {
		struct bt_audio_chan *chans[1] = {&chan->chan};
		return btif_audio_sink_stream_start(chans, 1);
	}

	return 0;
}

int btsrv_pts_ascs_released(void *data, int size)
{
	struct bt_audio_report *rep = (struct bt_audio_report *)data;
	struct pts_audio_chan *chan = pts_ascs_get_chan_by_id(rep->id);

	if (!chan) {
		BT_LOG_ERR("no chan\n");
		return -1;
	}

	btif_audio_stream_released(&chan->chan);
	return 0;
}


static int pts_ascs_disable_ase(size_t argc, char *argv[])
{
	uint8_t chan_num = 0;
	uint8_t idx = 0;
	struct bt_audio_chan *chans[NUM_ASCS_CHAN] = {0};
	for (idx = 0; idx < NUM_ASCS_CHAN; idx++) {
		if (s_pts_ascs_ctx.chan[idx].used) {
			chans[chan_num] = &s_pts_ascs_ctx.chan[idx].chan;
			BT_LOG_INF("hdl:%x,id:%d\n", chans[chan_num]->handle, chans[chan_num]->id);
			chan_num++;
		}
	}

	return btif_audio_stream_disble(chans, chan_num);
}

static int pts_ascs_release_ase(size_t argc, char *argv[])
{
	uint8_t chan_num = 0;
	uint8_t idx = 0;
	struct bt_audio_chan *chans[NUM_ASCS_CHAN] = {0};
	for (idx = 0; idx < NUM_ASCS_CHAN; idx++) {
		if (s_pts_ascs_ctx.chan[idx].used) {
			chans[chan_num] = &s_pts_ascs_ctx.chan[idx].chan;
			BT_LOG_INF("hdl:%x,id:%d\n", chans[chan_num]->handle, chans[chan_num]->id);
			chan_num++;
		}
	}

	return btif_audio_stream_release(chans, chan_num);
}

static void pts_ascs_connected(void *conn, uint8_t err)
{
	s_pts_ascs_ctx.conn = conn;
}

static void pts_ascs_disconnected(void *conn, uint8_t reason)
{
	s_pts_ascs_ctx.conn = NULL;
	bt_mem_set(s_pts_ascs_ctx.chan, 0, sizeof(s_pts_ascs_ctx.chan));
}


static int pts_ascs_start(size_t argc, char *argv[])
{
	pts_le_audio_qos_init();
	s_pts_ascs_ctx.conn_cbs.connected = pts_ascs_connected;
	s_pts_ascs_ctx.conn_cbs.disconnected = pts_ascs_disconnected;
	btsrv_pts_conn_le_register_report(&s_pts_ascs_ctx.conn_cbs);
	s_pts_ascs_ctx.enabled = 1;
	return 0;
}

static int pts_ascs_stop(size_t argc, char *argv[])
{
	btsrv_pts_conn_le_unregister_report(&s_pts_ascs_ctx.conn_cbs);
	bt_mem_set(&s_pts_ascs_ctx, 0, sizeof(s_pts_ascs_ctx));
	return 0;
}

void btsrv_pts_ascs_callback(btsrv_audio_event_e event, void *data, int size)
{
	if (!s_pts_ascs_ctx.enabled) {
		return;
	}
	BT_LOG_INF("%d", event);

	switch (event) {
	case BTSRV_CIS_CONNECTED:
		break;
	case BTSRV_CIS_DISCONNECTED:
		break;

	/* ASCS */
	case BTSRV_ASCS_CONFIG_CODEC:
		btsrv_pts_ascs_config_codec(data, size);
		break;
	case BTSRV_ASCS_PREFER_QOS:
		break;
	case BTSRV_ASCS_CONFIG_QOS:
		break;
	case BTSRV_ASCS_ENABLE:
		btsrv_pts_ascs_enable(data, size);
		break;
	case BTSRV_ASCS_DISABLE:
		break;
	case BTSRV_ASCS_UPDATE:
		break;
	case BTSRV_ASCS_RECV_START:
		break;
	case BTSRV_ASCS_RECV_STOP:
		break;
	case BTSRV_ASCS_RELEASE:
		btsrv_pts_ascs_released(data, size);
		break;
	case BTSRV_ASCS_ASES:
		break;

	default:
		break;
	}
}

static btsrv_pts_subcmd_t s_btsrv_pts_ascs_cmds[] = {
	{ "start", pts_ascs_start },
	{ "stop", pts_ascs_stop },
	{ "set_qos", pts_set_prefered_qos },
	{ "disable_ase", pts_ascs_disable_ase },
	{ "release_ase", pts_ascs_release_ase },
};

int btsrv_pts_ascs_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid cmd\n");
		return -1;
	}
	char *cmd = argv[1];

	int num = sizeof(s_btsrv_pts_ascs_cmds)/sizeof(s_btsrv_pts_ascs_cmds[0]);
	uint32_t idx = 0;

	for (idx = 0; idx < num; idx++) {
		if (s_btsrv_pts_ascs_cmds[idx].name && s_btsrv_pts_ascs_cmds[idx].handler
			&& (!strcmp(cmd, s_btsrv_pts_ascs_cmds[idx].name))) {
			s_btsrv_pts_ascs_cmds[idx].handler(argc -1, &argv[1]);
			BT_LOG_INF("cmd:%s, num:%d,idx:%d\n", cmd, num, idx);
			break;
		}
	}

	return 0;
}




