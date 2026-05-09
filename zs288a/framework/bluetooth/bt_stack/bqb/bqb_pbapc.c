/*
 * Copyright (c) 2024 Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief pbapc for bqb pbapc test.
 */
#include <acts_bluetooth/host_interface.h>
#include <acts_bluetooth/pbap_client.h>
#include "bqb_utils.h"
#include "bqb_gap.h"


#define BQB_PTS_PBAP_PATH "telecom/pb.vcf"


typedef struct {
	uint8_t user_id;
	struct bt_conn* conn;
} bqb_pbap_ctx_t;

static bqb_pbap_ctx_t s_bqb_pbap_ctx;

void bqb_pbap_connect_failed(struct bt_conn *conn, uint8_t user_id)
{
	BT_LOG_INF("user_id: %d", user_id);
}

void bqb_pbap_connected(struct bt_conn *conn, uint8_t user_id)
{
	s_bqb_pbap_ctx.user_id = user_id;
	BT_LOG_INF("user_id: %d", user_id);
}

void bqb_pbap_discosnnected(struct bt_conn *conn, uint8_t user_id)
{
	s_bqb_pbap_ctx.user_id = 0;
	BT_LOG_INF("user_id: %d", user_id);
}
void bqb_pbap_recv(struct bt_conn *conn, uint8_t user_id, struct parse_vcard_result *result, uint8_t array_size)
{
	BT_LOG_INF("Name: %-30s  Tel: %s", result[0].data, result[1].data);
}

void bqb_notify_pb_size(struct bt_conn *conn, uint8_t user_id, const char* path, uint16_t size)
{
	BT_LOG_INF("user_id: %d, path: %s, size: %d", user_id, path,size);
}

static struct bt_pbap_client_user_cb pbap_cb = {
	.connect_failed = bqb_pbap_connect_failed,
	.connected = bqb_pbap_connected,
	.disconnected = bqb_pbap_discosnnected,
	.recv = bqb_pbap_recv,
	.notify_pb_size = bqb_notify_pb_size,
};

static void bqb_pbap_acl_connected(struct bt_conn *conn, uint8_t err)
{
	BT_LOG_INF("bqb_pbap_acl_connected type: %d, error: 0x%x",hostif_bt_conn_get_type(conn), err);
	if (err) {
		return;
	}
	s_bqb_pbap_ctx.conn = conn;
	s_bqb_pbap_ctx.user_id = bt_pbap_client_connect(conn, &pbap_cb);
}

static bool bqb_pbap_acl_connect_req(bt_addr_t *peer)
{
	BT_LOG_INF("req");
	return true;
}

static void bqb_pbap_acl_disconnected(struct bt_conn *conn, uint8_t reason)
{
	BT_LOG_INF("disconnected : 0x%x", reason);
	s_bqb_pbap_ctx.conn = NULL;
}


static struct bt_conn_cb s_bqb_pbap_bt_conn_cb = {
	.connect_req = bqb_pbap_acl_connect_req,
	.connected = bqb_pbap_acl_connected,
	.disconnected = bqb_pbap_acl_disconnected,
};

int bqb_pbapc_test_command_handler(const struct shell *shell, size_t argc, char *argv[])
{
    char *cmd = NULL;

    if (argc < 2) {
        return -EINVAL;
    }

    cmd = argv[1];

    if (!strcmp(cmd, "start")) {
		hostif_bt_conn_cb_register(&s_bqb_pbap_bt_conn_cb);
		bqb_gap_write_scan_enable(BQB_GAP_BOTH_INQUIRY_PAGE_SCAN);
    } else if (!strcmp(cmd, "stop")) {
		bqb_gap_write_scan_enable(BQB_GAP_NO_SCANS);
    } else if (!strcmp(cmd, "conn")) {
		s_bqb_pbap_ctx.conn = bqb_gap_connect_br_acl(argv[2]);
		if (!s_bqb_pbap_ctx.conn) {
			BT_LOG_ERR("create acl failed");
			return -1;
		}
	} else if (!strcmp(cmd, "getsize")) {
		bt_pbap_client_get_phonebook_size(s_bqb_pbap_ctx.conn, s_bqb_pbap_ctx.user_id, BQB_PTS_PBAP_PATH);
	} else if (!strcmp(cmd, "getpb")) {
		bt_pbap_client_get_phonebook(s_bqb_pbap_ctx.conn, s_bqb_pbap_ctx.user_id, BQB_PTS_PBAP_PATH, bqb_utils_atoi(argv[2]));
	} else if (!strcmp(cmd, "disc")) {
		bt_pbap_client_disconnect(s_bqb_pbap_ctx.conn, s_bqb_pbap_ctx.user_id);
	} else {
        bt_printf("invalid parameters\n");
    }

    return 0;
}

