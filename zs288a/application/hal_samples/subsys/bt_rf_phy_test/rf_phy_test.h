#ifndef RF_PHY_TEST_H
#define RF_PHY_TEST_H


#include <zephyr/types.h>
#include <zephyr/sys/util.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <zephyr/kernel.h>

#define HCI_EVT_PHY_TEST_RESULT 0x26
#define HCI_CMD_PHY_TEST_MODE 0x9d

enum {
	PHY_TEST_ACT_STOP,
	PHY_TEST_ACT_TX,
	PHY_TEST_ACT_RX,
};

typedef enum {
	BAND_2400MHZ,
	BAND_5100MHZ,
	BAND_5800MHZ,
	BAND_UNKNOWN
} RF_Band;

typedef enum {
	PHY_UNKNOWN = 0,
	PHY_LE_1M = 0x01,
	PHY_LE_2M = 0x02,
	PHY_LE_CODED_S8 = 0x03,
	PHY_LE_CODED_S2 = 0x04,
	PHY_LE_HDT = 0x05,
	PHY_AHDR4 = 0x20,
	PHY_AHDR6 = 0x21,
	PHY_AHDR4L = 0x22,
	PHY_AHDR4L_MINI = 0x23,
	PHY_SLE = 0x80
} PHY_Type;

typedef enum {
    PAYLOAD_UNKNOWN = 0xFF,
    PAYLOAD_PRBS9 = 0x00,
    PAYLOAD_0F_REPEAT = 0x01,
    PAYLOAD_55_REPEAT = 0x02,
    PAYLOAD_PRBS15 = 0x03,
    PAYLOAD_FF_REPEAT = 0x04,
    PAYLOAD_00_REPEAT = 0x05,
    PAYLOAD_F0_REPEAT = 0x06,
    PAYLOAD_AA_REPEAT = 0x07
} Payload_Type;

typedef enum {
	PPF_PHY_LE_1M_2M_CODED_AHDR,
	PPF_PHY_LE_HDT,
	PPF_PHY_SLE,
	PPF_PHY_UNKNOWN
} PPF_PHY_Type;

typedef enum {
    REPORT_STATUS_LAST = 0,
    REPORT_STATUS_MORE = 1,
    REPORT_STATUS_RX_TIMEOUT = 0x80,
    REPORT_STATUS_TX_OVER = 0xff,
} ReportStatus;

typedef enum {
	CORE_IDX_MAIN = 0,
	CORE_IDX_AUX  = 1
} CoreIdx;

typedef enum {
	EPPF_BIT_LAST_FLAGS 	 = 0,
	EPPF_BIT_RECEIVE_STATUS  = 1,
	EPPF_BIT_RSSI			 = 2,
	EPPF_BIT_ERROR_BIT_COUNT = 3,
	EPPF_BIT_ECC_RESULT 	 = 4,
	EPPF_BIT_SNR			 = 5,
	EPPF_BIT_HDT_ACK_RESULT  = 6,
} EPPF_Bit_Index;

typedef enum {
	PPF_BIT_LAST_FLAGS		= 0,
	PPF_BIT_TX_POWER		= 1,
	PPF_BIT_TX_PDU_COUNT	= 2,
	PPF_BIT_RX_TIMEOUT		= 3,
	PPF_BIT_WHITEN			= 4,
	PPF_BIT_ECC 			= 5,
	PPF_BIT_EC				= 6,
	PPF_BIT_SS_AA			= 7,
	PPF_BIT_DUAL_BTCORE 	= 9,
	// LE 1M/2M/Coded/AHDR
	PPF_BIT_PDU_AA			= 12,
	PPF_BIT_AHDR_CONV		= 13,
	// LE HDT PHY
	PPF_BIT_HDT_SNR_SWITCH	= 12,
	PPF_BIT_HDT_RATE_IND	= 13,
	PPF_BIT_HDT_PFI_FORMAT	= 14,
	PPF_BIT_HDT_PHY_INT 	= 15,
	PPF_BIT_HDT_NUM_BLOCKS	= 17,
	PPF_BIT_HDT_BLOCK_SIZE	= 18,
	PPF_BIT_HDT_FINAL_SIZE	= 19,
	// SLE
	PPF_BIT_SLE_FRAME_TYPE	= 12,
	PPF_BIT_SLE_SYMBOL_RATE = 13,
	PPF_BIT_SLE_CTRL_TYPE	= 14,
	PPF_BIT_SLE_MCS 		= 15,
	PPF_BIT_SLE_N_PLD_PILOT = 17,
	PPF_BIT_SLE_CRC_TYPE	= 18,
	PPF_BIT_SLE_CRC_SEED	= 19,
	PPF_BIT_SLE_M_SEQ		= 20,
	PPF_BIT_SLE_PID 		= 21,
} PPF_Bit_Index;

typedef enum {
	RECEIVE_BIT_SYNC_SUCCESS	  = 0,
	RECEIVE_BIT_HEADER_SUCCESS	= 1,
	RECEIVE_BIT_CRC_CAL_SUCCESS 		   = 2,
	RECEIVE_BIT_MIC_CAL_SUCCE = 3,
	RECEIVE_BIT_EC_DECODE_SUCCESS	   = 4,
} Receive_Bit_Index;

typedef enum {
	ECCRESULT_BIT_ENABLE	  = 0,
	ECCRESULT_BIT_TRIGGER  = 1,
	ECCRESULT_BIT_CORRECT			 = 2,
	ECCRESULT_BIT_SYMBOL_COUNT		= 4,
} ECCResult_Bit_Index;


typedef struct {
	uint8_t last_flags      : 1;
	uint8_t receive_status  : 1;
	uint8_t rssi            : 1;
	uint8_t error_bits_count: 1;
	uint8_t ecc_result      : 1;
	uint8_t snr             : 1;
	uint8_t hdt_pfi1_block  : 1;
	uint8_t rfu             : 1;
} RPPF_BitField;

typedef struct {
	uint8_t sync_success     : 1;
	uint8_t header_success   : 1;
	uint8_t crc_success      : 1;
	uint8_t mic_success      : 1;
	uint8_t ec_decode_success:1;
	uint8_t rfu              : 3;
} ReceiveStatus;

typedef struct {
	uint8_t ecc_enable      : 1;
	uint8_t ecc_trigger     : 1;
	uint8_t ecc_correct_ok  : 1;
	uint8_t rfu        : 1;
	uint8_t correct_symbol  : 4;
} ECCResult;

typedef struct {
    ReceiveStatus receive_status;
    int8_t rssi;
    uint16_t error_bits_count;
    ECCResult ecc_result;
    uint8_t snr;
    uint16_t hdt_block_ack[4];
} PDUReport;

typedef struct {
    uint8_t report_status;
    uint8_t report_count;
    uint16_t expected_pdu_bits;
    uint8_t core_idx;
    uint16_t channel;
    uint8_t retransmit_count;
    RPPF_BitField rppf;
    uint8_t hdt_pfi1_block_count[4];
    PDUReport* pdu_reports;
} RXTestReport;

typedef struct {
	RF_Band band;
	uint16_t f_band_low;
	uint16_t n_offset;
	uint16_t n_min;
	uint16_t n_max;
} __packed RF_Band_Param;

typedef struct {
	uint8_t val;
	PHY_Type phy_type;
	const char* name;
	PPF_PHY_Type ppf_phy_type;
} __packed PHY_Map_Item;

typedef struct {
    uint8_t val;
    const char* name;
} __packed BIT_Map_Item;

typedef struct {
	uint8_t receive_status:1;
	uint8_t rssi:1;
	uint8_t error_bit_count:1;
	uint8_t ecc_result:1;
	uint8_t snr:1;
	uint8_t hdt_ack_result:1;
} __packed EPPF_Config;

typedef struct {
	uint8_t bytes[1];
	uint8_t len;
} __packed EPPF_Encoded;

typedef struct {
    PPF_PHY_Type phy_type;
    uint8_t tx_power_present:1;
    uint8_t tx_pdu_count_present:1;
    uint8_t rx_timeout_present:1;
    uint8_t whiten_enable:1;
    uint8_t ecc_enable:1;
    uint8_t ec_enable:1;
    uint8_t ss_aa_present:1;
    union {
        struct {
            uint8_t dual_btcore_enable:1;
            uint8_t pdu_aa_present:1;
            uint8_t ahdr_conv_present:1;
        } __packed le_1m_2m_coded_ahdr;
        struct {
            uint8_t hdt_snr_switch:1;
            uint8_t hdt_rate_ind_present:1;
            uint8_t hdt_pfi_config:1;
            uint8_t hdt_phy_int_present:1;
            uint8_t hdt_num_blocks_present:1;
            uint8_t hdt_block_size_present:1;
            uint8_t hdt_final_size_present:1;
        } __packed le_hdt;
        struct {
            uint8_t dual_btcore_enable:1;
            uint8_t sle_frame_type_present:1;
            uint8_t sle_symbol_rate_present:1;
            uint8_t sle_ctrl_type_present:1;
            uint8_t sle_mcs_present:1;
            uint8_t sle_n_pld_pilot_present:1;
            uint8_t sle_crc_type_present:1;
            uint8_t sle_crc_seed_present:1;
            uint8_t sle_m_seq_present:1;
            uint8_t sle_pid_present:1;
        } __packed sle;
    } phy_specific;
} PPF_Config;

typedef struct {
    uint8_t bytes[4];
    uint8_t len;
} __packed PPF_Encoded;

typedef struct {
	uint8_t phy;
	uint8_t ecc_mode;
	uint16_t aux_channel;
	union {
		struct {
			uint8_t ahdr_conv_code;
		} __packed le_default;
		struct {
			uint8_t sle_frame_type;
			uint8_t sle_mcs;
			uint8_t sle_symbol_rate;
		} __packed le_sle;
	} phy_specific;
	uint16_t data_len;
} User_Config;

struct bt_hci_phy_test_cmd_common_hdr {
	uint8_t action;
	uint16_t channel;
	uint8_t phy;
	uint16_t test_tifs;
	uint8_t retransmit_count;
	uint16_t length;
	uint8_t pkt_type;
}__packed;

#endif
