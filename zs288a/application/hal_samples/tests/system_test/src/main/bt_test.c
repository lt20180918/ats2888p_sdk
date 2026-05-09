
#include <zephyr/types.h>
#include <zephyr/sys/util.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <drivers/nvram_config.h>
#include <drivers/bluetooth/bt_drv.h>
#include <soc_regs.h>
#include <drivers/hrtimer.h>
#include <soc_pm.h>

#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>

/*
 * 实现前提：蓝牙核以及驱动层均已就绪
 * 实现目标：不依赖协议栈，通过使用HCI命令，以BR或LE方式实现两块板子的连接（MAC地址或设备名称）
 *   建立连接之后，实现两块板子以HCI ACL形式同时收发固定数据，并对数据进行校验
 * 通过写NVRAM存储值的方式确定设备的主从关系

 * 1.整理蓝牙启动所需的HCI命令，在启动时依次下发，当前只需要下发HCI RESET，其余使用默认值即可
 * 2.检查NVRAM存储值确定主从流程
 * 3.整理建立BR/LE的主从流程所需的HCI命令，建立时依次下发
 * 4.建立连接后发送数据并校验接收数据
*/

enum{
	METHOD_BR,
	METHOD_LE,
	METHOD_MAX,
};

enum{
	ROLE_MASTER,
	ROLE_SLAVE,
};
	
enum{
	PHY_1M = BIT(0),
	PHY_2M = BIT(1),
	PHY_CODED = BIT(2),
};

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
//#define CONFIG_AUTO_RECONNECT 1
//#define CONFIG_AUTO_SWITCH_MODE 1
#define CONFIG_BT_RF_E_GUN_TEST 1

struct k_sem bt_olt_wakeup_sem;
struct hrtimer olt_hrtimer;
#ifdef CONFIG_BT_RF_E_GUN_TEST
static struct k_work olt_work;
#endif

#define OLT_WORK_INTERVAL_MS    (10)
#define OLT_E_GUN_INTERVAL_MS    (1*1000)
#define OLT_AUTO_SWITCH_MODE_INTERVAL_MS    (3*1000)
#define OLT_AUTO_RECONNECT_INTERVAL_MS    (60*1000)

#define OLT_DATA_SIZE (251)

#ifdef CONFIG_BT_CTRL_3M
#define OLT_BR_DATA_SIZE (1021)
#else
#define OLT_BR_DATA_SIZE (679)
#endif

#define OLT_HEAD_SIZE (HCI_ACL_HDR_SIZE)

#define OLT_BR_SYNC_DATA_SIZE (60)
#define OLT_SYNC_HEAD_SIZE (HCI_SCO_HDR_SIZE)

struct bt_acts_test{
	struct k_work_delayable acts_work;
	bool work_busy;
	uint16_t handle;
	uint8_t rx_type;
	uint8_t mode;
	uint8_t role;
	uint8_t acl_test;
	uint8_t phy;
	uint16_t pkt_type;
	uint16_t pkt_len;
	uint8_t tx_data[OLT_BR_DATA_SIZE + OLT_HEAD_SIZE];
	uint8_t rx_data[OLT_BR_DATA_SIZE + OLT_HEAD_SIZE];
	uint8_t sync_tx_data[OLT_BR_SYNC_DATA_SIZE + OLT_SYNC_HEAD_SIZE];
} bt_acts_info;

typedef struct {
	uint8_t phy;
	uint8_t len;
	uint8_t type;
	const char *name;
} __packed LE_Map_Item;

typedef struct {
	uint16_t len;
	const char *name;
} __packed BR_Map_Item;
struct bt_hci_cp_acts_vs_read_bt_clock {
	uint16_t handle;
} __packed;

struct bt_hci_rp_acts_vs_read_bt_clock {
	uint8_t  status;
	uint32_t bt_clk;
	uint16_t bt_intraslot;
} __packed;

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

enum {
	PHY_2M_SHORT_LEN,
	PHY_2M_LONG_LEN,
	PHY_1M_SHORT_LEN,
	PHY_1M_LONG_LEN,
	PHY_CODED_SHORT_LEN,
	PHY_CODED_LONG_LEN,
};

enum {
	BR_DM1 = 17,
	BR_DM3 = 121,
	BR_DM5 = 224,
	BR_DH1 = 27,
	BR_2DH1 = 54,
	BR_3DH1 = 83,
	BR_DH3 = 183,
	BR_2DH3 = 367,
	BR_3DH3 = 552,
	BR_DH5 = 339,
	BR_2DH5 = 679,
	BR_3DH5 = 1021,
};

enum {
	LE_SHORT = 27,
	LE_LONG = 251,
};

enum {
	LOW,
	HIGH
};

#define BT_DM (BIT(3) | BIT(10) | BIT(14))
#define BT_DH1 (BIT(4))
#define BT_DH3 (BIT(11))
#define BT_DH5 (BIT(15))

#define BT_ACL_START_NO_FLUSH           0x00
#define BT_ACL_CONT                     0x01
#define BT_ACL_START                    0x02
#define BT_ACL_COMPLETE                 0x03

/** Bluetooth LE Device Address */
typedef struct {
	uint8_t type;
	uint8_t val[6];
} acts_addr_le_t;

int start_connect(bool method, uint8_t *mac, uint8_t type, uint8_t *name);
void acts_le_start_connect(uint8_t *mac, uint8_t type);
void acts_set_scan_enable(bool enable);

/* 提供外部修改接口 */
uint8_t default_mac[6] ={0xb3,0xa3,0x12,0xfd,0x4e,0xf4}; //"f44efd12a3b3";
acts_addr_le_t default_le_mac;

/* HCI */
uint8_t hci_reset[3] = {0x03, 0x0c, 0x00};
uint8_t hci_read_bd_addr[3] = {0x09, 0x10, 0x00};
uint8_t hci_scan_enable[4] = {0x1a, 0x0c, 0x01, 0x02};
uint8_t hci_scan_disable[4] = {0x1a, 0x0c, 0x01, 0x00};
uint8_t hci_event_mask[11] = {0x01, 0x0c, 0x08, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
uint8_t hci_event_filter[6] = {0x05, 0x0c, 0x03, 0x02, 0x00, 0x02};
uint8_t hci_sync_flow_ctrl[4] = {0x2f, 0x0c, 0x01, 0x01};
uint8_t hci_create_connect[16];
uint8_t hci_accpet_connect[10];
uint8_t hci_disconnect[6];

uint8_t hci_set_adv_param[18];
uint8_t hci_le_event_mask[11] = {0x01, 0x20, 0x08, 0x9e, 0x0b, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
uint8_t hci_le_adv_enable[4] = {0x0a, 0x20, 0x01, 0x01};
uint8_t hci_le_set_scan_param[10];
uint8_t hci_le_scan_enable[5] = {0x0c, 0x20, 0x02, 0x01, 0x00};
uint8_t hci_le_start_connect[28];
uint8_t hci_le_set_phys[10];

#define HCI_EVT_CONNECT_COMPLETE 0x03
#define HCI_EVT_CONNECT_REQUEST 0x04
#define HCI_EVT_DISCONNECT_COMPLETE 0x05
#define HCI_EVT_COMPLETE 0x0e
#define HCI_EVT_STATUS 0x0f
#define HCI_EVT_NUMBER_OF_COMPLETE_PACKETS 0x13
#define HCI_EVT_SYNC_CONNECTION_COMPLETE 0x2c

#define HCI_Vendor_Event 0xff
#define HCI_LE_Meta_Event 0x3e
#define HCI_LE_Connection_Complete 0x01
#define HCI_LE_Advertising_Report 0x02
#define HCI_LE_Enhanced_Connection_Complete 0x0a
#define HCI_LE_PHY_Update_Complete 0x0c
#define HCI_LE_Set_Data_Length 0x22
#define HCI_LE_Read_Maximum_Data_Length 0x2f


#define BT_HCI_EVT_VS_READ_BB_REG_REPORT 0x80
#define BT_HCI_EVT_VS_READ_RF_REG_REPORT 0x81

#ifdef CONFIG_BT_RF_E_GUN_TEST
#define CONFIG_GPIO_PIN2NAME(x)     ((x) < 32) ? DEVICE_DT_NAME(DT_NODELABEL(gpio0)) : \
                                    ((x) < 64) ? DEVICE_DT_NAME(DT_NODELABEL(gpio1)) :  \
                                    ((x) < 96) ? DEVICE_DT_NAME(DT_NODELABEL(gpio2)) : \
                                    DEVICE_DT_NAME(DT_NODELABEL(gpio3))

static uint32_t recv_pkt = 0;

static void acts_set_gpio_level(uint8_t pin_num, uint8_t level)
{
    const struct device *op_dev = NULL;
	op_dev = device_get_binding(CONFIG_GPIO_PIN2NAME(pin_num));
	gpio_pin_configure(op_dev, pin_num, GPIO_OUTPUT_ACTIVE);
	gpio_pin_set(op_dev, (pin_num) % 32, level);
}
#endif

static void acts_addr(uint8_t *dst, uint8_t *src, uint8_t len)
{
	for(uint8_t i=0; i<len; i++)
	{
		dst[i] = src[len - 1 - i];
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

static int acts_property_get(const char *name, uint8_t *value)
{
	int ret;
	uint8_t str_value[5];
	uint32_t int_value;

	memset(str_value, 0, sizeof(str_value));
	ret = nvram_config_get(name, str_value, (sizeof(str_value) - 1));
	printk("nvram get: %d, %s, %s\n", ret, name, str_value);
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


static int acts_int2dec(char *dec_str, uint32_t src_int)
{
	uint8_t high,low;

	if(src_int >= 0x100) {
		return -EINVAL;
	}

	high = src_int >> 4;
	if(high > 9) {
		return -EINVAL;
	}

	low = src_int & 0xF;
	if(low > 9) {
		return -EINVAL;
	}

	if(high != 0) {
		dec_str[0] = high + '0';
		dec_str[1] = low + '0';	
	} else {
		dec_str[0] = low + '0';
	}
	
	printk("int2str: %s\n", dec_str);
	
	return 0;
}


 int acts_property_set(const char *name, uint8_t value)
{
	int ret;
	uint8_t str_value[5];

	memset(str_value, 0, sizeof(str_value));

	ret = acts_int2dec(str_value, value);
	if (ret < 0) {
		return -ENXIO;
	}

	ret = nvram_config_set(name, str_value, (sizeof(str_value) - 1));
	if (ret < 0) {
		return -ENXIO;
	}

	return 0;
}


int acts_set_bt_acts_info(char *role, char *mode, char *phy)
{
	int ret;
	ret = nvram_config_set_factory("BT_SAMPLE_ROLE", role, 1);
	if (ret)
	{
		printk("set BT_SAMPLE_ROLE fail, need to set again\n");
		return -1;
	}

	ret = nvram_config_set_factory("BT_SAMPLE_TEST_MODE", mode, 1);
	if (ret)
	{
		printk("set BT_SAMPLE_TEST_MODE fail, need to set again\n");
		return -1;
	}

	ret = nvram_config_set_factory("BT_SAMPLE_TEST_PHY", phy, 1);
	if (ret)
	{
		printk("set BT_SAMPLE_TEST_PHY fail, need to set again\n");
		return -1;
	}

	printk("info: current bt role is %s mode %s phy %s\n", role, mode, phy);
	return 0;
}

void acts_set_target_addrs(uint8_t *mac)
{
	memcpy(default_mac, mac, sizeof(default_mac));
}

//switch to new test mode/test phy/test pkt_type
#ifdef CONFIG_AUTO_SWITCH_MODE
static bool acts_switch(void)
{
	uint32_t key = irq_lock();

	uint8_t i;
	int ret;
	bool flag = false;
	uint8_t mode;
	mode = bt_acts_info.mode;

	if (mode == METHOD_BR) {
		BR_Map_Item br_map[] = {
			{BR_DM1,  "BR_DM1"},
			{BR_DM3,  "BR_DM3"},
			{BR_DM5,  "BR_DM5"},
			{BR_DH1,  "BR_DH1"},
			{BR_2DH1, "BR_2DH1"},
			{BR_3DH1, "BR_3DH1"},
			{BR_DH3,  "BR_DH3"},
			{BR_2DH3, "BR_2DH3"},
			{BR_3DH3, "BR_3DH3"},
			{BR_DH5,  "BR_DH5"},
			{BR_2DH5, "BR_2DH5"},
			{BR_3DH5, "BR_3DH5"},
		};

		for (i=0; i<12; i++) {
			if (bt_acts_info.pkt_len == br_map[i].len) {
				printk("current test case: mode: BR, %s\n", br_map[i].name);
			}
		}

		switch(bt_acts_info.pkt_len) {
			case BR_DM1:
				bt_acts_info.pkt_len = BR_DM3;
			break;
			case BR_DM3:
				bt_acts_info.pkt_len = BR_DM5;
			break;
			case BR_DM5:
				bt_acts_info.pkt_len = BR_DH1;
				bt_acts_info.pkt_type = BT_DH1;
			break;
			case BR_DH1:
				bt_acts_info.pkt_len = BR_2DH1;
			break;
			case BR_2DH1:
			#ifdef CONFIG_BT_CTRL_3M
					bt_acts_info.pkt_len = BR_3DH1;
			#else
					bt_acts_info.pkt_len = BR_DH3;
					bt_acts_info.pkt_type = BT_DH3;
			#endif
			break;
			case BR_DH3:
				bt_acts_info.pkt_len = BR_2DH3;
			break;
			case BR_2DH3:
			#ifdef CONFIG_BT_CTRL_3M
					bt_acts_info.pkt_len = BR_3DH3;
			#else
					bt_acts_info.pkt_len = BR_DH5;
					bt_acts_info.pkt_type = BT_DH5;
			#endif
			break;
			case BR_DH5:
				bt_acts_info.pkt_len = BR_2DH5;
			break;
			case BR_2DH5:
			#ifdef CONFIG_BT_CTRL_3M
					bt_acts_info.pkt_len = BR_3DH5;
			#else
					flag = true;
					printk("BR TEST OVER\n");
			#endif
			break;
#ifdef CONFIG_BT_CTRL_3M
			case BR_3DH1:
				bt_acts_info.pkt_len = BR_DH3;
				bt_acts_info.pkt_type = BT_DH3;
			break;
			case BR_3DH3:
				bt_acts_info.pkt_len = BR_DH5;
				bt_acts_info.pkt_type = BT_DH5;
			break;
			case BR_3DH5:
				flag = true;
				printk("BR TEST OVER\n");
			break;
#endif
			default:
				printk("invalid packet\n");
			break;
		}

		for (i=0; i<12; i++) {
			if (bt_acts_info.pkt_len == br_map[i].len) {
				printk("next test case: mode: BR, %s\n", br_map[i].name);
			}
		}
	}

	if(mode == METHOD_LE) {
		LE_Map_Item le_map[] = {
			{PHY_1M,	LE_SHORT, PHY_1M_SHORT_LEN,    "PHY_1M_SHORT_LEN"},
			{PHY_1M,	LE_LONG,  PHY_1M_LONG_LEN,	   "PHY_1M_LONG_LEN"},
			{PHY_2M,	LE_SHORT, PHY_2M_SHORT_LEN,    "PHY_2M_SHORT_LEN"},
			{PHY_2M,	LE_LONG,  PHY_2M_LONG_LEN,	   "PHY_2M_LONG_LEN"},
			{PHY_CODED, LE_SHORT, PHY_CODED_SHORT_LEN, "PHY_CODED_SHORT_LEN"},
			{PHY_CODED, LE_LONG,  PHY_CODED_LONG_LEN,  "PHY_CODED_LONG_LEN"},
		};
		static uint8_t le_phy_len_type;

		for (i=0; i<6; i++) {
			if (bt_acts_info.phy == le_map[i].phy && bt_acts_info.pkt_len == le_map[i].len) {
				le_phy_len_type = le_map[i].type;
				printk("current test case: mode: LE, %s\n", le_map[i].name);
			}
		}

		switch (le_phy_len_type) {
			case PHY_1M_SHORT_LEN:
				bt_acts_info.phy = PHY_1M;
				bt_acts_info.pkt_len = LE_LONG;
			break;
			case PHY_1M_LONG_LEN:
				bt_acts_info.phy = PHY_2M;
				bt_acts_info.pkt_len = LE_SHORT;
			break;
			case PHY_2M_SHORT_LEN:
				bt_acts_info.phy = PHY_2M;
				bt_acts_info.pkt_len = LE_LONG;
			break;
			case PHY_2M_LONG_LEN:
				bt_acts_info.phy = PHY_CODED;
				bt_acts_info.pkt_len = LE_SHORT;
			break;
			case PHY_CODED_SHORT_LEN:
				bt_acts_info.phy = PHY_CODED;
				bt_acts_info.pkt_len = LE_LONG;
			break;
			case PHY_CODED_LONG_LEN:
				flag = true;
				printk("LE TEST OVER\n");
			break;
			default:
				printk("invalid packet\n");
			break;
		}
		
		for (i=0; i<6; i++) {
			if (bt_acts_info.phy == le_map[i].phy && bt_acts_info.pkt_len == le_map[i].len) {
				printk("next test case: mode: LE, %s\n", le_map[i].name);
			}
		}
	}

	if (!flag) {
		irq_unlock(key);
		return flag;
	}

	mode++;
	if(mode >= METHOD_MAX) {
		mode = METHOD_BR;
	}

	ret = acts_property_set("BT_SAMPLE_TEST_MODE", mode);
	if(ret < 0) {
		printk("set bt sample test mode to %d Fail!\n", mode);
	} else {
		printk("set bt sample test mode to %d OK!\n", mode);
	}

	irq_unlock(key);
	return flag;
}
#else
static bool acts_switch(void)
{
	return 0;
}
#endif

static void acts_disconnect_handle(void)
{
	printk("disconnecting\n");
	if (bt_acts_info.work_busy)
		k_work_cancel_delayable(&bt_acts_info.acts_work);

	bt_acts_info.handle = 0;
	bt_acts_info.work_busy = false;
	k_sem_give(&bt_olt_wakeup_sem);
	hrtimer_stop(&olt_hrtimer);

	k_sleep(K_MSEC(50));
#ifdef CONFIG_AUTO_RECONNECT
	if (bt_acts_info.role == ROLE_MASTER)
		acts_disconnect(bt_acts_info.handle);
#endif
}

void acts_work_cb(struct k_work *work)
{
#ifdef CONFIG_AUTO_RECONNECT
	static uint8_t stop_cnt = 0;
#endif
	uint16_t len;
	/* ACL DATA: handle(2) + total_len(2) + l2cap_len(2) + channel_id(2) */
	len = bt_acts_info.pkt_len + OLT_HEAD_SIZE;
	bt_acts_info.work_busy = true;


	btdrv_send(HCI_ACL, bt_acts_info.tx_data, len);
	k_work_reschedule(&bt_acts_info.acts_work, K_MSEC(OLT_WORK_INTERVAL_MS));

	printk("acl sending ...\n");
#ifdef CONFIG_AUTO_RECONNECT
	stop_cnt++;
	if (stop_cnt == 30)
	{
		acts_disconnect_handle();
		stop_cnt = 0;
	}
#endif
}

void acts_init_data(uint8_t *buf)
{
	uint16_t i;
	uint16_t len;

	len = bt_acts_info.pkt_len;

	memset(bt_acts_info.tx_data, 0, sizeof(bt_acts_info.tx_data));
	bt_acts_info.tx_data[0] = buf[3];
	bt_acts_info.tx_data[1] = buf[4];
	bt_acts_info.tx_data[2] = (len & 0xff);
	bt_acts_info.tx_data[3] = (len & 0xff00) >> 8;
	bt_acts_info.tx_data[4] = (len - 2) & 0xff;
	bt_acts_info.tx_data[5] = ((len - 2) & 0xff00) >> 8;

	for(i=0; i<(len-2); i++)
		bt_acts_info.tx_data[i + OLT_HEAD_SIZE + 2] = i;
}

void acts_sync_work_cb(struct k_work *work)
{
	static uint8_t stop_cnt = 0;
	uint16_t len;
	/* SYNC DATA: handle(bit[0:11]) + pkg_flag(bit[12:13]) + rfu(bit[14:15]) + total_len(1) */
	len = OLT_BR_SYNC_DATA_SIZE + OLT_SYNC_HEAD_SIZE;
	bt_acts_info.work_busy = true;

	btdrv_send(HCI_SCO, bt_acts_info.sync_tx_data, len);

	k_work_reschedule(&bt_acts_info.acts_work, K_USEC(7500));
	stop_cnt++;
	if (stop_cnt == 100)
	{
		printk("sending ...\n");
		stop_cnt = 0;
	}
}

void acts_init_sync_data(uint8_t *buf)
{
	uint16_t i;
	uint8_t len;

	len = OLT_BR_SYNC_DATA_SIZE;

	memset(bt_acts_info.sync_tx_data, 0, sizeof(bt_acts_info.sync_tx_data));
	/* The Host shall set the Packet_Status_Flag bits to 0b00. */
	bt_acts_info.tx_data[0] = buf[3];
	bt_acts_info.tx_data[1] = buf[4];
	bt_acts_info.tx_data[2] = len;

	for(i=0; i<(sizeof(bt_acts_info.sync_tx_data) - OLT_SYNC_HEAD_SIZE); i++)
		bt_acts_info.tx_data[i + OLT_SYNC_HEAD_SIZE] = i;
}

void acts_send_data(void)
{
	printk(
"ready send data\n");
	/* 数据格式：HCI ACL + 固定数据 + 间隔1s 1KB */
	k_work_reschedule(&bt_acts_info.acts_work, K_SECONDS(1));
}

static int bt_acts_sync_handle(uint8_t *buf, uint16_t len)
{
	return 0;
}

static int bt_acts_acl_handle(uint8_t *buf, uint16_t len)
{
#if 1
	uint16_t handle;
	handle = (buf[0] | ((uint16_t)buf[1] << 8)) & BIT_MASK(12);
	/* LE Slave找不到适合的时间点开启发送数据，暂时放在这里 */
	if (!bt_acts_info.work_busy && bt_acts_info.role == ROLE_SLAVE) {
		if (handle >= 0x600 && handle < 0x700) {
			if (handle == bt_acts_info.handle) {
				bt_acts_info.work_busy = true;
				printk("ready send data\n");
				k_work_reschedule(&bt_acts_info.acts_work, K_MSEC(1));
			}
		}
	}
#endif

#ifdef CONFIG_BT_RF_E_GUN_TEST
	recv_pkt++;
#endif
	if ((len - OLT_HEAD_SIZE )!= bt_acts_info.pkt_len) {
		printk("recv invalid len %d (%d)\n", len, bt_acts_info.pkt_len);
		return -EINVAL;
	}

	if (memcmp(&bt_acts_info.tx_data[OLT_HEAD_SIZE], &buf[OLT_HEAD_SIZE], len - (OLT_HEAD_SIZE) )) {
		hrtimer_stop(&olt_hrtimer);
		k_work_cancel_delayable(&bt_acts_info.acts_work);
		printk("method %d pkt_len %d pkt_type %x\n", bt_acts_info.mode, bt_acts_info.pkt_len, bt_acts_info.pkt_type);
		for (uint16_t i=0; i< len; i++)
			printk("%x ", buf[i]);
		printk("\n");
		while(1);
	}

	return 0;
}

void acts_disconnect(uint16_t handle)
{
	hci_disconnect[0] = 0x06;
	hci_disconnect[1] = 0x04;
	hci_disconnect[2] = 0x03;
	hci_disconnect[3] = handle & 0xff;
	hci_disconnect[4] = (handle & 0xff00) >> 8;
	hci_disconnect[5] = 0x13;

	btdrv_send(HCI_CMD, hci_disconnect, 6);
	k_sleep(K_MSEC(20));
}

void acts_create_sync_connection(uint16_t handle)
{
	uint8_t hci_create_sync[20];

	hci_create_sync[0] = 0x28;
	hci_create_sync[1] = 0x04;
	hci_create_sync[2] = 0x11;
	hci_create_sync[3] = handle & 0xff;
	hci_create_sync[4] = (handle & 0xff00) >> 8;
	hci_create_sync[5] = 0x40;
	hci_create_sync[6] = 0x1f;
	hci_create_sync[7] = 0x00;
	hci_create_sync[8] = 0x00;
	hci_create_sync[9] = 0x40;
	hci_create_sync[10] = 0x1f;
	hci_create_sync[11] = 0x00;
	hci_create_sync[12] = 0x00;
	hci_create_sync[13] = 0x0f;
	hci_create_sync[14] = 0x00;
	hci_create_sync[15] = 0x60;
	hci_create_sync[16] = 0x00;
	hci_create_sync[17] = 0x01;
	hci_create_sync[18] = 0x88;
	hci_create_sync[19] = 0x03;

	btdrv_send(HCI_CMD, hci_create_sync, 20);
	k_sleep(K_MSEC(20));
}

void acts_create_connect(uint8_t *mac)
{
	memcpy(&hci_create_connect[3], mac, 6),

	hci_create_connect[0] = 0x05;
	hci_create_connect[1] = 0x04;
	hci_create_connect[2] = 0x0d;

	/* 更新包类型 */
	/*
	 * DM1 = BIT(3) 	0-17
	 * DM3 = BIT(10)	0-121
	 * DM5 = BIT(14)	0-224
	 * DH1 = BIT(4) 	0-27
	 * 2-DH1 0-54
	 * 3-DH1 0-83
	 * DH3 = BIT(11)	0-183
	 * 2-DH3 = 0-367
	 * 3-DH3 = 0-552
	 * DH5 = BIT(15)	0-339
	 * 2-DH5 = 0-679
	 * 3-DH5 = 0-1021
	*/

	hci_create_connect[9] = bt_acts_info.pkt_type & 0xff;
	hci_create_connect[10] = (bt_acts_info.pkt_type & 0xff00) >> 8;
	hci_create_connect[11] = 0x02;
	hci_create_connect[12] = 0x00;
	hci_create_connect[13] = 0x00;
	hci_create_connect[14] = 0x00;
	hci_create_connect[15] = 0x01;

	btdrv_send(HCI_CMD, hci_create_connect, 16);
	k_sleep(K_MSEC(20));
}

void acts_accept_connect(uint8_t *mac)
{
	memcpy(&hci_accpet_connect[3], mac, 6),

	hci_accpet_connect[0] = 0x09;
	hci_accpet_connect[1] = 0x04;
	hci_accpet_connect[2] = 0x07;

	hci_accpet_connect[9] = 0x01;

	btdrv_send(HCI_CMD, hci_accpet_connect, 10);
	k_sleep(K_MSEC(20));
}

int start_connect(bool method, uint8_t *mac, uint8_t type, uint8_t *name)
{
	if(method == METHOD_BR)
	{
		acts_create_connect(mac);
		k_sleep(K_MSEC(50));
	}
	else if(method == METHOD_LE)
	{
		acts_set_scan_enable(false);
		acts_le_start_connect(mac, type);
		k_sleep(K_MSEC(50));
	}

	return 0;
}

void acts_le_start_connect(uint8_t *mac, uint8_t type)
{
	struct bt_hci_cp_le_create_conn {
		uint16_t	 scan_interval;
		uint16_t	 scan_window;
		uint8_t 	 filter_policy;
		acts_addr_le_t peer_addr;
		uint8_t 	 own_addr_type;
		uint16_t	 conn_interval_min;
		uint16_t	 conn_interval_max;
		uint16_t	 conn_latency;
		uint16_t	 supervision_timeout;
		uint16_t	 min_ce_len;
		uint16_t	 max_ce_len;
	} __packed;
	struct bt_hci_cp_le_create_conn set_param;

	set_param.scan_interval = 0x60;
	set_param.scan_window = 0x60;
	set_param.filter_policy = 0x00;
	set_param.peer_addr.type = type;
	memcpy(&set_param.peer_addr.val, mac, 6);
	set_param.own_addr_type = 0x00;
	set_param.conn_interval_min = 0x18;
	set_param.conn_interval_max = 0x18;
	set_param.conn_latency = 0x00;
	set_param.supervision_timeout = 0x190;
	set_param.min_ce_len = 0x00;
	set_param.max_ce_len = 0x00;

	hci_le_start_connect[0] = 0x0d;
	hci_le_start_connect[1] = 0x20;
	hci_le_start_connect[2] = 0x19;
	memcpy(&hci_le_start_connect[3], &set_param, sizeof(struct bt_hci_cp_le_create_conn));

	btdrv_send(HCI_CMD, hci_le_start_connect, 28);
	k_sleep(K_MSEC(20));
}

void acts_set_phys(uint8_t *buf, uint8_t tx_phys, uint8_t rx_phys)
{
	hci_le_set_phys[0] = 0x32;
	hci_le_set_phys[1] = 0x20;
	hci_le_set_phys[2] = 0x07;
	hci_le_set_phys[3] = buf[3];
	hci_le_set_phys[4] = buf[4];
	hci_le_set_phys[5] = 0x00;
	hci_le_set_phys[6] = tx_phys;
	hci_le_set_phys[7] = rx_phys;
	hci_le_set_phys[8] = 0x00;
	hci_le_set_phys[9] = 0x00;

	btdrv_send(HCI_CMD, hci_le_set_phys, 10);
	k_sleep(K_MSEC(20));
}

void acts_read_max_data_length(void)
{
	uint8_t hci_le_read_data_length[3];

	hci_le_read_data_length[0] = 0x2f;
	hci_le_read_data_length[1] = 0x20;
	hci_le_read_data_length[2] = 0x00;

	btdrv_send(HCI_CMD, hci_le_read_data_length, 3);
	k_sleep(K_MSEC(20));
}

static uint16_t acts_tx_time_calc(uint8_t phy, uint16_t max_len)
{
	/* Access address + header + payload + MIC + CRC */
	uint16_t total_len = 4 + 2 + max_len + 4 + 3;

	switch (phy) {
	case PHY_1M:
		/* 1 byte preamble, 8 us per byte */
		return 8 * (1 + total_len);
	case PHY_2M:
		/* 2 byte preamble, 4 us per byte */
		return 4 * (2 + total_len);
	case PHY_CODED:
		/* S8: Preamble + CI + TERM1 + 64 us per byte + TERM2 */
		return 80 + 16 + 24 + 64 * (total_len) + 24;
	default:
		return 0;
	}
}

void acts_set_data_length(uint16_t handle, uint16_t tx_octets, uint16_t tx_time)
{
	uint8_t hci_le_set_data_length[9];

	hci_le_set_data_length[0] = 0x22;
	hci_le_set_data_length[1] = 0x20;
	hci_le_set_data_length[2] = 0x06;
	hci_le_set_data_length[3] = handle & 0xff;
	hci_le_set_data_length[4] = (handle & 0xff00) >> 8;
	hci_le_set_data_length[5] = tx_octets & 0xff;
	hci_le_set_data_length[6] = (tx_octets & 0xff00) >> 8;
	hci_le_set_data_length[7] = tx_time & 0xff;
	hci_le_set_data_length[8] = (tx_time & 0xff00) >> 8;

	btdrv_send(HCI_CMD, hci_le_set_data_length, 9);
	k_sleep(K_MSEC(20));
}

void acts_set_scan_param(void)
{
	struct bt_hci_cp_le_set_scan_param {
		uint8_t  scan_type;
		uint16_t interval;
		uint16_t window;
		uint8_t  addr_type;
		uint8_t  filter_policy;
	} __packed;
	struct bt_hci_cp_le_set_scan_param set_param;

	memset(&set_param, 0, sizeof(struct bt_hci_cp_le_set_scan_param));
	set_param.scan_type = 0x00;
	set_param.interval = 0x60;
	set_param.window = 0x30;
	set_param.addr_type = 0x00;
	set_param.filter_policy = 0x00;

	memcpy(&hci_le_set_scan_param[3], &set_param, 7);
	hci_le_set_scan_param[0] = 0x0b;
	hci_le_set_scan_param[1] = 0x20;
	hci_le_set_scan_param[2] = 0x07;

	btdrv_send(HCI_CMD, hci_le_set_scan_param, 10);
	k_sleep(K_MSEC(20));
}

void acts_set_scan_enable(bool enable)
{
	hci_le_scan_enable[3] = enable;
	btdrv_send(HCI_CMD, hci_le_scan_enable, sizeof(hci_le_scan_enable));
	k_sleep(K_MSEC(20));
}

void acts_set_adv_param(void)
{
	/** Bluetooth Device Address */
	typedef struct {
		uint8_t  val[6];
	} bt_addr_t;

	/** Bluetooth LE Device Address */
	typedef struct {
		uint8_t 	 type;
		bt_addr_t a;
	} bt_addr_le_t;

	struct bt_hci_cp_le_set_adv_param {
		uint16_t     min_interval;
		uint16_t     max_interval;
		uint8_t      type;
		uint8_t      own_addr_type;
		bt_addr_le_t direct_addr;
		uint8_t      channel_map;
		uint8_t      filter_policy;
	} __packed;
	struct bt_hci_cp_le_set_adv_param set_param;

	memset(&set_param, 0, sizeof(struct bt_hci_cp_le_set_adv_param));
	set_param.min_interval = 0xa0;
	set_param.max_interval = 0xf0;
	set_param.type = 0x00;
	set_param.own_addr_type = 0x00;
	set_param.channel_map  = 0x07;
	set_param.filter_policy = 0x00;

	memcpy(&hci_set_adv_param[3], &set_param, 15);
	hci_set_adv_param[0] = 0x06;
	hci_set_adv_param[1] = 0x20;
	hci_set_adv_param[2] = 0x0f;

	btdrv_send(HCI_CMD, hci_set_adv_param, 18);
	k_sleep(K_MSEC(20));
}

void acts_set_adv_enable(bool enable)
{
	hci_le_adv_enable[3] = enable;
	btdrv_send(HCI_CMD, hci_le_adv_enable, sizeof(hci_le_adv_enable));	 /* HCI set le adv */
	k_sleep(K_MSEC(20));
}

static void bt_acts_vs_evt_handle(uint8_t *buf)
{
	int i;
	struct bqb_bb_reg_report *bb_evt;
	struct bqb_rf_reg_report *rf_evt;

	uint8_t subevt = buf[0];
	buf++;

	if (subevt == BT_HCI_EVT_VS_READ_BB_REG_REPORT) {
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

static void bt_acts_le_evt_handle(uint8_t *buf, uint16_t len)
{
	uint8_t subevt_code = buf[1];
	switch (subevt_code) {
		case HCI_LE_Advertising_Report:
		{
			uint8_t type = buf[4];
			uint8_t mac[6];
			memcpy(mac, &buf[5], sizeof(mac));

			/* 执行连接 */
			if (!memcmp(mac, default_le_mac.val, 6) && default_le_mac.type == type)
			{
				printk("connect\n");
				start_connect(METHOD_LE, mac, type, NULL);
			}
		}
		break;

		case HCI_LE_Enhanced_Connection_Complete:
		{
			if (buf[2]) {
				uint8_t type = buf[6];
				uint8_t mac[6];
				memcpy(mac, &buf[7], sizeof(mac));
				/* fail to connection, reconnect */
				start_connect(METHOD_LE, mac, type, NULL);
			} else {
				/* connect success, turn to send data */
				/* 1.set phys
				 * 2.read and set data length
				*/
				printk("le connect complete\n");
				k_sleep(K_MSEC(20));
				if (bt_acts_info.role == ROLE_MASTER)
					acts_set_phys(buf, bt_acts_info.phy, bt_acts_info.phy);

				acts_init_data(buf);
				bt_acts_info.handle = buf[3] | ((uint16_t)buf[4] << 8);

				if (bt_acts_info.role == ROLE_SLAVE)
					acts_read_max_data_length();
#ifdef CONFIG_BT_RF_E_GUN_TEST
				hrtimer_start(&olt_hrtimer, OLT_E_GUN_INTERVAL_MS*1000, OLT_E_GUN_INTERVAL_MS*1000);
#endif
#ifdef CONFIG_AUTO_RECONNECT
				hrtimer_stop(&olt_hrtimer);
				hrtimer_start(&olt_hrtimer,  OLT_AUTO_RECONNECT_INTERVAL_MS*1000, 0);
#endif
			}
		}
		break;

		case HCI_LE_PHY_Update_Complete:
			/* Slave 收不到1M更新事件 */
			printk("update %dM phy complete\n", buf[5]);
			if (bt_acts_info.role == ROLE_SLAVE) {
				if (buf[5] == 3)
					bt_acts_info.phy = PHY_CODED;
			}

			if (bt_acts_info.role == ROLE_MASTER)
				acts_read_max_data_length();
		break;

		default:
			printk("unkown subevt_code 0x%02x\n", subevt_code);
		return;
	}
	
}

static void bt_acts_evt_handle(uint8_t *buf, uint16_t len)
{
	uint16_t op;
	uint8_t evt_code = buf[0];

	switch (evt_code) {
		case HCI_EVT_CONNECT_COMPLETE:
		{
			if(buf[2]) {
				uint8_t mac[6];
				memcpy(mac, &buf[5], sizeof(mac));

				/* fail to connection, reconnect */
				if (bt_acts_info.role == ROLE_MASTER)
					start_connect(METHOD_BR, mac, 0, NULL);
			} else {
				/* connect success, turn to send data */
				printk("br connect complete\n");
				bt_acts_info.handle = buf[3] | ((uint16_t)buf[4] << 8);
				if (bt_acts_info.acl_test) {
					acts_init_data(buf);
					acts_send_data();
				} else {
					acts_init_sync_data(buf);
					/* establish sync connection */
					acts_create_sync_connection(bt_acts_info.handle);
				}

#ifdef CONFIG_BT_RF_E_GUN_TEST
				hrtimer_start(&olt_hrtimer, OLT_E_GUN_INTERVAL_MS*1000, OLT_E_GUN_INTERVAL_MS*1000);
#endif
#ifdef CONFIG_AUTO_RECONNECT
				hrtimer_stop(&olt_hrtimer);
				hrtimer_start(&olt_hrtimer,  OLT_AUTO_RECONNECT_INTERVAL_MS*1000, 0);
#endif
			}
		}
		break;

		case HCI_EVT_SYNC_CONNECTION_COMPLETE:
		{
			if(buf[2]) {
				printk("create sync connection fail\n");
			} else {
				printk("sync connection establish\n");
				acts_send_data();
			}
		}
		break;

		case HCI_EVT_CONNECT_REQUEST:
		{
			uint8_t mac[6];
			memcpy(mac, &buf[2], sizeof(mac));
			acts_accept_connect(mac);
		}
		break;

		case HCI_EVT_DISCONNECT_COMPLETE:
		{
			bool flag = false;
			uint8_t reason = buf[5];
			/* need to stop sending work and connect again */
			printk("disconnect complete status(0x%02x)\n", reason);

			if (reason != 0x3e && bt_acts_info.work_busy) {
				flag = acts_switch();
			}
	
			acts_disconnect_handle();
#ifdef CONFIG_AUTO_RECONNECT
			if (!flag) {
				if (bt_acts_info.role == ROLE_MASTER) {
					if (buf[4] == 0x08)
						start_connect(METHOD_BR, default_mac, 0, NULL);
					else if (buf[4] == 0x06)
						acts_set_scan_enable(true);
				} else {
					if (buf[4] == 0x06 && bt_acts_info.mode == METHOD_LE)
						acts_set_adv_enable(true);
				}
			} else {
				hrtimer_stop(&olt_hrtimer);
				hrtimer_start(&olt_hrtimer,  OLT_AUTO_SWITCH_MODE_INTERVAL_MS*1000, 0);
			}
#endif
		}
		break;

		case HCI_EVT_STATUS:
		{
			op = buf[4] | ((uint16_t)buf[5] << 8);
			/* HCI_Create_Connection */
			if(buf[2]) {
				if (op == 0x0405) {
					start_connect(METHOD_BR, default_mac, 0, NULL);
				} else if (op == 0x200d) {
					start_connect(METHOD_BR, default_le_mac.val, default_le_mac.type, NULL);
				}
			}
		}
		break;

		case HCI_EVT_COMPLETE:
		{
			if (buf[3] == HCI_LE_Read_Maximum_Data_Length && buf[4] == 0x20) {
				uint16_t tx_octets = 0, tx_time = 0;

				if (buf[5] == 0) {
					tx_octets = buf[6] | buf[7] << 8;
				} else
					return;

				tx_time = acts_tx_time_calc(bt_acts_info.phy, tx_octets);
				acts_set_data_length(bt_acts_info.handle, tx_octets, tx_time);
			} else if (buf[3] == HCI_LE_Set_Data_Length && buf[4] == 0x20) {
				acts_send_data();
			}
		}
		break;
		case HCI_EVT_NUMBER_OF_COMPLETE_PACKETS:
		{
			if (buf[4] == 9) {
				k_work_cancel_delayable(&bt_acts_info.acts_work);
				k_work_reschedule(&bt_acts_info.acts_work, K_NO_WAIT);
			}
		}
		break;

		case HCI_LE_Meta_Event:
			bt_acts_le_evt_handle(&buf[1], len - 1);
		break;
		case HCI_Vendor_Event:
			bt_acts_vs_evt_handle(buf + HCI_EVT_HDR_SIZE);

		default:
			printk("unknown evt_code 0x%02x\n", evt_code);
		return;
	}
}

static uint8_t *bt_acts_get_buf(uint8_t type, uint8_t evt, uint16_t exp_len)
{
	bt_acts_info.rx_type = type;
	return bt_acts_info.rx_data;
}

static int bt_acts_recv(uint16_t len)
{
	if (bt_acts_info.rx_type == HCI_EVT) {
		bt_acts_evt_handle(bt_acts_info.rx_data, len);
	} else if (bt_acts_info.rx_type == HCI_ACL) {
		bt_acts_acl_handle(bt_acts_info.rx_data, len);
	} else if (bt_acts_info.rx_type == HCI_SCO) {
		bt_acts_sync_handle(bt_acts_info.rx_data, len);
	}

	return 0;
}

static const btdrv_hci_cb_t cb = {
    .get_buf = bt_acts_get_buf,
    .recv = bt_acts_recv,
};

static uint8_t bt_olt_set_bt_drv_param(void)
{
	int ret;
	uint8_t mac_str[13] = {0};
	uint8_t bt_mac[6] = {0};

	btdrv_init_param_t param;
	memset(&param, 0, sizeof(param));
	param.btc_debug_log = 2;

	if (acts_property_get(CFG_BT_CAP, &param.hosc_capacity) == 0) {
		param.set_hosc_cap = 1;
#ifdef CONFIG_BT_QC_TEST
		param.hosc_capacity = 0;		/* QC BQB cap 0 */
#endif
	}

	ret = acts_property_get(CFG_BT_MAIN_CORE, &param.btc_main_core);
	if (ret)
	{
		printk("get BT_TEST_CORE fail, use default core\n");
		param.btc_main_core = 0;
	}

#ifdef CONFIG_BT_DUAL_CORE_SUPPORT
	acts_property_get(CFG_BT_DUAL, &param.btc_dual_btcore);
#endif
	acts_property_get(CFG_BTC0_MODE, &param.btc0_work_mode);
	acts_property_get(CFG_BTC1_MODE, &param.btc1_work_mode);
	acts_property_get(CFG_BT_DEBUG_LOG, &param.btc_debug_log);
	acts_property_get(CFG_BT_DEBUG_SIGNAL, &param.btc_debug_signal);

	if (acts_property_get(CFG_BR_POW, &param.bt_max_rf_tx_power) == 0) {
		param.set_max_rf_power = 1;
	}

	if (acts_property_get(CFG_LE_POW, &param.ble_rf_tx_power) == 0) {
		param.set_ble_rf_power = 1;
	}

	ret = nvram_config_get("BT_MAC", &mac_str[0], 12);
	if (ret != 12) {
		printk("get BT_MAC fail\n");
		return -EINVAL;
	} else {
		hex2bin(mac_str, 12, bt_mac, 6);
		memcpy(param.bt_addr, bt_mac, 6);

		bt_mac[5] += 0x1;
		acts_addr(default_mac, bt_mac, 6);
	}
	printk("set BT_MAC: %s \n", mac_str);

	if (bt_acts_info.role == ROLE_MASTER) {
		printk("Peer addr: ");
		for(uint8_t i=0; i<6; i++)
			printk("%x ", default_mac[i]);
		printk("\n");
	}

	btdrv_set_init_param(&param);
	ret = btdrv_init((btdrv_hci_cb_t *)&cb);
	if (ret) {
		printk("HCI driver open failed (%d)", ret);
		return ret;
	}

	return 0;
}

static uint8_t bt_olt_config_init(void)
{
	int ret;

	ret = acts_property_get("BT_SAMPLE_TEST_ROLE", &bt_acts_info.role);
	if (ret) {
		bt_acts_info.role = ROLE_MASTER;
	}
	printk("set BT_SAMPLE_TEST_ROLE: %d\n", bt_acts_info.role);

	ret = acts_property_get("BT_SAMPLE_TEST_MODE", &bt_acts_info.mode);
	if (ret) {
		bt_acts_info.mode = METHOD_BR;
	}
	printk("set BT_SAMPLE_TEST_MODE: %d\n", bt_acts_info.mode);

	ret = acts_property_get("BT_SAMPLE_TEST_PHY", &bt_acts_info.phy);
	if (ret) {
		bt_acts_info.phy = PHY_1M;
	}
	printk("set BT_SAMPLE_TEST_PHY: %d\n", bt_acts_info.phy);

	ret = acts_property_get("BT_SAMPLE_TEST_LINK", &bt_acts_info.acl_test);
	if (ret) {
		bt_acts_info.acl_test = true;
	}

	if (bt_acts_info.acl_test)
		k_work_init_delayable(&bt_acts_info.acts_work, acts_work_cb);
	else
		k_work_init_delayable(&bt_acts_info.acts_work, acts_sync_work_cb);
	printk("set BT_SAMPLE_TEST_LINK: %d\n", bt_acts_info.acl_test);

	ret = acts_property_get("BT_SAMPLE_TEST_LENGTH", (uint8_t *)&bt_acts_info.pkt_len);
	if (ret) {
		if (bt_acts_info.mode == METHOD_LE) {
			bt_acts_info.pkt_len = LE_SHORT;
		} else {
			bt_acts_info.pkt_len = BR_DM1;
		}
	}
	printk("set BT_SAMPLE_TEST_LENGTH: %d\n", bt_acts_info.pkt_len);

	return 0;
}

static uint8_t bt_olt_start(void)
{
	btdrv_send(HCI_CMD, hci_reset, sizeof(hci_reset));   /* HCI reset */
	k_sleep(K_MSEC(50));

	btdrv_send(HCI_CMD, hci_event_mask, sizeof(hci_event_mask));	 /* HCI set event mask */
	k_sleep(K_MSEC(20));

	btdrv_send(HCI_CMD, hci_read_bd_addr, sizeof(hci_read_bd_addr));	 /* HCI read bd addr */
	k_sleep(K_MSEC(20));

	if (bt_acts_info.mode == METHOD_BR) {
		btdrv_send(HCI_CMD, hci_scan_enable, sizeof(hci_scan_enable));	 /* HCI write scan */
		k_sleep(K_MSEC(20));

		btdrv_send(HCI_CMD, hci_event_filter, sizeof(hci_event_filter));	 /* HCI set event filter */
		k_sleep(K_MSEC(20));

		btdrv_send(HCI_CMD, hci_sync_flow_ctrl, sizeof(hci_sync_flow_ctrl));	 /* HCI set sync flow ctrl */
		k_sleep(K_MSEC(20));

		if (bt_acts_info.role == ROLE_MASTER) {
			btdrv_send(HCI_CMD, hci_scan_disable, sizeof(hci_scan_disable));	 /* HCI write scan */
			k_sleep(K_MSEC(50));
			start_connect(METHOD_BR, default_mac, 0, NULL);
		}
	} else if (bt_acts_info.mode == METHOD_LE) {
		memset(&default_le_mac, 0, sizeof(acts_addr_le_t));
		memcpy(&default_le_mac.val[0], default_mac, 6);

		btdrv_send(HCI_CMD, hci_le_event_mask, sizeof(hci_le_event_mask));	 /* HCI set event filter */
		k_sleep(K_MSEC(20));

		if (bt_acts_info.role == ROLE_MASTER) {
			acts_set_scan_param();	 /* HCI set scan param */
			acts_set_scan_enable(true);	  /* HCI set scan enable */
		} else if (bt_acts_info.role == ROLE_SLAVE) {
			acts_set_adv_param();	 /* HCI set adv param */
			acts_set_adv_enable(true);	 /* HCI enable adv */
		}
	}

	return 0;
}

static int bt_olt_test(void)
{
	/*
	 * 1.启动蓝牙主核驱动，加载蓝牙核
	 * 2.依次下发蓝牙核初始化HCI命令
	*/
	sys_write32(sys_read32(WD_CTL) & ~(1 << 4), WD_CTL);
	bt_olt_config_init();

	bt_olt_set_bt_drv_param();
	k_sleep(K_MSEC(50));

	bt_olt_start();

	k_sem_init(&bt_olt_wakeup_sem, 0, 1);
	printk("waiting bt_olt test\n");

	return 0;
}

#ifdef CONFIG_BT_RF_E_GUN_TEST
void bt_olt_work_callback(struct k_work *work)
{
	static bool init_flag = true;
	uint32_t expect_pkt;

	if (bt_acts_info.work_busy) {
		if (init_flag) {
			init_flag = false;
			recv_pkt = 0;
		} else {
			expect_pkt = OLT_E_GUN_INTERVAL_MS / OLT_WORK_INTERVAL_MS;
			printk("expect_pkt %d pkt_num %d\n", expect_pkt, recv_pkt);
			if (((expect_pkt - recv_pkt) * 100) / expect_pkt > 50) {
				acts_set_gpio_level(GPIO_17, HIGH);
				acts_disconnect_handle();
				printk("fail! expect_pkt %d pkt_num %d\n", expect_pkt, recv_pkt);
				k_panic();
			} else {
				recv_pkt = 0;
			}
		}
	}
}
#endif

static void timer_handler(struct hrtimer *timer, void *expiry_fn_arg)
{
#ifdef CONFIG_AUTO_RECONNECT
	printk("reboot!\n\n\n\n\n\n");

	sys_pm_reboot(REBOOT_TYPE_NORMAL);
#endif

#ifdef CONFIG_BT_RF_E_GUN_TEST
	k_work_submit(&olt_work);
#endif
}


K_THREAD_STACK_DEFINE(bt_test_thread_stack, 2048);
static struct k_thread th_bt;
static volatile bool b_bt_run;
static void bt_test_thread(void *arg1, void *arg2, void *arg3)
{
	printk("bt_test_thread run\n");
	hrtimer_init(&olt_hrtimer, timer_handler, NULL);
#ifdef CONFIG_BT_RF_E_GUN_TEST
	k_work_init(&olt_work, bt_olt_work_callback);
#endif
	bt_olt_test();
	while (b_bt_run) {
		k_sem_take(&bt_olt_wakeup_sem, K_FOREVER);
		printk("bt_olt test finish\n");
		k_sleep(K_SECONDS(1));
	}
	printk("bt_test_thread exit\n");
}

static void bt_test_start(void)
{
	printk("bt_test_start\n");
	b_bt_run = true;
	k_thread_create(&th_bt,  bt_test_thread_stack,
			  K_THREAD_STACK_SIZEOF(bt_test_thread_stack),
			  bt_test_thread, NULL, NULL, NULL, 2, 0, K_NO_WAIT);
}

static void bt_test_stop(void)
{
	printk("data_test_stop\n");
	b_bt_run = false;
}

static int shell_cmd_bt_olt_test(const struct shell *shell,  size_t argc, char **argv)
{
	if (argc !=  2 ) {
		shell_print(shell, "usage:olt stop/run\n");
		return -1;
	}
	if(!strcmp(argv[1], "run"))
		bt_test_start();
	else
		bt_test_stop();
	return 0;
}
#define CFG_BT_MAC	"BT_MAC"
#define SLAVE_MAC	"F44EFD001122"
#define MASTER_MAC	"F44EFD001121"
static int shell_cmd_bt_set_mode(const struct shell *shell,  size_t argc, char **argv)
{
	char str_val[16];
	int ret;
	if (argc !=  2 ) {
		shell_print(shell, "usage:set master/slave\n");
		return -1;
	}
	if(!strcmp(argv[1], "slave")){
		printk("set slave\n");
		acts_set_bt_acts_info("1", "1", "2");
		ret = nvram_config_set(CFG_BT_MAC, SLAVE_MAC, (sizeof(SLAVE_MAC) - 1));
	}else{
		printk("set master\n");
		acts_set_bt_acts_info("0", "1", "2");
		ret = nvram_config_set(CFG_BT_MAC, MASTER_MAC, (sizeof(MASTER_MAC) - 1));
	}
	if (ret < 0) {
		printk("set bt mac fail\n");
		return -ENXIO;
	}
	ret = nvram_config_get(CFG_BT_MAC, str_val, (sizeof(str_val) - 1));
	if (ret < 0) {
		printk("get bt mac fail\n");
		return -ENXIO;
	}
	str_val[ret] = 0;
	printk("nv get %s=%s\n", CFG_BT_MAC, str_val);
	return 0;
}
SHELL_STATIC_SUBCMD_SET_CREATE(sub_bt,
    SHELL_CMD(olt, NULL, "bt olt run/stop", shell_cmd_bt_olt_test),
    SHELL_CMD(set, NULL, "bt set master/slave", shell_cmd_bt_set_mode),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(bt, &sub_bt, "bt commands", NULL);