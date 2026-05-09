
#include "bt_manager_internal.h"
#include "btmgr_tws_pawr.h"



#define PAWR_CMD_DATA_LEN 32

struct tws_protocol{
	uint16_t uuid;
	uint8_t seq;
	uint8_t reply:1;
	uint8_t internal_cmd:1;
	uint8_t extadv_cmd:1;
	uint8_t cmd_type;
	uint8_t cmd_data_len;
}__packed;

typedef struct tws_protocol tws_protocol_t;


typedef struct{
	tws_protocol_t protocol;
	uint8_t cmd_data[PAWR_CMD_DATA_LEN];
}tws_pawr_msg_t;

u16_t g_remote_version = PAWR_INTERNAL_VERSION_INVALID;

static uint8_t send_seq = 1;
static uint8_t recv_seq = 0;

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


int tws_pawr_send_unpackaged_message(char* cmd_data, uint8_t cmd_data_len)
{
	if (cmd_data_len >  PAWR_CMD_DATA_LEN) {
		SYS_LOG_INF("Invalid data len.");
		return -1;
	}

	uint8_t role = bt_manager_tws_pawr_get_role();

	if (role == TWS_PAWR_ROLE_SECONDARY){
		bt_manager_pawr_vnd_rsp_send((uint8_t*)cmd_data, cmd_data_len, BT_DATA_PAWR_TWS_DATA);
	}else{
		bt_manager_pawr_vnd_per_send((uint8_t*)cmd_data, cmd_data_len, BT_DATA_PAWR_TWS_DATA);
	}
	
	return 0;
}


static int tws_pawr_send_packaged_message_impl(bool internal_cmd, bool reply, uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len)
{
	if (cmd_data_len >  PAWR_CMD_DATA_LEN) {
		SYS_LOG_INF("Invalid data len.");
		return -1;
	}
	
	tws_pawr_msg_t pawr_msg;

	memset(&pawr_msg, 0, sizeof(tws_pawr_msg_t));
	pawr_msg.protocol.uuid = INTERNAL_SERIVCE_UUID;
	pawr_msg.protocol.seq = send_seq++;
	pawr_msg.protocol.internal_cmd = internal_cmd?1:0;
	pawr_msg.protocol.reply = reply?1:0;
	
	pawr_msg.protocol.cmd_type = cmd_type;	
	pawr_msg.protocol.cmd_data_len = cmd_data_len;

	if (cmd_data_len){
		memcpy(pawr_msg.cmd_data, cmd_data, cmd_data_len);
	}

	uint8_t role = bt_manager_tws_pawr_get_role();
	uint8_t send_len = sizeof(tws_protocol_t) + cmd_data_len;
	
	if (role == TWS_PAWR_ROLE_SECONDARY){
		SYS_LOG_INF("slave seq %d reply %d cmd %d, len %d ", pawr_msg.protocol.seq, pawr_msg.protocol.reply, cmd_type, cmd_data_len);	
	}else{
		SYS_LOG_INF("master seq %d reply %d cmd %d, len %d ", pawr_msg.protocol.seq, pawr_msg.protocol.reply, cmd_type, cmd_data_len);
	}
	print_hex("[TWS TX] ", (const uint8_t*)&pawr_msg,send_len);

	if (role == TWS_PAWR_ROLE_SECONDARY){
		bt_manager_pawr_vnd_rsp_send((uint8_t*)&pawr_msg,send_len,BT_DATA_PAWR_TWS_DATA);
	}else{
		bt_manager_pawr_vnd_per_send((uint8_t*)&pawr_msg, send_len,BT_DATA_PAWR_TWS_DATA);
	}
	
	return 0;
}


int tws_pawr_send_internal_packaged_message(bool reply, uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len)
{
	return tws_pawr_send_packaged_message_impl(true, reply, cmd_type, cmd_data, cmd_data_len);
}


int tws_pawr_send_packaged_message(uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len)
{
	return tws_pawr_send_packaged_message_impl(false, false, cmd_type, cmd_data, cmd_data_len);
}


static void tws_pawr_primary_handle_cmd_reply(u8_t cmd)
{

}


static int tws_pawr_primary_packaged_message_proc(const uint8_t *buf, uint16_t len)
{
	u16_t ver;
	tws_protocol_t protocol;
	u16_t offset = 0;

	memcpy(&protocol, buf, sizeof(tws_protocol_t));
	if (protocol.uuid != INTERNAL_SERIVCE_UUID) {
		SYS_LOG_INF("Unknow data service.");
		return -1;
	}
	
	if(protocol.cmd_data_len > PAWR_CMD_DATA_LEN) {
		SYS_LOG_INF("wrong length.");
		return -1;
	}

	if (recv_seq == protocol.seq){
		return 0;
	}

	print_hex("[TWS RX] ", (const uint8_t*)buf, len);
	SYS_LOG_INF("master seq %d->%d reply %d cmd %d len %d", recv_seq, protocol.seq, protocol.reply, protocol.cmd_type, protocol.cmd_data_len);
	
	recv_seq = protocol.seq;
	
	char* _buf = (char*)buf + sizeof(tws_protocol_t);

	if(protocol.internal_cmd){
		if (protocol.reply){
			tws_pawr_primary_handle_cmd_reply(protocol.cmd_type);
		}else{
			switch (protocol.cmd_type)
			{
				case PAWR_INTERNAL_CMD_TWS_VERSION:
					//pawr version
					ver= _buf[offset] | (_buf[offset+1]<<8);
					g_remote_version = ver;
					SYS_LOG_INF("remote tws ver 0x%x", ver);
					break;
				default:
					SYS_LOG_WRN("Unknow type");
					break;			
			}
		}

	}else{
		// app tws message report
		struct bt_manager_tws_report report;
				
		report.cmd_id =  protocol.cmd_type;
		report.cmd_len = protocol.cmd_data_len;
		
		if (report.cmd_len){
			memcpy(&report.cmd_data, _buf, report.cmd_len);
		}
		bt_manager_event_notify(BT_TWS_EVENT, &report, sizeof(report));
	}

	return 0;	

}


int tws_pawr_primary_vnd_data_handle(const uint8_t *buf, uint16_t len)
{
	if ((buf[0] | buf[1]<<8) ==  INTERNAL_SERIVCE_UUID){
		return tws_pawr_primary_packaged_message_proc(buf, len);
	}

	bt_manager_event_notify(BT_TWS_RAW_DATA, (void*)buf, len);

	return 0;
}



static void tws_pawr_secondary_handle_cmd_reply(u8_t cmd)
{

}

static int tws_pawr_secondary_packaged_message_proc(const uint8_t *data, uint16_t len)
{
	u16_t offset = 0;
	u16_t ver;
	tws_protocol_t protocol;
	char* _buf;

	memcpy(&protocol, data, sizeof(tws_protocol_t));

	if (protocol.uuid != INTERNAL_SERIVCE_UUID) {
		SYS_LOG_INF("Unknow data service.");
		return -1;
	}
	
	if (protocol.cmd_data_len > PAWR_CMD_DATA_LEN) {
		SYS_LOG_INF("wrong length.");
		return -1;
	}

	if (protocol.extadv_cmd){
		goto IGNORE_SEQ;
	}

	if (recv_seq == protocol.seq){
		return 0;
	}

	print_hex("[TWS RX] ", (const uint8_t*)data, len);
	SYS_LOG_INF("slave seq %d->%d reply %d cmd %d len %d", recv_seq, protocol.seq, protocol.reply, protocol.cmd_type, protocol.cmd_data_len);

	recv_seq = protocol.seq;

IGNORE_SEQ:	
	
	_buf = (char*)data + sizeof(tws_protocol_t);

	if(protocol.internal_cmd){
		
		if (protocol.reply){
			tws_pawr_secondary_handle_cmd_reply(protocol.cmd_type);
		}else{
			switch (protocol.cmd_type)
			{
				case PAWR_INTERNAL_CMD_TWS_VERSION:
					//pawr version
					ver= _buf[offset] | (_buf[offset+1]<<8);
					g_remote_version = ver;
					SYS_LOG_INF("remote tws ver 0x%x", ver);
				break;
			}
		}

	}else{
		// app tws message report
		struct bt_manager_tws_report report;
				
		report.cmd_id =  protocol.cmd_type;
		report.cmd_len = protocol.cmd_data_len;
		
		if (report.cmd_len){
			memcpy(&report.cmd_data, _buf, report.cmd_len);
		}
		bt_manager_event_notify(BT_TWS_EVENT, &report, sizeof(report));
	}

	return 0;	
}


int tws_pawr_secondary_vnd_data_handle(const uint8_t *buf, uint16_t len)
{
	if ((buf[0] | buf[1]<<8) ==  INTERNAL_SERIVCE_UUID){
		return tws_pawr_secondary_packaged_message_proc(buf, len);
	}

	bt_manager_event_notify(BT_TWS_RAW_DATA, (void*)buf, len);

	return 0;
}


int tws_pawr_ext_adv_send_packaged_data(bool internal_cmd, uint8_t cmd_type, char* cmd_data, uint8_t cmd_data_len)
{
	int err;

	if (cmd_data_len >  PAWR_CMD_DATA_LEN) {
		SYS_LOG_INF("Invalid data len.");
		return -1;
	}
	
	tws_pawr_msg_t pawr_msg;

	memset(&pawr_msg, 0, sizeof(tws_pawr_msg_t));
	pawr_msg.protocol.uuid = INTERNAL_SERIVCE_UUID;
	pawr_msg.protocol.internal_cmd = internal_cmd?1:0;
	pawr_msg.protocol.extadv_cmd = 1;	
	pawr_msg.protocol.cmd_type = cmd_type;	
	pawr_msg.protocol.cmd_data_len = cmd_data_len;

	if (cmd_data_len){
		memcpy(pawr_msg.cmd_data, cmd_data, cmd_data_len);
	}

	uint8_t send_len = sizeof(tws_protocol_t) + cmd_data_len;

	err = bt_manager_pawr_set_ext_adv((char*)&pawr_msg, send_len);
	if (err != 0) {
		SYS_LOG_ERR("err %d.",err);
		return err;
	}

	return 0;
}

int tws_pawr_ext_adv_send_unpackaged_data(char* cmd_data, uint8_t cmd_data_len)
{
	int err;

	if (cmd_data_len >  PAWR_CMD_DATA_LEN) {
		SYS_LOG_INF("Invalid data len.");
		return -1;
	}
	
	err = bt_manager_pawr_set_ext_adv((char*)cmd_data, cmd_data_len);
	if (err != 0) {
		SYS_LOG_ERR("err %d.",err);
		return err;
	}

	return 0;
}


int tws_pawr_protocol_sequence_reset(void)
{
	send_seq = 1;
	recv_seq = 0;
	return 0;
}


