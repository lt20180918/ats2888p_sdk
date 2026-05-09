#include "dc5v_uart_bt_tester.h"
#include "dc5v_uart.h"


uint8_t bt_tester_rx_data[BT_TESTER_CMD_MAX_TOTAL_LEN];
uint8_t bt_tester_tx_data[BT_TESTER_CMD_MAX_TOTAL_LEN];

bt_test_cmd_context_t cmd_context;
struct k_timer bt_tester_dut_timer;

static const uint32_t s_crc32[16] = { 0, 0x1db71064, 0x3b6e20c8, 0x26d930ac, 0x76dc4190, 0x6b6b51f4, 0x4db26158,
        0x5005713c, 0xedb88320, 0xf00f9344, 0xd6d6a3e8, 0xcb61b38c, 0x9b64c2b0, 0x86d3d2d4, 0xa00ae278, 0xbdbdf21c };

/*这个打印的字节序是原始的存储字节序，即小端序*/
/*printk之类的打印时会自动把小端序转成大端序方便阅读*/
static int print_hex(const char *prefix, const uint8_t *data, int size)
{
	int n = 0;

	if (!size) {
		printk("%s zero-length signal packet\n", prefix);
		return 0;
	}

	if (prefix) {
		printk("%s", prefix);
	}

	while (size--) {
		printk("%02x ", *data++);
		n++;
		if (n % 16 == 0) {
			printk("\n");
		}
	}

	if (n % 16) {
		printk("\n");
	}

	return 0;
}




// Karl Malbrain's compact CRC-32. See "A compact CCITT crc16 and crc32 C implementation that balances processor cache usage against speed": http://www.geocities.com/malbrain/
static uint32_t _bt_tester_crc32(uint32_t crc, const uint8_t *ptr, int buf_len)
{
    uint32_t crcu32 = crc;
    crcu32 = ~crcu32;
    while (buf_len--) {
        uint8_t b = *ptr++;
        crcu32 = (crcu32 >> 4) ^ s_crc32[(crcu32 & 0xF) ^ (b & 0xF)];
        crcu32 = (crcu32 >> 4) ^ s_crc32[(crcu32 & 0xF) ^ (b >> 4)];
    }
    return ~crcu32;
}

uint32_t crc32_calc(void * data, int size)
{
    uint32_t crc = _bt_tester_crc32((uint32_t)0, (uint8_t *)data, size);
    return crc;
}

static check_sum_t _get_checksum(void * addr)
{
    uint8_t * p = (uint8_t *) addr;
    check_sum_t sum = 0;

    sum = (p[3] << 24) | (p[2] << 16) |  (p[1] << 8) | (p[0]);
    return sum;
}

static void _set_checksum(void * addr, check_sum_t sum)
{
    uint8_t * p = (uint8_t *) addr;
    p[0] = sum & 0xFF;
    p[1] = (sum >> 8) & 0xFF;
    p[2] = (sum >> 16) & 0xFF;
    p[3] = (sum >> 24) & 0xFF;
}

/* bt tester rx handle */
bool dc5v_bt_tester_rx_data_handler(u8_t byte)
{
    uint8_t * data;
    int   len;
    int   n, read_bytes;
    u32_t param_len;
    u8_t * param_start;
	
    memset(bt_tester_rx_data,0,sizeof(bt_tester_rx_data));
	data = bt_tester_rx_data;
    bt_tester_cmd_head_t *  head = (void*)data;

    head->magic_id1 = byte;
    len = 1;
    read_bytes = 1;
    n = dc5v_uart_operate(DC5V_UART_READ, &data[len], read_bytes, read_bytes * BT_TESTER_CMD_RX_BYTE_TIMEOUT_MS);
    len += n;
    if (head->magic_id2 != BT_TESTER_CMD_MAGIC_ID2) {
		SYS_LOG_INF("HEADER ERROR\n");
		print_hex("err DC5V_UART_RX:", data, len);
		return false;
    }

    read_bytes = 2;
    n = dc5v_uart_operate(DC5V_UART_READ, &data[len], read_bytes, read_bytes * BT_TESTER_CMD_RX_BYTE_TIMEOUT_MS);
    len += n;

    read_bytes = head->size;
    n = dc5v_uart_operate(DC5V_UART_READ, &data[len], read_bytes, read_bytes * BT_TESTER_CMD_RX_BYTE_TIMEOUT_MS);
    len += n;

    if (n != read_bytes) {
		SYS_LOG_INF("READ CMR OR PARAM ERROR\n");		
		print_hex("err DC5V_UART_RX:", data, len);
		return false;
    }

    if (BT_TESTER_CRC_CALC(data, len - 4) != _get_checksum(data + len - 4)) {
		SYS_LOG_INF("CRC ERROR\n");
		print_hex("err DC5V_UART_RX:", data, len);
		return false;
    }

    print_hex("DC5V_UART_RX:", data, len);

    param_len = len - sizeof(bt_tester_cmd_head_t);
    param_start = &data[OFFSET_OF_STRUCT(param, bt_tester_cmd_head_t)];
	/*debug*/
	SYS_LOG_INF("package len: %d, param len: %d\n", len, param_len);	
	/*debug*/
	SYS_LOG_INF("package header: \n");
	SYS_LOG_INF("magic_id1:0x%x\n", head->magic_id1);
	SYS_LOG_INF("magic_id2:0x%x\n", head->magic_id2);
	SYS_LOG_INF("size:0x%x\n", head->size);
	SYS_LOG_INF("flag:0x%x\n", head->flag);
	SYS_LOG_INF("cmd:0x%x\n", head->cmd);
	SYS_LOG_INF("param:0x%x\n", head->param);
	SYS_LOG_INF("checksum:0x%x\n", head->checksum);

    cmd_context.cmd_id = head->cmd;
    cmd_context.cmd_param_data =  (param_len != 0) ? (param_start) : NULL;
    cmd_context.cmd_param_size = param_len;
    cmd_context.flag = head->flag;
	
	/*debug*/
	SYS_LOG_INF("cmd_id:0x%x, param_data: %p, param_size: %d, flag: 0x%x\n",
	cmd_context.cmd_id, cmd_context.cmd_param_data, cmd_context.cmd_param_size, cmd_context.flag);															

    bt_tester_cmd_proc(&cmd_context);

    return true;
}

/* send rsp to bt tester */
void bt_tester_send_rsp(bt_test_cmd_context_t * context)
{
    uint8_t * data;
    int   len;

    bt_tester_cmd_head_t * head = (bt_tester_cmd_head_t *)bt_tester_tx_data;
	data = bt_tester_tx_data;

    memset(bt_tester_tx_data, 0, BT_TESTER_CMD_MAX_TOTAL_LEN);

    head->magic_id1 = BT_TESTER_CMD_MAGIC_ID1;
    head->magic_id2 = BT_TESTER_CMD_MAGIC_ID2;
    head->cmd       = context->cmd_id;

    head->flag.dut_id = context->flag.dut_id;
	SYS_LOG_INF("recved flag:0x%02x, flag.dut_id: 0x%1x\n", context->flag, context->flag.dut_id);
    head->flag.type = BT_TESTER_TYPE_RSP;
    head->flag.trans_order = TRANS_ORDER_DUT_TO_TESTER;
    head->flag.no_use = 0;
	SYS_LOG_INF("sending flag:0x%02x\n", head->flag);
	
    if (context->rsp_param_size > 0) 
	{
        int rsp_param_offset = sizeof(bt_tester_cmd_head_t) - 4 ;
        memcpy(&data[rsp_param_offset], context->rsp_param_data, context->rsp_param_size);
    }
    len = sizeof(bt_tester_cmd_head_t) + context->rsp_param_size;
	/*size的计算不包括前4bytes，即magic_id1和2以及size本身；校验和的4byte被算入size*/
    head->size  = len - NEXT_OFFSET_OF_STRUCT(size, bt_tester_cmd_head_t);	

    int checksum_offset = len - sizeof(check_sum_t) ;
    _set_checksum(&data[checksum_offset], BT_TESTER_CRC_CALC(data, len - 4));

    os_sleep(BT_TESTER_CMD_REPLY_WAIT_MS);

    print_hex("DC5V_UART_TX:", data, len);
	dc5v_uart_operate(DC5V_UART_WRITE, data, len, 1);

	/*
	for(int i=0;i<len;i++){
		dc5v_uart_operate(DC5V_UART_WRITE, &data[i], 1, 1);
		os_sleep(2);
	}
	*/
	
	SYS_LOG_INF("TX_END \n");
}

