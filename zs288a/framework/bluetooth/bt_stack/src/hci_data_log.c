/** @file
 * @brief Bluetooth hci data log record.
 *
 * Copyright (c) 2019 Actions Semi Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include "bt_types.h"
#include "bt_debug.h"
#include "bt_str.h"

#include "bt_hci_buf.h"

#if CONFIG_HCI_DATA_LOG

#define HCI_LOG_CMD		0x01
#define HCI_LOG_ACL		0x02
#define HCI_LOG_SCO		0x03
#define HCI_LOG_EVT		0x04

#define HCI_LOG_NUM_COMPELET_EVENT          0x13

enum {
	HCI_LOG_DEBUG_CMD			= (0x01 << 0),
	HCI_LOG_DEBUG_EVENT			= (0x01 << 1),
	HCI_LOG_DEBUG_RX_ACL		= (0x01 << 2),
	HCI_LOG_DEBUG_TX_ACL		= (0x01 << 3),
	HCI_LOG_DEBUG_RX_MEDIA		= (0x01 << 4),
	HCI_LOG_DEBUG_TX_MEDIA		= (0x01 << 5),
	HCI_LOG_DEBUG_RX_SCO		= (0x01 << 6),
	HCI_LOG_DEBUG_TX_SCO		= (0x01 << 7),
	HCI_LOG_DEBUG_SNOOP			= (0x01 << 8),
};

#define HCI_LOG_DEBUG_INIT		(HCI_LOG_DEBUG_CMD | \
								HCI_LOG_DEBUG_EVENT | \
								HCI_LOG_DEBUG_RX_ACL | \
								HCI_LOG_DEBUG_TX_ACL)

#if CONFIG_BT_SNOOP
extern int btsnoop_init(void);
extern int btsnoop_write_packet(uint8_t type, const uint8_t *packet, bool is_received);
#endif

#if CONFIG_BT_A2DP
extern bool bt_a2dp_is_media_rx_channel(uint16_t handle, uint16_t cid);
extern bool bt_a2dp_is_media_tx_channel(uint16_t handle, uint16_t cid);
#else
#define bt_a2dp_is_media_rx_channel(a, b)	false
#define bt_a2dp_is_media_tx_channel(a, b)	false
#endif

#define CONFIG_BT_PRINT_MAX_LEN 50

static uint16_t hci_log_flag;

static bool check_acl_data_print(bool send, uint8_t *data)
{
	uint16_t handle, cid;
	uint8_t continue_frag;
	uint8_t tws_protocol;
	bool print_media;
	uint8_t tws_cmd_group;
	uint8_t tws_cmd_id;

	if ((send && !(hci_log_flag & HCI_LOG_DEBUG_TX_ACL)) ||
		(!send && !(hci_log_flag & HCI_LOG_DEBUG_RX_ACL))) {
		return false;
	}

	if (send && (hci_log_flag & HCI_LOG_DEBUG_TX_MEDIA)) {
		return true;
	} else if (!send && (hci_log_flag & HCI_LOG_DEBUG_RX_MEDIA)) {
		return true;
	} else {
		handle = data[0] | ((data[1]&0x0F) << 8);
		cid = data[6] | (data[7] << 8);
		tws_protocol = (data[8] == 0xEE)? 1 : 0;
		continue_frag = ((data[1]&0x30) == 0x10)? 1 : 0;
		print_media = send ? bt_a2dp_is_media_tx_channel(handle, cid) : bt_a2dp_is_media_rx_channel(handle, cid);

		if (tws_protocol){
			tws_cmd_group = data[10];
			tws_cmd_id = data[11];
		}

		if (continue_frag) {
			return false;
		} else if (print_media && !tws_protocol) {
			return false;
		} else if (tws_protocol && ((tws_cmd_group == 0x1) ||
			(tws_cmd_group == 0x3 && tws_cmd_id == 0xD))){
			/*don't print TWS SNOOP_TWS_SYNC_GROUP_PLAY, don't print SNOOP_SYNC_LINK_QUALITY*/
			return false;	
		}else{
			return true;
		}
	}
}

void hci_data_log_debug(bool send, struct net_buf *buf)
{
	char *prefix;
	uint8_t in_type = bt_buf_get_type(buf);
	uint8_t type = 0xFF, log_print = 0;

	if (send) {
		switch (in_type) {
		case BT_BUF_CMD:
			type = HCI_LOG_CMD;
			prefix = "TX: 01";
			break;
		case BT_BUF_ACL_OUT:
			type = HCI_LOG_ACL;
			prefix = "TX: 02";
			break;
		case BT_BUF_SCO_OUT:
			type = HCI_LOG_SCO;
			prefix = "TX: 03";
			break;
		case BT_BUF_ISO_OUT:
			return;
		default:
			BT_LOG_WRN("Unknow TX type %d\n", in_type);
			return;
		}
	} else {
		switch (in_type) {
		case BT_BUF_ACL_IN:
			type = HCI_LOG_ACL;
			prefix = "RX: 02";
			break;
		case BT_BUF_SCO_IN:
			type = HCI_LOG_SCO;
			prefix = "RX: 03";
			break;
		case BT_BUF_EVT:
			type = HCI_LOG_EVT;
			prefix = "RX: 04";
			break;
		case BT_BUF_ISO_IN:
			return;
		default:
			BT_LOG_WRN("Unknow RX type %d\n", in_type);
			return;
		}
	}

	switch (type) {
	case HCI_LOG_CMD:
		if (hci_log_flag & HCI_LOG_DEBUG_CMD) {
			if (//(buf->data[0] > 0x80 && buf->data[1] == 0xFC) ||
				(buf->data[0] == 0x03 && buf->data[1] == 0x14) ||
				(buf->data[0] == 0x05 && buf->data[1] == 0x14)) {
			} else if ((buf->data[0] == 0x83 && buf->data[1] == 0x20) ||
				(buf->data[0] == 0x82 && buf->data[1] == 0x20)){
				/*BT_HCI_OP_LE_SET_PER_ADV_RESPONSE_DATA*/
				/*BT_HCI_OP_LE_SET_PER_ADV_SUBEVENT_DATA*/
			} else {
				log_print = 1;
			}
		}
		break;
	case HCI_LOG_ACL:
		if (check_acl_data_print(send, buf->data)) {
			log_print = 1;
		}
		break;
	case HCI_LOG_SCO:
		if (send && (hci_log_flag & HCI_LOG_DEBUG_TX_SCO)) {
			log_print = 1;
		} else if (!send && (hci_log_flag & HCI_LOG_DEBUG_RX_SCO)) {
			log_print = 1;
		}
		break;
	case HCI_LOG_EVT:
		if ((hci_log_flag & HCI_LOG_DEBUG_EVENT) /* &&
			(buf->data[0] != HCI_LOG_NUM_COMPELET_EVENT) */) {
			if (//(buf->data[0] == 0x0e && buf->data[3] > 0x80 && buf->data[4] == 0xFC) ||
				(buf->data[0] == 0x0e && buf->data[3] == 0x03 && buf->data[4] == 0x14) ||
				(buf->data[0] == 0x0e && buf->data[3] == 0x05 && buf->data[4] == 0x14) ||
				(buf->data[0] == 0x0e && buf->data[3] == 0x83 && buf->data[4] == 0x20 && buf->data[5] == 0x0) ||
				(buf->data[0] == 0x0e && buf->data[3] == 0x82 && buf->data[4] == 0x20 && buf->data[5] == 0x0)) {
				/* Vendor comand, read RSSI, QOS command,  LE_SET_PER_ADV_RESPONSE_DATA, LE_SET_PER_ADV_SUBEVENT_DATA**/
			} else if ((buf->data[0] == HCI_LOG_NUM_COMPELET_EVENT && buf->data[4] == 0x09) ||
				(buf->data[0] == HCI_LOG_NUM_COMPELET_EVENT &&buf->data[4] == 0x01)) {
				/* Sco compelet event, sco handle 0x09xx or 0x01xx(GR) */
			} else if ((buf->data[0] == BT_HCI_EVT_LE_META_EVENT && buf->data[2] == BT_HCI_EVT_LE_PER_ADV_RESPONSE_REPORT)||
				(buf->data[0] == BT_HCI_EVT_LE_META_EVENT && buf->data[2] == BT_HCI_EVT_LE_PER_ADV_SUBEVENT_DATA_REQUEST) ||
				(buf->data[0] == BT_HCI_EVT_LE_META_EVENT && buf->data[2] == BT_HCI_EVT_LE_PER_ADVERTISING_REPORT_V2) ||
				(buf->data[0] == BT_HCI_EVT_LE_META_EVENT && buf->data[2] == BT_HCI_EVT_LE_PER_ADVERTISING_REPORT) ||
				(buf->data[0] == BT_HCI_EVT_LE_META_EVENT && buf->data[2] == BT_HCI_EVT_LE_BIGINFO_ADV_REPORT) ||
				(buf->data[0] == BT_HCI_EVT_LE_META_EVENT && buf->data[2] == BT_HCI_EVT_LE_EXT_ADVERTISING_REPORT)) {
				
				/* le per avd response report, per adv subevent data request */
			} else {
				log_print = 1;
			}
		}
		break;
	default:
		break;
	}

	if (log_print) {
		bt_debug_print_hex(prefix, buf->data, BT_MIN(buf->len, CONFIG_BT_PRINT_MAX_LEN));
#if CONFIG_BT_SNOOP
		if (hci_log_flag & HCI_LOG_DEBUG_SNOOP) {
			btsnoop_write_packet(type, buf->data, !send);
		}
#endif
	}
}

void hci_data_log_init(void)
{
	hci_log_flag = HCI_LOG_DEBUG_INIT;

#if CONFIG_BT_SNOOP
	btsnoop_init();
#endif
}

void hci_data_log_enable(bool enable)
{
	if (enable) {
		hci_log_flag = HCI_LOG_DEBUG_INIT;
	} else {
		hci_log_flag = 0;
	}
}


enum{
	HCI_LOG_DEBUG_LEVEL_0 = (1 << 0),  // <"由BT HOST代码内部决定,不更改">
	HCI_LOG_DEBUG_LEVEL_1 = (1 << 1),  // <"不打印 HCI LOG">
	HCI_LOG_DEBUG_LEVEL_2 = (1 << 2),  // <"只打印 HCI CMD/EVENT">
	HCI_LOG_DEBUG_LEVEL_3 = (1 << 3),  // <"只打印 ACL RX/TX">
	HCI_LOG_DEBUG_LEVEL_4 = (1 << 4),  // <"打印 HCI CMD/EVENT, ACL RX/TX">
};

void hci_data_log_debug_level(uint8_t level)
{
	if (level == HCI_LOG_DEBUG_LEVEL_0){
		hci_log_flag = HCI_LOG_DEBUG_INIT;
	}else if (level == HCI_LOG_DEBUG_LEVEL_1){
		hci_log_flag = 0;
	}else if (level == HCI_LOG_DEBUG_LEVEL_2){
		hci_log_flag = HCI_LOG_DEBUG_CMD | HCI_LOG_DEBUG_EVENT;
	}else if (level == HCI_LOG_DEBUG_LEVEL_3){
		hci_log_flag = HCI_LOG_DEBUG_RX_ACL | HCI_LOG_DEBUG_TX_ACL;
	}

	BT_LOG_INF("set hci log level %x", hci_log_flag);
}

#if CONFIG_BT_SNOOP
static int cmd_log_level(const struct shell *shell, uint32_t argc, char *argv[])
{
	if (argc < 2) {
		BT_LOG_INF("Current level 0x%x\n", hci_log_flag);
		return 0;
	}

	hci_log_flag = strtoul(argv[1], NULL, 16);
	BT_LOG_INF("Set level 0x%x\n", hci_log_flag);
	return 0;
}

extern void hci_snoop_dump(void);
extern void hci_snoop_reinit(void);
extern void hci_snoop_info(void);
extern void hci_snoop_close(void);

static int snoop_cmd_dump(const struct shell *shell, uint32_t argc, char *argv[])
{
	hci_snoop_dump();
	return 0;
}

static int snoop_cmd_reinit(const struct shell *shell, uint32_t argc, char *argv[])
{
	hci_snoop_reinit();
	return 0;
}

static int snoop_cmd_info(const struct shell *shell, uint32_t argc, char *argv[])
{
	hci_snoop_info();
	return 0;
}

static int snoop_cmd_close(const struct shell *shell, uint32_t argc, char *argv[])
{
	hci_snoop_close();
	return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(hci_log_cmds,
	SHELL_CMD(level, NULL, "set debug log", cmd_log_level),
	SHELL_CMD(dump, NULL, "dump snoop data", snoop_cmd_dump),
	SHELL_CMD(reinit, NULL, "Reinitialize capture snoop", snoop_cmd_reinit),
	SHELL_CMD(info, NULL, "Snoop information", snoop_cmd_info),
	SHELL_CMD(close, NULL, "Close capture snoop file", snoop_cmd_close),
	SHELL_SUBCMD_SET_END
);

static int cmd_hci_log(const struct shell *shell, uint32_t argc, char **argv)
{
	if (argc == 1) {
		shell_help(shell);
		return SHELL_CMD_HELP_PRINTED;
	}

	shell_error(shell, "%s unknown parameter: %s", argv[0], argv[1]);

	return -EINVAL;
}

SHELL_CMD_REGISTER(hci_log, &hci_log_cmds, "Bluetooth hci log debug commands", cmd_hci_log);
#endif


#else

void hci_data_log_debug(bool send, struct net_buf *buf) {}
void hci_data_log_init(void) {}
void hci_data_log_enable(bool enable) {}
void hci_data_log_debug_level(uint8_t level){}
#endif
