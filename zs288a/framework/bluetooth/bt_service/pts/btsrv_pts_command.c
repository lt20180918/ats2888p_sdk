#include "btsrv_pts_common.h"
#include "btsrv_pts_a2dp.h"
#include "btsrv_pts_utils.h"
#include "btsrv_pts_conn_br.h"
#include "btsrv_pts_hfp.h"
#include "btsrv_pts_avrcp.h"
#include "btsrv_pts_spp.h"
#include "btsrv_pts_did.h"
#include "btsrv_pts_hid.h"
#include "btsrv_pts_conn_le.h"
#include "btsrv_pts_aics.h"
#include "btsrv_pts_ascs.h"
#include "btsrv_pts_bap.h"
#include "btsrv_pts_pbap.h"


SHELL_STATIC_SUBCMD_SET_CREATE(btsrv_pts_test_commands,
#ifdef CONFIG_BT_HFP_HF
    SHELL_CMD(hf,     NULL, "Format:btpts hf <action> [params]",     btsrv_pts_hfp_hf_command_handler),
#endif
	SHELL_CMD(conn,   NULL, "Format:btpts conn <action> [params]",    btsrv_pts_conn_br_command_handler),
    SHELL_CMD(utl,    NULL, "Format:btpts utl  <action> [params]",    btsrv_pts_utils_command_handler),
    SHELL_CMD(a2dp,   NULL, "Format:btpts a2dp <action> [params]",    btsrv_pts_a2dp_command_handler),
    SHELL_CMD(avrcp,   NULL, "Format:btpts avrcp <action> [params]",    btsrv_pts_avrcp_command_handler),
    SHELL_CMD(spp,    NULL, "Format:btpts spp <action> [params]",    btsrv_pts_spp_command_handler),
    SHELL_CMD(did,    NULL, "Format:btpts did <action> [params]",    btsrv_pts_did_command_handler),
#ifdef CONFIG_BT_HID
    SHELL_CMD(hid,    NULL, "Format:btpts hid <action> [params]",    btsrv_pts_hid_command_handler),
#endif
    SHELL_CMD(lea,    NULL, "Format:btpts lea <action> [params]",    btsrv_pts_conn_le_command_handler),
    SHELL_CMD(aics,    NULL, "Format:btpts aics <action> [params]",    btsrv_pts_aics_command_handler),
    SHELL_CMD(ascs,    NULL, "Format:btpts ascs <action> [params]",    btsrv_pts_ascs_command_handler),
    SHELL_CMD(bap,    NULL, "Format:btpts bap <action> [params]",    btsrv_pts_bap_command_handler),

#ifdef CONFIG_BT_PBAP_CLIENT
	SHELL_CMD(pbap,    NULL, "Format:btpts pbap <action> [params]",    btsrv_pts_pbap_command_handler),
#endif
    SHELL_SUBCMD_SET_END,
);

static int cmd_btsrv_pts(const struct shell *shell, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_help(shell);
		return SHELL_CMD_HELP_PRINTED;
	}

	shell_error(shell, "%s unknown parameter: %s", argv[0], argv[1]);

	return -EINVAL;
}


SHELL_CMD_REGISTER(btpts, &btsrv_pts_test_commands, "bt service pts test shell command", cmd_btsrv_pts);

