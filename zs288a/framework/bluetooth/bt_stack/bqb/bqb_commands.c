/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Shell commands for bqb test.
 */

#include <bt_osal/shell.h>

#include "bqb_utils.h"
#include "bqb_gap.h"

#include "bqb_gap_le.h"
#include "bqb_l2cap.h"
#include "bqb_rfcomm.h"
#include "bqb_sdp.h"
#include "bqb_spp.h"
#include "bqb_smp.h"
#include "bqb_did.h"
#include "bqb_pbapc.h"
#include "bqb_gatt.h"
#include "bqb_hfp_ag.h"
#include "bqb_hfp_hf.h"
#include "bqb_a2dp.h"


SHELL_STATIC_SUBCMD_SET_CREATE(bqb_test_commands,

    SHELL_CMD(gap,    NULL, "Format:bqb gap <action> [params]",     bqb_gap_test_command_handler),
    SHELL_CMD(l2cap,  NULL, "Format:bqb l2cap <action> [params]",   bqb_l2cap_test_command_handler),
    SHELL_CMD(sdp,    NULL, "Format:bqb sdp <action> [params]",     bqb_sdp_test_command_handler),
    SHELL_CMD(rfcomm, NULL, "Format:bqb rfcomm <action> [params]",  bqb_rfcomm_test_command_handler),
    SHELL_CMD(spp,    NULL, "Format:bqb spp <action> [params]",     bqb_spp_test_command_handler),
    SHELL_CMD(did,    NULL, "Format:bqb did <action> [params]",     bqb_did_test_command_handler),
#ifdef CONFIG_BT_PBAP_CLIENT
    SHELL_CMD(pbapc,  NULL, "Format:bqb pbapc <action> [params]",   bqb_pbapc_test_command_handler),
#endif
    SHELL_CMD(gaple,  NULL, "Format:bqb gap_le <action> [params]",  bqb_gap_le_test_command_handler),
    SHELL_CMD(smp,    NULL, "Format:bqb smp <action> [params]",     bqb_smp_test_command_handler),
    SHELL_CMD(gatt,   NULL, "Format:bqb gatt <action> [params]",    bqb_gatt_test_command_handler),
#ifdef CONFIG_BT_HFP_AG
    SHELL_CMD(hfp_ag, NULL, "Format:bqb hfp_ag <action> [params]",  bqb_hfp_ag_test_command_handler),
#endif
    SHELL_CMD(hfp_hf, NULL, "Format:bqb hfp_hf <action> [params]",  bqb_hfp_hf_test_command_handler),
    SHELL_CMD(a2dp,   NULL, "Format:bqb a2dp <action> [params]",    bqb_a2dp_test_command_handler),
    SHELL_CMD(utl,    NULL, "Format:bqb utl <action> [params]" ,    bqb_utils_command_handler),
    SHELL_SUBCMD_SET_END,
);

static int cmd_bt_stack_bqb(const struct shell *shell, size_t argc, char **argv)
{
	if (argc == 1) {
		shell_help(shell);
		return SHELL_CMD_HELP_PRINTED;
	}

	shell_error(shell, "%s unknown parameter: %s", argv[0], argv[1]);

	return -EINVAL;
}


SHELL_CMD_REGISTER(bqb, &bqb_test_commands, "bt stack bqb test shell command", cmd_bt_stack_bqb);

