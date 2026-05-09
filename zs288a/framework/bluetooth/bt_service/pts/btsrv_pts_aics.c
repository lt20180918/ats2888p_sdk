
#include "bt_bytes.h"

#include "btsrv_pts_conn_le.h"
#include "btsrv_pts_aics.h"

#include "btsrv_inner.h"

extern void btsrv_mics_aics_set_mute_state(uint8_t aics_index, uint8_t mute_state);
extern void btsrv_mics_aics_set_gain_mode(uint8_t aics_index, uint8_t gain_mode);
int btsrv_mics_aics_state_notify(uint8_t aics_index, struct bt_conn *conn);

static int pts_aics_set_mute_state(size_t argc, char *argv[])
{
	/* unmute--0, mute--1, disable--2 */
	uint8_t mute_state = 0;

	if (argc > 1) {
		mute_state = strtoul(argv[1], NULL, 0);
	}

	btsrv_mics_aics_set_mute_state(0, mute_state);
	return 0;
}

static int pts_aics_set_gain_mode(size_t argc, char *argv[])
{
	/* manual only--0, auto only--1, manual--2, auto--3 */
	uint8_t gain_mode = 2;
	void *conn = btsrv_pts_conn_le_get_conn();

	if (argc > 1) {
		gain_mode = strtoul(argv[1], NULL, 0);
	}

	btsrv_mics_aics_set_gain_mode(0, gain_mode);
	if (conn) {
		btsrv_mics_aics_state_notify(0, conn);
	}
	return 0;
}


static btsrv_pts_subcmd_t s_btsrv_pts_aics_cmds[] = {
	{"mute_state", pts_aics_set_mute_state},
	{"gain_mode", pts_aics_set_gain_mode}
};

int btsrv_pts_aics_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Invalid cmd\n");
		return -1;
	}
	char *cmd = argv[1];

	int num = sizeof(s_btsrv_pts_aics_cmds)/sizeof(s_btsrv_pts_aics_cmds[0]);
	uint32_t idx = 0;

	for (idx = 0; idx < num; idx++) {
		if (s_btsrv_pts_aics_cmds[idx].name && s_btsrv_pts_aics_cmds[idx].handler
			&& (!strcmp(cmd, s_btsrv_pts_aics_cmds[idx].name))) {
			s_btsrv_pts_aics_cmds[idx].handler(argc -1, &argv[1]);
			BT_LOG_INF("cmd:%s, num:%d,idx:%d\n", cmd, num, idx);
			break;
		}
	}

	return 0;
}



