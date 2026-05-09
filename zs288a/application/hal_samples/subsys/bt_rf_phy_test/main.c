/*
 * 基于私有命令实现RF PHY性能测试. 详情参考《私有传输测试模式.docx》
*/

#include "rf_phy_test.h"
#include <drivers/bluetooth/bt_drv.h>
#include <drivers/nvram_config.h>
#include <drivers/hrtimer.h>

struct bt_hci_phy_test_cmd_common_hdr ext_hdr_data;
uint8_t ext_data[33];

EPPF_Config eppf_config = {
	.receive_status = 1,
	.rssi = 1,
};

PPF_Config ppf_config;

#define BT_HCI_EVT_VS_READ_BB_REG_REPORT		0x80
#define BT_HCI_EVT_VS_READ_RF_REG_REPORT		0x81
struct bqb_bb_reg_report {
	uint32_t base_addr;
	uint32_t size;
	uint32_t result[0];
} __packed;

struct bqb_rf_reg_report {
	uint16_t base_addr;
	uint16_t size;
	uint16_t result[0];
} __packed;

struct bt_acts_phy_test{
	uint8_t tx_data[256];
	uint8_t rx_data[260];
	uint8_t rx_type;
} bt_acts_phy_test;

//#define CONFIG_BT_PHY_TEST_REPORT_DEBUG 1

#define CFG_BT_DEBUG_LOG	"BTC_DEBUG_LOG"
#define CFG_BT_DEBUG_SIGNAL "BTC_DEBUG_SIGNAL"
#define CFG_BT_CAP			"BT_HOSC_CAPACITY"
#define CFG_BR_POW			"BT_RF_TXPOWER"
#define CFG_LE_POW			"BT_RF_TXPOWER_LE"
#define CFG_BT_MAIN_CORE 	"BT_TEST_CORE"
#define CFG_BT_TEST_MODE	"BT_TEST_MODE"
#define CFG_BT_DUAL			"BT_TEST_DUAL_CORE"
#define CFG_BTC0_MODE		"BT_TEST_CORE_MODE0"
#define CFG_BTC1_MODE		"BT_TEST_CORE_MODE1"

void phy_test_Encode(void);

void set_phy_test_user_config(User_Config *user_data)
{
	uint8_t pos = 0;
	memset(&ppf_config, 0, sizeof(PPF_Config));
	ppf_config.ecc_enable = 1;

	memset(ext_data, 0, sizeof(ext_data));
	ext_data[pos++] = user_data->ecc_mode;

	PHY_Map_Item phy_map[] = {
		{0x00, PHY_UNKNOWN, 	   "Unknown PHY",		 PPF_PHY_UNKNOWN},
		{0x01, PHY_LE_1M,		   "LE 1M PHY", 		 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x02, PHY_LE_2M,		   "LE 2M PHY", 		 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x03, PHY_LE_CODED_S8,    "LE Coded PHY S=8",	 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x04, PHY_LE_CODED_S2,    "LE Coded PHY S=2",	 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x05, PHY_LE_HDT,		   "LE HDT PHY",		 PPF_PHY_LE_HDT},
		{0x20, PHY_AHDR4,		   "AHDR4", 			 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x21, PHY_AHDR6,		   "AHDR6", 			 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x22, PHY_AHDR4L,		   "AHDR4L",			 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x23, PHY_AHDR4L_MINI,    "AHDR4L-mini",		 PPF_PHY_LE_1M_2M_CODED_AHDR},
		{0x80, PHY_SLE, 		   "SLE",				 PPF_PHY_SLE}
	};
	
	for (uint8_t i=0; i<11; i++) {
		if (user_data->phy == phy_map[i].val) {
			ppf_config.phy_type = phy_map[i].ppf_phy_type;
		}
	}

	switch (ppf_config.phy_type) {
		case PPF_PHY_LE_1M_2M_CODED_AHDR:
			if (user_data->aux_channel != 0xffff) {
				ppf_config.phy_specific.le_1m_2m_coded_ahdr.dual_btcore_enable = 1;
				ext_data[pos++] = user_data->aux_channel & 0xff;
				ext_data[pos++] = (user_data->aux_channel & 0xff00) >> 8;
			}

			ppf_config.phy_specific.le_1m_2m_coded_ahdr.ahdr_conv_present = 1;
			ext_data[pos++] = user_data->phy_specific.le_default.ahdr_conv_code;
			break;
		case PPF_PHY_SLE:
			if (user_data->aux_channel != 0xffff) {
				ppf_config.phy_specific.sle.dual_btcore_enable = 1;
				ext_data[pos++] = user_data->aux_channel & 0xff;
				ext_data[pos++] = (user_data->aux_channel & 0xff00) >> 8;
			}

			if (user_data->phy_specific.le_sle.sle_frame_type >= 1 && user_data->phy_specific.le_sle.sle_frame_type <= 8) {
				ppf_config.phy_specific.sle.sle_frame_type_present = 1;
				ext_data[pos++] = user_data->phy_specific.le_sle.sle_frame_type;

			}

			ppf_config.phy_specific.sle.sle_symbol_rate_present = 1;
			ext_data[pos++] = user_data->phy_specific.le_sle.sle_symbol_rate;
			if (user_data->phy_specific.le_sle.sle_frame_type >= 2 && user_data->phy_specific.le_sle.sle_frame_type <= 4) {
				ppf_config.phy_specific.sle.sle_mcs_present = 1;
				ext_data[pos++] = user_data->phy_specific.le_sle.sle_mcs;
			}
			break;
		default:
			break;
	}

	ext_hdr_data.phy = user_data->phy;
	ext_hdr_data.length = user_data->data_len;
}

void set_phy_test_header_config(struct bt_hci_phy_test_cmd_common_hdr *buf)
{
	memcpy(&ext_hdr_data, buf, sizeof(struct bt_hci_phy_test_cmd_common_hdr));
}

void set_phy_test_eppf_config(uint8_t *config)
{
	printk("in: eppf config: %x\n", config[0]);
	memset(&eppf_config, 0, sizeof(EPPF_Config));

	if (config[0] & BIT(EPPF_BIT_RECEIVE_STATUS))  eppf_config.receive_status = 1;
	if (config[0] & BIT(EPPF_BIT_RSSI))  eppf_config.rssi = 1;
	if (config[0] & BIT(EPPF_BIT_ERROR_BIT_COUNT))  eppf_config.error_bit_count = 1;
	if (config[0] & BIT(EPPF_BIT_ECC_RESULT))  eppf_config.ecc_result = 1;
	if (config[0] & BIT(EPPF_BIT_SNR))  eppf_config.snr = 1;
	if (config[0] & BIT(EPPF_BIT_HDT_ACK_RESULT))  eppf_config.hdt_ack_result = 1;
}

void set_phy_test_ppf_config(uint32_t config)
{
	uint8_t tmp_phy = ppf_config.phy_type;
	printk("in: ppf config: %x\n", config);
	memset(&ppf_config, 0, sizeof(PPF_Config));
	ppf_config.phy_type = tmp_phy;
	printk("ppf phy: %x\n", ppf_config.phy_type);

	if (config & BIT(PPF_BIT_TX_POWER))  ppf_config.tx_power_present = 1;
	if (config & BIT(PPF_BIT_TX_PDU_COUNT))  ppf_config.tx_pdu_count_present = 1;
	if (config & BIT(PPF_BIT_RX_TIMEOUT))  ppf_config.rx_timeout_present = 1;
	if (config & BIT(PPF_BIT_WHITEN))  ppf_config.whiten_enable = 1;
	if (config & BIT(PPF_BIT_ECC))  ppf_config.ecc_enable = 1;
	if (config & BIT(PPF_BIT_EC))  ppf_config.ec_enable = 1;
	if (config & BIT(PPF_BIT_SS_AA))  ppf_config.ss_aa_present = 1;

    switch (ppf_config.phy_type) {
        case PPF_PHY_LE_1M_2M_CODED_AHDR:
			if (config & BIT(PPF_BIT_DUAL_BTCORE))  ppf_config.phy_specific.le_1m_2m_coded_ahdr.dual_btcore_enable = 1;
			if (config & BIT(PPF_BIT_PDU_AA))  ppf_config.phy_specific.le_1m_2m_coded_ahdr.pdu_aa_present = 1;
			if (config & BIT(PPF_BIT_AHDR_CONV))  ppf_config.phy_specific.le_1m_2m_coded_ahdr.ahdr_conv_present = 1;
			break;
		case PPF_PHY_LE_HDT:
			if (config & BIT(PPF_BIT_HDT_SNR_SWITCH))  ppf_config.phy_specific.le_hdt.hdt_snr_switch = 1;
			if (config & BIT(PPF_BIT_HDT_RATE_IND))  ppf_config.phy_specific.le_hdt.hdt_rate_ind_present = 1;
			if (config & BIT(PPF_BIT_HDT_PFI_FORMAT))  ppf_config.phy_specific.le_hdt.hdt_pfi_config = 1;
			if (config & BIT(PPF_BIT_HDT_PHY_INT))  ppf_config.phy_specific.le_hdt.hdt_phy_int_present = 1;

			if (config & BIT(PPF_BIT_HDT_NUM_BLOCKS))  ppf_config.phy_specific.le_hdt.hdt_num_blocks_present = 1;
			if (config & BIT(PPF_BIT_HDT_BLOCK_SIZE))  ppf_config.phy_specific.le_hdt.hdt_block_size_present = 1;
			if (config & BIT(PPF_BIT_HDT_FINAL_SIZE))  ppf_config.phy_specific.le_hdt.hdt_final_size_present = 1;
			break;
		case PPF_PHY_SLE:
			if (config & BIT(PPF_BIT_DUAL_BTCORE))  ppf_config.phy_specific.sle.dual_btcore_enable = 1;
			if (config & BIT(PPF_BIT_SLE_FRAME_TYPE))  ppf_config.phy_specific.sle.sle_frame_type_present = 1;
			if (config & BIT(PPF_BIT_SLE_SYMBOL_RATE))  ppf_config.phy_specific.sle.sle_symbol_rate_present = 1;
			if (config & BIT(PPF_BIT_SLE_CTRL_TYPE))  ppf_config.phy_specific.sle.sle_ctrl_type_present = 1;
			if (config & BIT(PPF_BIT_SLE_MCS))  ppf_config.phy_specific.sle.sle_mcs_present = 1;

			if (config & BIT(PPF_BIT_SLE_N_PLD_PILOT))  ppf_config.phy_specific.sle.sle_n_pld_pilot_present = 1;
			if (config & BIT(PPF_BIT_SLE_CRC_TYPE))  ppf_config.phy_specific.sle.sle_crc_type_present = 1;
			if (config & BIT(PPF_BIT_SLE_CRC_SEED))  ppf_config.phy_specific.sle.sle_crc_seed_present = 1;
			if (config & BIT(PPF_BIT_SLE_M_SEQ))  ppf_config.phy_specific.sle.sle_m_seq_present = 1;
			if (config & BIT(PPF_BIT_SLE_PID))  ppf_config.phy_specific.sle.sle_pid_present = 1;
			break;
		default:
			break;
	}
}

void set_phy_test_payload_config(uint8_t *buf, uint8_t len)
{
	memcpy(ext_data, buf, len);
}

int Report_Decode(uint8_t *buf)
{
	uint8_t pos = 0;
	RXTestReport report;
	uint8_t rppf_byte;
	uint8_t bit_last_flag;

	memset(&report, 0, sizeof(RXTestReport));
	report.report_status = buf[pos++];
	report.report_count = buf[pos++];
	report.expected_pdu_bits = buf[pos] | (uint16_t)buf[pos+1] << 8; pos += 2;
	report.core_idx = buf[pos++];
	report.channel = buf[pos] | (uint16_t)buf[pos+1] << 8; pos += 2;
	report.retransmit_count = buf[pos++];

#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
	char str[60];
	{
		printk("\n");
		sprintf(str, "%s", "1.Report Header: ");
		printk("%s\n", str);

		BIT_Map_Item report_status_map[] = {
			{REPORT_STATUS_LAST, "last report"},
			{REPORT_STATUS_MORE, "continue report"},
			{REPORT_STATUS_RX_TIMEOUT, "rx timeout"},
			{REPORT_STATUS_TX_OVER, "tx over"},
		};

		for (uint8_t i=0; i<4; i++) {
			if(report.report_status == report_status_map[i].val) {
				sprintf(str, "%s%s", "Report Status: ", report_status_map[i].name);
				printk("%s\n", str);
			}
		}

		sprintf(str, "%s%d", "Report Count: ", report.report_count);
		printk("%s\n", str);

		sprintf(str, "%s%d", "Expected_PDU_Bits: ", report.expected_pdu_bits);
		printk("%s\n", str);
		
		if (report.core_idx)
			sprintf(str, "%s%s", "Core Idx: ", "Aux Core");
		else
			sprintf(str, "%s%s", "Core Idx: ", "Main Core");
		printk("%s\n", str);

		sprintf(str, "%s%d", "Channel: ", report.channel);
		printk("%s\n", str);
		
		sprintf(str, "%s%d", "Retransmit Count: ", report.retransmit_count);
		printk("%s\n", str);
	}
#endif

	do {
		rppf_byte = buf[pos];
		bit_last_flag = rppf_byte & BIT(EPPF_BIT_LAST_FLAGS);
		if (rppf_byte & BIT(EPPF_BIT_RECEIVE_STATUS))	report.rppf.receive_status = 1;
		if (rppf_byte & BIT(EPPF_BIT_RSSI))			report.rppf.rssi = 1;
		if (rppf_byte & BIT(EPPF_BIT_ERROR_BIT_COUNT)) report.rppf.error_bits_count = 1;
		if (rppf_byte & BIT(EPPF_BIT_ECC_RESULT))		report.rppf.ecc_result = 1;
		if (rppf_byte & BIT(EPPF_BIT_SNR))			report.rppf.snr = 1;
		if (rppf_byte & BIT(EPPF_BIT_HDT_ACK_RESULT))	report.rppf.hdt_pfi1_block = 1;
		pos++;
	} while (bit_last_flag == 0);

#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
	{
		printk("\n");
		sprintf(str, "%s", "2.RPPF BIT Exists: ");
		printk("%s\n", str);
		BIT_Map_Item rppf_map[] = {
			{EPPF_BIT_RECEIVE_STATUS, "Receive status"},
			{EPPF_BIT_RSSI, "RSSI"},
			{EPPF_BIT_ERROR_BIT_COUNT, "Error bit count"},
			{EPPF_BIT_ECC_RESULT, "ECC result"},
			{EPPF_BIT_SNR, "SNR"},
			{EPPF_BIT_HDT_ACK_RESULT, "HDT format 1 block ACK result"},
		};

		for (uint8_t i=0; i<6; i++) {
			if((uint8_t)rppf_byte & BIT(rppf_map[i].val)) {
				sprintf(str, "%s%s", rppf_map[i].name, ",");
				printk("%s\n", str);
			}
		}
	}
#endif

	if (report.rppf.hdt_pfi1_block) {
		memcpy(report.hdt_pfi1_block_count, &buf[pos], sizeof(report.hdt_pfi1_block_count));
		pos += sizeof(report.hdt_pfi1_block_count);
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
		for (uint8_t i=0; i<4; i++) {
			sprintf(str, "%s%d%s%d", "HDT_PFI1_Block_count[", i, "]: ", report.hdt_pfi1_block_count[i]);
			printk("%s\n", str);
		}
#endif
	}

	if (report.report_count > 0) {
		report.pdu_reports = (PDUReport*)malloc(sizeof(PDUReport) * report.report_count);
		if (report.pdu_reports == NULL) {
			return -1;
		}
		memset(report.pdu_reports, 0, sizeof(PDUReport) * report.report_count);

		for (uint8_t i = 0; i < report.report_count; i++) {
			PDUReport* pdu = &report.pdu_reports[i];
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
			{
				printk("\n");
				sprintf(str, "%s%d%s", "3.PDU Report_", i, ":");
				printk("%s\n", str);
			}
#endif
			if (report.rppf.receive_status) {
				uint8_t status = buf[pos++];
				if (status & BIT(RECEIVE_BIT_SYNC_SUCCESS))	pdu->receive_status.sync_success = 1;
				if (status & BIT(RECEIVE_BIT_HEADER_SUCCESS)) 		pdu->receive_status.header_success = 1;
				if (status & BIT(RECEIVE_BIT_CRC_CAL_SUCCESS)) pdu->receive_status.crc_success = 1;
				if (status & BIT(RECEIVE_BIT_MIC_CAL_SUCCE))		pdu->receive_status.mic_success = 1;
				if (status & BIT(RECEIVE_BIT_EC_DECODE_SUCCESS))			pdu->receive_status.ec_decode_success = 1;

#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
				{
					BIT_Map_Item receive_map[] = {
						{RECEIVE_BIT_SYNC_SUCCESS, "Sync success"},
						{RECEIVE_BIT_HEADER_SUCCESS, "Header success"},
						{RECEIVE_BIT_CRC_CAL_SUCCESS, "CRC calculate success"},
						{RECEIVE_BIT_MIC_CAL_SUCCE, "MIC calculate success"},
						{RECEIVE_BIT_EC_DECODE_SUCCESS, "EC decode success"},
					};
					
					sprintf(str, "%s", "3.1 Receive_Status: ");
					printk("%s\n", str);
					for (uint8_t i=0; i<5; i++) {
						if(status & BIT(receive_map[i].val)) {
							sprintf(str, "%s%s", receive_map[i].name, ",");
							printk("%s\n", str);
						}
					}
				}
#endif
			}

			if (report.rppf.rssi) {
				pdu->rssi = (int8_t)buf[pos++];
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
				{
					sprintf(str, "%s%d%s", "3.2 RSSI: ", pdu->rssi, " dB");
					printk("%s\n", str);
				}
#endif
			}

			if (report.rppf.error_bits_count) {
				pdu->error_bits_count = buf[pos] | (uint16_t)buf[pos+1] << 8;
				pos += 2;
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
				{
					sprintf(str, "%s%d", "3.3 Error Bits Count: ", pdu->error_bits_count);
					printk("%s\n", str);
				}
#endif
			}

			if (report.rppf.ecc_result) {
				uint8_t result = buf[pos++];
				if (result & BIT(ECCRESULT_BIT_ENABLE))	pdu->ecc_result.ecc_enable = 1;
				if (result & BIT(ECCRESULT_BIT_TRIGGER)) 		pdu->ecc_result.ecc_trigger = 1;
				if (result & BIT(ECCRESULT_BIT_CORRECT)) pdu->ecc_result.ecc_correct_ok = 1;
				pdu->ecc_result.correct_symbol = (result & 0xf0) >> 4;
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
				{
					BIT_Map_Item ecc_result_map[] = {
						{ECCRESULT_BIT_ENABLE, "ECC Enable"},
						{ECCRESULT_BIT_TRIGGER, "ECC Trigger"},
						{ECCRESULT_BIT_CORRECT, "ECC Correct Success"},
					};
					
					sprintf(str, "%s", "3.4 ECC Result: ");
					printk("%s\n", str);
					for (uint8_t i=0; i<3; i++) {
						if(result & BIT(ecc_result_map[i].val)) {
							sprintf(str, "%s%s", ecc_result_map[i].name, ",");
							printk("%s\n", str);
						}
					}

					sprintf(str, "%s%d", "3.5 ECC Symbol Count: ", pdu->ecc_result.correct_symbol);
					printk("%s\n", str);
				}
#endif
			}

			if (report.rppf.snr) {
				pdu->snr = buf[pos++];
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
				{
					sprintf(str, "%s%d%s", "3.6 SNR: ", pdu->snr, " dB");
					printk("%s\n", str);
				}
#endif
			}

			if (report.rppf.hdt_pfi1_block) {
				for (uint8_t i=0; i<4; i++) {
					pdu->hdt_block_ack[i] = buf[pos] | (uint16_t)buf[pos+1];
					pos += 2;
				}
#ifdef CONFIG_BT_PHY_TEST_REPORT_DEBUG
				{
					sprintf(str, "%s", "3.7: ");
					printk("%s\n", str);
					for (int i = 0; i < 4; i++) {
						sprintf(str, "%s%d%s", "HDT_PFI1_Block_ACK_", i, ": ");
						printk("%s\n", str);
						for (uint8_t idx = 0; idx < report.hdt_pfi1_block_count[i]; idx++) {
							if (pdu->hdt_block_ack[i] & BIT(idx))
								sprintf(str, "%s%d%s", "ack_field_", idx, ": 1");
							else 
								sprintf(str, "%s%d%s", "ack_field_", idx, ": 0");
							printk("%s\n", str);
						}
					}
						printk("\n");
				}
#endif
			}
		}

		free(report.pdu_reports);
	}

	return 0;
}

static void bt_acts_phy_test_vs_evt_handle(uint8_t *buf)
{
	int i;
	struct bqb_bb_reg_report *bb_evt;
	struct bqb_rf_reg_report *rf_evt;

	uint8_t subevt = buf[0];
	buf++;

	if (subevt == HCI_EVT_PHY_TEST_RESULT) {
		Report_Decode(buf);
	} else if (subevt == BT_HCI_EVT_VS_READ_BB_REG_REPORT) {
		bb_evt = (void *)buf;
		for (i=0; i<bb_evt->size; i++) {
			printk("0x%08x: 0x%08x\n", bb_evt->base_addr + i*4, bb_evt->result[i]);
		}
	} else if (subevt == BT_HCI_EVT_VS_READ_RF_REG_REPORT) {
		rf_evt = (void *)buf;
		for (i=0; i<rf_evt->size; i++) {
			printk("0x%04x: 0x%04x\n", rf_evt->base_addr + i, rf_evt->result[i]);
		}
	} 
}

static void bt_acts_phy_test_evt_handle(uint8_t *buf, uint16_t len)
{
	uint8_t evt = buf[0];
	uint8_t status;

	if (evt == 0xff) {
		bt_acts_phy_test_vs_evt_handle(buf + HCI_EVT_HDR_SIZE);
	} else if (evt == 0x0e) {
		if (buf[3] == HCI_CMD_PHY_TEST_MODE && buf[4] == 0xfc) {
			status = buf[5];
		}
	}
}

static int bt_acts_recv(uint16_t len)
{
	if (bt_acts_phy_test.rx_type == HCI_EVT) {
		bt_acts_phy_test_evt_handle(bt_acts_phy_test.rx_data, len);
	}

	return 0;
}

static uint8_t *bt_acts_get_buf(uint8_t type, uint8_t evt, uint16_t exp_len)
{
	bt_acts_phy_test.rx_type = type;
	return bt_acts_phy_test.rx_data;
}

static const btdrv_hci_cb_t cb = {
	.get_buf = bt_acts_get_buf,
	.recv = bt_acts_recv,
};

int HDR_Encode(struct bt_hci_phy_test_cmd_common_hdr *hdr, struct bt_hci_phy_test_cmd_common_hdr *ext_data)
{
	if (hdr == NULL || ext_data == NULL) {
	    return 0;
	}

	uint8_t len = sizeof(struct bt_hci_phy_test_cmd_common_hdr);
	memcpy(hdr, ext_data, len);
	{
		char str[30];
		uint16_t channel;
		uint8_t idx;
		sprintf(str, "%s", "1.HDR Encode: ");
		printk("%s\n", str);

		switch (hdr->action) {
			case PHY_TEST_ACT_STOP:
				sprintf(str, "%s%s", "Action: ", "STOP TEST");
				printk("%s\n", str);
				goto finish;
				break;
			case PHY_TEST_ACT_TX:
				sprintf(str, "%s%s%s", "Action: ", "TX TEST", ",");
				break;
			case PHY_TEST_ACT_RX:
				sprintf(str, "%s%s%s", "Action: ", "RX TEST", ",");
				break;
			default:
				break;
		}
		printk("%s\n", str);

		const RF_Band_Param band_params[] = {
			{BAND_2400MHZ, 2402, 0,   0,	78},
			{BAND_5100MHZ, 5152, 79,  79,	275},
			{BAND_5800MHZ, 5727, 276, 276,	397},
			{BAND_UNKNOWN, 0,	 0,    0,	 0}
		};

		if (hdr->channel > 275)
			idx = BAND_5800MHZ;
		else if (hdr->channel > 78)
			idx = BAND_5100MHZ;
		else
			idx = BAND_2400MHZ;
	
		channel = band_params[idx].f_band_low + (hdr->channel - band_params[idx].n_offset);
		sprintf(str, "%s%d%s%d%s%s", "Channel: ", hdr->channel, ",", channel, "MHz", ",");
		printk("%s\n", str);

		PHY_Map_Item phy_map[] = {
			{0x00, PHY_UNKNOWN, 	   "Unknown PHY",		 PPF_PHY_UNKNOWN},
			{0x01, PHY_LE_1M,		   "LE 1M PHY", 		 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x02, PHY_LE_2M,		   "LE 2M PHY", 		 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x03, PHY_LE_CODED_S8,    "LE Coded PHY S=8",	 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x04, PHY_LE_CODED_S2,    "LE Coded PHY S=2",	 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x05, PHY_LE_HDT,		   "LE HDT PHY",		 PPF_PHY_LE_HDT},
			{0x20, PHY_AHDR4,		   "AHDR4", 			 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x21, PHY_AHDR6,		   "AHDR6", 			 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x22, PHY_AHDR4L,		   "AHDR4L",			 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x23, PHY_AHDR4L_MINI,    "AHDR4L-mini",		 PPF_PHY_LE_1M_2M_CODED_AHDR},
			{0x80, PHY_SLE, 		   "SLE",				 PPF_PHY_SLE}
		};

		for (uint8_t i=0; i<11; i++) {
			if (hdr->phy == phy_map[i].val) {
				idx = i;
				ppf_config.phy_type = phy_map[i].ppf_phy_type;
			}
		}

		sprintf(str, "%s%s%s", "PHY: ", phy_map[idx].name, ",");
		printk("%s\n", str);
		
		sprintf(str, "%s%d%s%s", "Test_TIFS:", hdr->test_tifs, "us", ",");
		printk("%s\n", str);

		sprintf(str, "%s%d%s", "Retransmit_count:", hdr->retransmit_count, ",");
		printk("%s\n", str);

		sprintf(str, "%s%d%s", "Data_len:", hdr->length, ",");
		printk("%s\n", str);

		BIT_Map_Item pkt_map[] = {
			{PAYLOAD_PRBS9,		 "PRBS9"},
			{PAYLOAD_0F_REPEAT,	 "0x0F repetition"},
			{PAYLOAD_55_REPEAT,	 "0x55 repetition"},
			{PAYLOAD_PRBS15,	 "PRBS15"},
			{PAYLOAD_FF_REPEAT,	 "0xFF repetition"},
			{PAYLOAD_00_REPEAT,	 "0x00 repetition"},
			{PAYLOAD_F0_REPEAT,	 "0xF0 repetition"},
			{PAYLOAD_AA_REPEAT,	 "0xAA repetition"},
			{PAYLOAD_UNKNOWN, 	 "Unkown Payload"}
		};

		for (uint8_t i=0; i<9; i++) {
			if (hdr->pkt_type == pkt_map[i].val)
				idx = i;
		}

		sprintf(str, "%s%s", "Packet_Type: ", pkt_map[idx].name);
		printk("%s\n", str);
	}

finish:
	return len;
}

int EPPF_Encode(const EPPF_Config* config, EPPF_Encoded* encoded, uint8_t *evt_pdu_byte)
{
    if (config == NULL || encoded == NULL) {
        return 0;
    }

    uint8_t eppf_byte = (1 << EPPF_BIT_LAST_FLAGS);

    if (config->receive_status)  {eppf_byte |= (1 << EPPF_BIT_RECEIVE_STATUS); *evt_pdu_byte += 1;}
    if (config->rssi)            {eppf_byte |= (1 << EPPF_BIT_RSSI); *evt_pdu_byte += 1;}
    if (config->error_bit_count) {eppf_byte |= (1 << EPPF_BIT_ERROR_BIT_COUNT); *evt_pdu_byte += 2;}
    if (config->ecc_result)      {eppf_byte |= (1 << EPPF_BIT_ECC_RESULT); *evt_pdu_byte += 1;}
    if (config->snr)             {eppf_byte |= (1 << EPPF_BIT_SNR); *evt_pdu_byte += 1;}
    if (config->hdt_ack_result)  {eppf_byte |= (1 << EPPF_BIT_HDT_ACK_RESULT); *evt_pdu_byte += 8;}

    encoded->bytes[0] = eppf_byte;
    encoded->len = 1;

	{
		char str[30];
		printk("\n");
		sprintf(str, "%s", "2.EPPF BIT Exists: ");
		printk("%s\n", str);
		BIT_Map_Item eppf_map[] = {
			{EPPF_BIT_RECEIVE_STATUS, "Receive status"},
			{EPPF_BIT_RSSI, "RSSI"},
			{EPPF_BIT_ERROR_BIT_COUNT, "Error bit count"},
			{EPPF_BIT_ECC_RESULT, "ECC result"},
			{EPPF_BIT_SNR, "SNR"},
			{EPPF_BIT_HDT_ACK_RESULT, "HDT format 1 block ACK result"},
		};

		for (uint8_t i=0; i<6; i++) {
			if(eppf_byte & BIT(eppf_map[i].val)) {
				sprintf(str, "%s%s", eppf_map[i].name, ",");
				printk("%s\n", str);
			}
		}
	}
	printk("\n");

	return encoded->len;
}

int PPF_Encode(const PPF_Config* config, PPF_Encoded* encoded)
{
    if (config == NULL || encoded == NULL) {
        return 0;
    }

    memset(encoded->bytes, 0, sizeof(encoded->bytes));
    encoded->len = 0;
    uint32_t ppf_bits = 0;

    if (config->tx_power_present)    ppf_bits |= (1UL << PPF_BIT_TX_POWER);
    if (config->tx_pdu_count_present) ppf_bits |= (1UL << PPF_BIT_TX_PDU_COUNT);
    if (config->rx_timeout_present)  ppf_bits |= (1UL << PPF_BIT_RX_TIMEOUT);
    if (config->whiten_enable)       ppf_bits |= (1UL << PPF_BIT_WHITEN);
    if (config->ecc_enable)          ppf_bits |= (1UL << PPF_BIT_ECC);
    if (config->ec_enable)           ppf_bits |= (1UL << PPF_BIT_EC);
    if (config->ss_aa_present)       ppf_bits |= (1UL << PPF_BIT_SS_AA);

    switch (config->phy_type) {
        case PPF_PHY_LE_1M_2M_CODED_AHDR:
            if (config->phy_specific.le_1m_2m_coded_ahdr.dual_btcore_enable) {
                ppf_bits |= (1UL << PPF_BIT_DUAL_BTCORE);
            }
            if (config->phy_specific.le_1m_2m_coded_ahdr.pdu_aa_present) {
                ppf_bits |= (1UL << PPF_BIT_PDU_AA);
            }
            if (config->phy_specific.le_1m_2m_coded_ahdr.ahdr_conv_present) {
                ppf_bits |= (1UL << PPF_BIT_AHDR_CONV);
            }
            break;
        case PPF_PHY_LE_HDT:
            if (config->phy_specific.le_hdt.hdt_snr_switch) {
                ppf_bits |= (1UL << PPF_BIT_HDT_SNR_SWITCH);
            }
            if (config->phy_specific.le_hdt.hdt_rate_ind_present) {
                ppf_bits |= (1UL << PPF_BIT_HDT_RATE_IND);
            }
            if (config->phy_specific.le_hdt.hdt_pfi_config) {
                ppf_bits |= (1UL << PPF_BIT_HDT_PFI_FORMAT);
            }
            if (config->phy_specific.le_hdt.hdt_phy_int_present) {
                ppf_bits |= (1UL << PPF_BIT_HDT_PHY_INT);
            }
            if (config->phy_specific.le_hdt.hdt_num_blocks_present) {
                ppf_bits |= (1UL << PPF_BIT_HDT_NUM_BLOCKS);
            }
            if (config->phy_specific.le_hdt.hdt_block_size_present) {
                ppf_bits |= (1UL << PPF_BIT_HDT_BLOCK_SIZE);
            }
            if (config->phy_specific.le_hdt.hdt_final_size_present) {
                ppf_bits |= (1UL << PPF_BIT_HDT_FINAL_SIZE);
            }
            break;
        case PPF_PHY_SLE:
            if (config->phy_specific.sle.dual_btcore_enable) {
                ppf_bits |= (1UL << PPF_BIT_DUAL_BTCORE);
            }
            if (config->phy_specific.sle.sle_frame_type_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_FRAME_TYPE);
            }
            if (config->phy_specific.sle.sle_symbol_rate_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_SYMBOL_RATE);
            }
            if (config->phy_specific.sle.sle_ctrl_type_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_CTRL_TYPE);
            }
            if (config->phy_specific.sle.sle_mcs_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_MCS);
            }
            if (config->phy_specific.sle.sle_n_pld_pilot_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_N_PLD_PILOT);
            }
            if (config->phy_specific.sle.sle_crc_type_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_CRC_TYPE);
            }
            if (config->phy_specific.sle.sle_crc_seed_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_CRC_SEED);
            }
            if (config->phy_specific.sle.sle_m_seq_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_M_SEQ);
            }
            if (config->phy_specific.sle.sle_pid_present) {
                ppf_bits |= (1UL << PPF_BIT_SLE_PID);
            }
            break;
        default:
			break;
    }

	if (ppf_bits & 0xFF000000) {
        encoded->len = 4;
        encoded->bytes[0] = (ppf_bits & 0xFF) | (0 << PPF_BIT_LAST_FLAGS);
        encoded->bytes[1] = ((ppf_bits >> 8) & 0xFF) | (0 << PPF_BIT_LAST_FLAGS);
        encoded->bytes[2] = ((ppf_bits >> 16) & 0xFF) | (0 << PPF_BIT_LAST_FLAGS);
        encoded->bytes[3] = ((ppf_bits >> 24) & 0xFF) | (1 << PPF_BIT_LAST_FLAGS);
    } else if (ppf_bits & 0xFF0000) {
        encoded->len = 3;
        encoded->bytes[0] = (ppf_bits & 0xFF) | (0 << PPF_BIT_LAST_FLAGS);
        encoded->bytes[1] = ((ppf_bits >> 8) & 0xFF) | (0 << PPF_BIT_LAST_FLAGS);
        encoded->bytes[2] = ((ppf_bits >> 16) & 0xFF) | (1 << PPF_BIT_LAST_FLAGS);
    } else if (ppf_bits & 0xFF00) {
        encoded->len = 2;
        encoded->bytes[0] = (ppf_bits & 0xFF) | (0 << PPF_BIT_LAST_FLAGS);
        encoded->bytes[1] = ((ppf_bits >> 8) & 0xFF) | (1 << PPF_BIT_LAST_FLAGS);
    } else {
        encoded->len = 1;
        encoded->bytes[0] = (ppf_bits & 0xFF) | (1 << PPF_BIT_LAST_FLAGS);
    }

	{
			printk("\n");
			char str[30];
			sprintf(str, "%s", "3.PPF BIT Exists: ");
			printk("%s\n", str);
			BIT_Map_Item ppf_map[] = {
				{PPF_BIT_TX_POWER, "TX_Power_Level"},
				{PPF_BIT_TX_PDU_COUNT, "TX_PDU_Count"},
				{PPF_BIT_RX_TIMEOUT, "RX_Timeout"},
				{PPF_BIT_WHITEN, "Whiten_enable"},
				{PPF_BIT_ECC, "ECC_enable"},
				{PPF_BIT_EC, "EC_enable"},
				{PPF_BIT_SS_AA, "SS_Access_Address"},
			};

			BIT_Map_Item ppf_map_default[] = {
				{PPF_BIT_DUAL_BTCORE, "Dual_BtCore_Test"},
				{PPF_BIT_PDU_AA, "PDU_Access_Address"},
				{PPF_BIT_AHDR_CONV, "AHDR_conv_code"},
			};

			BIT_Map_Item ppf_map_hdt[] = {
				{PPF_BIT_HDT_RATE_IND, "HDT_Rate_Indicator"},
				{PPF_BIT_HDT_PFI_FORMAT, "LE_HDT_PHY_PFI"},
				{PPF_BIT_HDT_PHY_INT, "HDT_PHY_INT"},
				{PPF_BIT_HDT_NUM_BLOCKS, "HDT_Num_Blocks"},
				{PPF_BIT_HDT_BLOCK_SIZE, "HDT_Block_Size"},
				{PPF_BIT_HDT_FINAL_SIZE, "HDT_Final_Block_Size"},
			};

			BIT_Map_Item ppf_map_sle[] = {
				{PPF_BIT_DUAL_BTCORE, "Dual_BtCore_Test"},
				{PPF_BIT_SLE_FRAME_TYPE, "SLE_frame_type"},
				{PPF_BIT_SLE_SYMBOL_RATE, "SLE_symbol_rate"},
				{PPF_BIT_SLE_CTRL_TYPE, "SLE_control_inf_type"},
				{PPF_BIT_SLE_MCS, "SLE_MCS"},
				{PPF_BIT_SLE_N_PLD_PILOT, "SLE_N_PLD_PILOT"},
				{PPF_BIT_SLE_CRC_TYPE, "SLE_crc_type"},
				{PPF_BIT_SLE_CRC_SEED, "SLE_crc_seed"},
				{PPF_BIT_SLE_M_SEQ, "SLE_M_sequence"},
				{PPF_BIT_SLE_PID, "SLE_PID"},
			};
			for (uint8_t i=0; i<7; i++) {
				if(ppf_bits & BIT(ppf_map[i].val)) {
					sprintf(str, "%s%s", ppf_map[i].name, ",");
					printk("%s\n", str);
				}
			}
			
			switch (config->phy_type) {
			case PPF_PHY_LE_1M_2M_CODED_AHDR:
				for (uint8_t i=0; i<3; i++) {
					if(ppf_bits & BIT(ppf_map[i].val)) {
						sprintf(str, "%s%s", ppf_map_default[i].name, ",");
						printk("%s\n", str);
					}
				}
				break;
			case PPF_PHY_LE_HDT:
				for (uint8_t i=0; i<6; i++) {
					if(ppf_bits & BIT(ppf_map_hdt[i].val)) {
						sprintf(str, "%s%s", ppf_map_hdt[i].name, ",");
						printk("%s\n", str);
					}
				}
				break;
			case PPF_PHY_SLE:
				for (uint8_t i=0; i<10; i++) {
					if(ppf_bits & BIT(ppf_map_sle[i].val)) {
						sprintf(str, "%s%s", ppf_map_sle[i].name, ",");
						printk("%s\n", str);
					}
				}
				break;
			default:
				break;
			}
	}
	printk("\n");

	return encoded->len;
}

int Payload_Encode(uint8_t *ext_data, uint8_t *out_data, const PPF_Encoded* ppf_encoded)
{
	uint8_t pos = 0;
	uint32_t ppf_bits;
	memcpy(&ppf_bits, ppf_encoded, 4);
	char str[128];

	{
		printk("\n");
		sprintf(str, "%s", "4.Payload Encode: ");
		printk("%s\n", str);
	}

	if (ppf_bits & (1 << PPF_BIT_TX_POWER)) {
		memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
		{
			uint8_t TX_Power = out_data[pos - 1];
			sprintf(str, "%s%s%X%s", "TX_Power: ", "0x", TX_Power, " dB");
			printk("%s\n", str);
		}
	}

	if (ppf_bits & (1 << PPF_BIT_TX_PDU_COUNT)) {
		memcpy(&out_data[pos], &ext_data[pos], 2); pos += 2;
		{
			uint16_t TX_PDU_Count = (uint16_t)out_data[pos - 1] << 8 | out_data[pos - 2];
			sprintf(str, "%s%x", "TX_PDU_Count: ", TX_PDU_Count);
			printk("%s\n", str);
			if (TX_PDU_Count == 0) {
				sprintf(str, "%s", "always TX");
				printk("%s\n", str);
			}
		}
	}
	if (ppf_bits & (1 << PPF_BIT_RX_TIMEOUT)) {
		memcpy(&out_data[pos], &ext_data[pos], 2); pos += 2;
		{
			uint16_t RX_Timeout = (uint16_t)out_data[pos - 1] << 8 | out_data[pos - 2];
			sprintf(str, "%s%d%s", "RX_Timeout: ", RX_Timeout * 10, "ms");
			printk("%s\n", str);
			if (RX_Timeout == 0) {
				sprintf(str, "%s", "always RX");
				printk("%s\n", str);
			}
		}
	}
	if (ppf_bits & (1 << PPF_BIT_ECC)) {
		memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
		{
			uint8_t ECC_mode = out_data[pos - 1];
			BIT_Map_Item ECC_type[] = {
				{0x00, "NO ECC"},
				{0x01, "ECC RS2"},
				{0x02, "ECC RS4"},
			};

			for (uint8_t i=0; i<3; i++) {
				if (ECC_mode == ECC_type[i].val) {
					sprintf(str, "%s%s", "ECC_mode: ", ECC_type[i].name);
					printk("%s\n", str);
					break;
				}
			}
		}
	}
	if (ppf_bits & (1 << PPF_BIT_EC)) {
		memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
		{
			uint8_t EC_K_NUM = out_data[pos - 1];
			sprintf(str, "%s%d", "EC_K_NUM: ", EC_K_NUM);
			printk("%s\n", str);
		}
	}
	if (ppf_bits & (1 << PPF_BIT_SS_AA)) {
		memcpy(&out_data[pos], &ext_data[pos], 4); pos += 4;
		{
			uint32_t SS_Access_Address = (uint32_t)out_data[pos - 1] << 24 | (uint32_t)out_data[pos - 2] << 16 | (uint32_t)out_data[pos - 3] << 8 | out_data[pos - 4];
			sprintf(str, "%s%s%X", "SS_Access_Address: ", "0x", SS_Access_Address);
			printk("%s\n", str);
		}

	}

	if (ppf_config.phy_type == PPF_PHY_LE_1M_2M_CODED_AHDR) {
		if (ppf_bits & (1 << PPF_BIT_DUAL_BTCORE)) {
			memcpy(&out_data[pos], &ext_data[pos], 2); pos += 2;
			{
				uint16_t Aux_Core_Channel = (uint16_t)out_data[pos - 1] << 8 | out_data[pos - 2];
				sprintf(str, "%s%d", "Aux_Core_Channel: ", Aux_Core_Channel);
				printk("%s\n", str);
			}
		}
		if (ppf_bits & (1 << PPF_BIT_PDU_AA)) {
			memcpy(&out_data[pos], &ext_data[pos], 4); pos += 4;
			{
				uint32_t PDU_Access_Address = (uint32_t)out_data[pos - 1] << 24 | (uint32_t)out_data[pos - 2] << 16 | (uint32_t)out_data[pos - 3] << 8 | out_data[pos - 4];
				sprintf(str, "%s%s%X", "SS_Access_Address: ", "0x", PDU_Access_Address);
				printk("%s\n", str);
			}
		}
		if (ppf_bits & (1 << PPF_BIT_AHDR_CONV)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t AHDR_conv_code = out_data[pos - 1];
				BIT_Map_Item AHDR_conv_type[] = {
					{0x00, "NO conv code"},
					{0x02, "1/2 code"},
					{0x03, "2/3 code"},
					{0x04, "3/4 code"},
					{0x05, "15/16 code"},
				};

				for (uint8_t i=0; i<5; i++) {
					if (AHDR_conv_code == AHDR_conv_type[i].val) {
						sprintf(str, "%s%s", "AHDR_conv_code: ", AHDR_conv_type[i].name);
						printk("%s\n", str);
						break;
					}
				}
			}
		}
	} else if (ppf_config.phy_type == PPF_PHY_LE_HDT) {
		uint8_t HDT_Rate_Indicator = 0;
		uint8_t HDT_PHY_INT;

		if (ppf_bits & (1 << PPF_BIT_HDT_RATE_IND)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				HDT_Rate_Indicator = out_data[pos - 1];
				BIT_Map_Item HDT_Rate_type[] = {
					{0x00, "Short Format"},
					{0x01, "HDT2"},
					{0x02, "HDT3"},
					{0x03, "HDT4"},
					{0x04, "HDT6"},
					{0x05, "HDT7.5"},
				};

				for (uint8_t i=0; i<6; i++) {
					if (HDT_Rate_Indicator == HDT_Rate_type[i].val) {
						sprintf(str, "%s%s", "HDT_Rate_Indicator: ", HDT_Rate_type[i].name);
						printk("%s\n", str);
						break;
					}
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_HDT_PHY_INT)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint16_t interval = 0;
				HDT_PHY_INT = out_data[pos - 1];
				typedef struct {
					uint8_t phy_type;
					uint16_t hdt2_int;
					uint16_t hdt3_int;
					uint16_t hdt4_int;
					uint16_t hdt6_int;
					uint16_t hdt7_5_int;
				} HDT_PHY_Int_Map;

				HDT_PHY_Int_Map phy_int_map[] = {
					{0x00, 16, 24, 32, 48, 60},
					{0x01, 32, 48, 64, 96, 120},
					{0x02, 48, 72, 96, 144, 180},
					{0x03, 64, 96, 128, 192, 240},
				};

				for (uint8_t i=0; i< 4; i++) {
					if (HDT_PHY_INT == phy_int_map[i].phy_type) {
						switch (HDT_Rate_Indicator) {
							case 0x01:
								interval = phy_int_map[i].hdt2_int;
								break;
							case 0x02:
								interval = phy_int_map[i].hdt3_int;
								break;
							case 0x03:
								interval = phy_int_map[i].hdt4_int;
								break;
							case 0x04:
								interval = phy_int_map[i].hdt6_int;
								break;
							case 0x05:
								interval = phy_int_map[i].hdt7_5_int;
								break;
							default:
								break;
						}
					}

					sprintf(str, "%s%d", "HDT_PHY_INT: ", interval);
					printk("%s\n", str);
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_HDT_NUM_BLOCKS)) {
			memcpy(&out_data[pos], &ext_data[pos], 4); pos += 4;
			{
				uint8_t blocks_num;
				for (uint8_t i=0; i<4; i++) {
					blocks_num = out_data[pos - 4 + i];
					sprintf(str, "%s%d%s%s%d", "Index: ", i, ",", "HDT_Num_Blocks: ", blocks_num);
					printk("%s\n", str);
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_HDT_BLOCK_SIZE)) {
			memcpy(&out_data[pos], &ext_data[pos], 8); pos += 8;

			{
				uint16_t blocks_size;
				for (uint8_t i=0; i<8; i+=2) {
					blocks_size = out_data[pos - 8 + i] | (uint16_t)out_data[pos - 8 + i + 1] << 8;
					sprintf(str, "%s%d%s%s%d", "Index: ", i/2, ",", "HDT_Blocks_Size: ", blocks_size);
					printk("%s\n", str);
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_HDT_FINAL_SIZE)) {
			memcpy(&out_data[pos], &ext_data[pos], 8); pos += 8;
			{
				uint16_t final_blocks_size;
				for (uint8_t i=0; i<8; i+=2) {
					final_blocks_size = out_data[pos - 8 + i] | (uint16_t)out_data[pos - 8 + i + 1] << 8;
					sprintf(str, "%s%d%s%s%d", "Index: ", i/2, ",", "HDT_Final_Blocks_Size: ", final_blocks_size);
					printk("%s\n", str);
				}
			}
		}
	} else if (ppf_config.phy_type == PPF_PHY_SLE) {
		uint8_t SLE_frame = 0xff;

		if (ppf_bits & (1 << PPF_BIT_DUAL_BTCORE)) {
			memcpy(&out_data[pos], &ext_data[pos], 2); pos += 2;
			{
				uint16_t Aux_Core_Channel = (uint16_t)out_data[pos - 1] << 8 | out_data[pos - 2];
				sprintf(str, "%s%d", "Aux_Core_Channel: ", Aux_Core_Channel);
				printk("%s\n", str);
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_FRAME_TYPE)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				SLE_frame = out_data[pos - 1];
				BIT_Map_Item SLE_frame_type[] = {
					{0x01, "Wireless Frame Type 1"},
					{0x02, "Wireless Frame Type 2"},
					{0x03, "Wireless Frame Type 3"},
					{0x04, "Wireless Frame Type 4"},
					{0x05, "Measurement Frame 1"},
					{0x06, "Measurement Frame 2"},
					{0x07, "Measurement Frame 3"},
					{0x08, "Feedback frame"},
				};

				for (uint8_t i=0; i<8; i++) {
					if (SLE_frame == SLE_frame_type[i].val) {
						sprintf(str, "%s%s", "SLE_frame_type: ", SLE_frame_type[i].name);
						printk("%s\n", str);
						break;
					}
				}

				//Check
#ifdef CONFIG_SOC_SERIES_FALCON2
				if (SLE_frame > 3 && SLE_frame != 8) {
					printk("Invalid parameter, unsupport\n");
					return -EINVAL;
				}
#endif
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_SYMBOL_RATE)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t SLE_symbol_rate;
				SLE_symbol_rate = out_data[pos - 1];
				BIT_Map_Item SLE_symbol_type[] = {
					{0x00, "1M symbol rate"},
					{0x01, "2M symbol rate"},
					{0x02, "4M symbol rate"},
				};

				for (uint8_t i=0; i<3; i++) {
					if (SLE_symbol_rate == SLE_symbol_type[i].val) {
						sprintf(str, "%s%s", "SLE_symbol_rate: ", SLE_symbol_type[i].name);
						printk("%s\n", str);
						break;
					}
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_CTRL_TYPE)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t SLE_control_inf;
				SLE_control_inf = out_data[pos - 1];
				BIT_Map_Item SLE_control_inf_type[] = {
					{0x01, "Control Information A1"},
					{0x02, "Control Information A2"},
					{0x03, "Control Information A3"},
					{0x04, "Control Information A4"},
					{0x05, "Control Information A5"},
					{0x06, "Control Information A6"},
					{0x07, "Control Information A7"},
					{0x11, "Control Information B1"},
					{0x12, "Control Information B2"},
					{0x13, "Control Information B3"},
					{0x14, "Control Information B4"},
					{0x15, "Control Information B5"},
				};

				for (uint8_t i=0; i<12; i++) {
					if (SLE_control_inf == SLE_control_inf_type[i].val) {
						sprintf(str, "%s%s", "SLE_control_inf_type: ", SLE_control_inf_type[i].name);
						printk("%s\n", str);
						break;
					}
				}

				//Check
				if (SLE_frame == 0x01 || SLE_frame == 0x02) {
					if (SLE_control_inf > 0x07) {
						printk("Invalid parameter, unsupport\n");
						return -EINVAL;
					}
				} else if (SLE_frame == 0x03 || SLE_frame == 0x04) {
					if (SLE_control_inf < 0x11) {
						printk("Invalid parameter, unsupport\n");
						return -EINVAL;
					}
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_MCS)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t SLE_MCS;
				SLE_MCS = out_data[pos - 1];
				typedef struct {
					uint8_t val;
					char *modulation;
					char *rate;
					char *efficiency;
				} SLE_MCS_Config;

				SLE_MCS_Config sle_mcs_table[] = {
					{0,  "BPSK", "1/4", "0.250"},
					{1,  "BPSK", "3/8", "0.375"},
					{2,  "QPSK", "1/4", "0.500"},
					{3,  "QPSK", "3/8", "0.750"},
					{4,  "QPSK", "1/2", "1.000"},
					{5,  "QPSK", "5/8", "1.250"},
					{6,  "QPSK", "3/4", "1.500"},
					{7,  "QPSK", "7/8", "1.750"},
					{8,  "QPSK", "1", "2.000"},
					{9,  "8PSK", "5/8", "1.875"},
					{10, "8PSK", "3/4", "2.250"},
					{11, "8PSK", "7/8", "2.625"},
					{12, "8PSK", "1", "3.000"}
				};

				for (uint8_t i=0; i<13; i++) {
					if (SLE_MCS == sle_mcs_table[i].val) {
						sprintf(str, "%s%s%s%s%s%s", "Modulation method: ", sle_mcs_table[i].modulation, "Coding rate: ", sle_mcs_table[i].rate, "Transmission efficiency: ", sle_mcs_table[i].efficiency);
						printk("%s\n", str);
						break;
					}
				}

				//Check
				if (SLE_frame < 0x02 || SLE_frame > 0x04) {
					printk("Invalid SLE_frame_type, unsupport SLE_MCS\n");
					return -EINVAL;
				}

				if (SLE_frame == 0x02) {
					if (SLE_MCS < 5 || SLE_MCS > 12) {
						printk("Invalid parameter, unsupport\n");
						return -EINVAL;
					}
				} else if (SLE_frame == 0x03) {
					if (SLE_MCS < 2 || SLE_MCS > 12) {
						printk("Invalid parameter, unsupport\n");
						return -EINVAL;
					}
				} else if (SLE_frame == 0x04) {
					if (SLE_MCS != 0 && SLE_MCS != 1) {
						printk("Invalid parameter, unsupport\n");
						return -EINVAL;
					}
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_N_PLD_PILOT)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t SLE_N_PLD_PILOT;
				SLE_N_PLD_PILOT = out_data[pos - 1];
				BIT_Map_Item SLE_N_PLD_PILOT_type[] = {
					{0, "Inserting non-paired frame symbols"},
					{1, "Insert a pilot symbol every 4 symbols"},
					{2, "Insert a pilot symbol every 8 symbols"},
					{3, "Insert a pilot symbol every 16 symbols"},
				};

				for (uint8_t i=0; i<4; i++) {
					if (SLE_N_PLD_PILOT == SLE_N_PLD_PILOT_type[i].val) {
						sprintf(str, "%s%s", "SLE_N_PLD_PILOT: ", SLE_N_PLD_PILOT_type[i].name);
						printk("%s\n", str);
						break;
					}
				}
			}

		}
		if (ppf_bits & (1 << PPF_BIT_SLE_CRC_TYPE)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t SLE_crc_type;
				SLE_crc_type = out_data[pos - 1];
				BIT_Map_Item SLE_crc_table[] = {
					{0, "24 bits"},
					{1, "32 bits"},
				};

				for (uint8_t i=0; i<2; i++) {
					if (SLE_crc_type == SLE_crc_table[i].val) {
						sprintf(str, "%s%s", "SLE_crc_type: ", SLE_crc_table[i].name);
						printk("%s\n", str);
						break;
					}
				}
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_CRC_SEED)) {
			memcpy(&out_data[pos], &ext_data[pos], 4); pos += 4;
			{
				uint32_t SLE_crc_seed = (uint32_t)out_data[pos - 1] << 24 | (uint32_t)out_data[pos - 2] << 16 | (uint32_t)out_data[pos - 3] << 8 | out_data[pos - 4];
				sprintf(str, "%s%s%x", "SLE_crc_seed: ", "0x", SLE_crc_seed);
				printk("%s\n", str);
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_M_SEQ)) {
			memcpy(&out_data[pos], &ext_data[pos], 1); pos += 1;
			{
				uint8_t SLE_M_sequence = out_data[pos - 1];
				sprintf(str, "%s%d", "SLE_M_sequence: ",  SLE_M_sequence);
				printk("%s\n", str);
			}
		}
		if (ppf_bits & (1 << PPF_BIT_SLE_PID)) {
			memcpy(&out_data[pos], &ext_data[pos], 3); pos += 3;
			{
				uint32_t SLE_PID = (uint32_t)out_data[pos - 1] << 16 | (uint32_t)out_data[pos - 2] << 8 | out_data[pos - 3];
				sprintf(str, "%s%s%x", "SLE_PID: ", "0x", SLE_PID);
				printk("%s\n", str);
			}
		}
	}
	printk("\n");

	return pos;
}

void phy_test_Encode(void)
{
	int ret;
	uint8_t data_pos = HCI_CMD_HDR_SIZE;
	uint8_t payload_len = 0;
	struct bt_hci_phy_test_cmd_common_hdr hdr;
	uint8_t out_data[255 + HCI_CMD_HDR_SIZE];
	memset(out_data, 0, sizeof(out_data));

	out_data[0] = HCI_CMD_PHY_TEST_MODE;
	out_data[1] = 0xfc;

	ret = HDR_Encode(&hdr, &ext_hdr_data);
	memcpy(&out_data[data_pos], &hdr, ret);
	payload_len += ret;
	data_pos += ret;

	if (hdr.action == PHY_TEST_ACT_STOP) {
		out_data[2] = payload_len;
		btdrv_send(HCI_CMD, out_data, payload_len + HCI_CMD_HDR_SIZE);
	} else {
		uint8_t tmp_pos;
		uint8_t evt_pdu_byte = 0;
		EPPF_Encoded eppf_encoded;
		memset(&eppf_encoded, 0, sizeof(EPPF_Encoded));

		tmp_pos = data_pos++;
		ret = EPPF_Encode(&eppf_config, &eppf_encoded, &evt_pdu_byte);
		memcpy(&out_data[data_pos], &eppf_encoded.bytes, sizeof(eppf_encoded.bytes));
		payload_len += ret;
		data_pos += ret;

		out_data[tmp_pos] = evt_pdu_byte;
		payload_len++;

		PPF_Encoded ppf_encoded;
		memset(&ppf_encoded, 0, sizeof(PPF_Encoded));

		ret = PPF_Encode(&ppf_config, &ppf_encoded);
		memcpy(&out_data[data_pos], &ppf_encoded, ret);
		payload_len += ret;
		data_pos += ret;

		ret = Payload_Encode(ext_data, &out_data[data_pos], &ppf_encoded);
		if (ret < 0)
			return;

		payload_len += ret;
		data_pos += ret;

		out_data[2] = payload_len;
		btdrv_send(HCI_CMD, out_data, payload_len + HCI_CMD_HDR_SIZE);
	}
}

static int acts_dec2int(char *dec_str, uint32_t *dst, int size)
{
	int i;
	uint32_t val = 0;

	for (i=0; i<size; i++) {
		if(dec_str[i] == 0) {
			break;
		}
		if (dec_str[i] < 0x30 || dec_str[i] > 0x39) {
			return -EINVAL;
		}

		val = (val * 10) + (dec_str[i] - 0x30);
	}

	if (val > 255) {
		return -EINVAL;
	}

	*dst = val;
	return 0;
}

static int acts_phy_test_property_get(const char *name, uint8_t *value)
{
	int ret;
	uint8_t str_value[5];
	uint32_t int_value;

	memset(str_value, 0, sizeof(str_value));
	ret = nvram_config_get(name, str_value, (sizeof(str_value) - 1));
	printk("nvram get: %d %s, %s\n", ret, name, str_value);
	if (ret <= 0) {
		return -ENXIO;
	}

	ret = acts_dec2int(str_value, &int_value, ret);
	if (ret < 0) {
		return -ENXIO;
	}

	*value = (uint8_t)int_value;
	return 0;
}

static uint8_t bt_phy_test_set_bt_drv_param(void)
{
	int ret;
	btdrv_init_param_t param;
	memset(&param, 0, sizeof(param));

	if (acts_phy_test_property_get(CFG_BT_CAP, &param.hosc_capacity) == 0) {
		param.set_hosc_cap = 1;
#ifdef CONFIG_BT_QC_TEST
		param.hosc_capacity = 0;		/* QC BQB cap 0 */
#endif
	}

	if (acts_phy_test_property_get(CFG_BR_POW, &param.bt_max_rf_tx_power) == 0) {
		param.set_max_rf_power = 1;
	}
	
	if (acts_phy_test_property_get(CFG_LE_POW, &param.ble_rf_tx_power) == 0) {
		param.set_ble_rf_power = 1;
	}

	if (acts_phy_test_property_get(CFG_BT_DEBUG_LOG, &param.btc_debug_log)) {
		param.btc_debug_log = 2;
	}

	if (acts_phy_test_property_get(CFG_BT_DEBUG_SIGNAL, &param.btc_debug_signal)) {
		param.btc_debug_signal = 0;
	}

	if (acts_phy_test_property_get(CFG_BT_MAIN_CORE, &param.btc_main_core)) {
		param.btc_main_core = 0;
	}

#ifdef CONFIG_BT_DUAL_CORE_SUPPORT
	acts_phy_test_property_get(CFG_BT_DUAL, &param.btc_dual_btcore);
#endif
	acts_phy_test_property_get(CFG_BTC0_MODE, &param.btc0_work_mode);
	acts_phy_test_property_get(CFG_BTC1_MODE, &param.btc1_work_mode);
	btdrv_set_init_param(&param);

	ret = btdrv_init((btdrv_hci_cb_t *)&cb);
	if (ret) {
		printk("HCI driver open failed (%d)", ret);
		return ret;
	}

	return 0;
}

int main(void)
{
	sys_write32(sys_read32(WD_CTL) & ~(1 << 4), WD_CTL);

	/* 初始化蓝牙驱动 */
	bt_phy_test_set_bt_drv_param();
	k_sleep(K_SECONDS(1));

	while (1) {
		k_sleep(K_SECONDS(1));
	}

	return 0;
}
