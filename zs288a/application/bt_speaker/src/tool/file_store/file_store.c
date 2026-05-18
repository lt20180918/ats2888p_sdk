#include "file_store_private.h"
#include <autoconf.h>

file_store_t *file_store_context = NULL;

int aadt_fmap(const char *filename, void** addr, int* len);

/****debug****/
static void _dump_context(void)
{
	SYS_LOG_INF("aadt file_num: %d\n", file_store_context->file_num);
	SYS_LOG_INF("part_free_space: 0x%x\n", file_store_context->part_free_space);
	SYS_LOG_INF("max_write_segment: 0x%x\n", file_store_context->max_write_segment);
	SYS_LOG_INF("max_read_segment: 0x%x\n", file_store_context->max_read_segment);

	SYS_LOG_INF("file_header_offset: 0x%x\n", file_store_context->file_header_offset);
	SYS_LOG_INF("file_payload_offset: 0x%x\n", file_store_context->file_payload_offset);
}

typedef enum {
	STATUS_NORMAL 		= 0,
	TEMP_PART_FULL 		= 2,
	CRC_CHECK_ERR 		= 3,
	TEMP_PART_ERASED 	= 4,
}ack_status;

/****debug****/
/*this write function request ACK from PC tool*/
static int _file_store_send_data(uint16_t cmd, void *data_buffer, u16_t *data_len)
{
	if(!file_store_context || !FILE_STORE_MODULE_RW_BUFFER){
		SYS_LOG_INF("not init, or NULL FILE_STORE_MODULE_RW_BUFFER\n");
		return -ESRCH;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -EIO;
	}
    if(*data_len > FILE_STORE_MODULE_RW_BUFFER_LEN - 6){
		SYS_LOG_ERR("data_len too long: %d\n", *data_len);
        return -EIO;
    }
	cmd = cmd & 0x00ff;

    s32_t ret_val;
    s32_t timeout;
    stub_ext_param_t ext_param = {0};
	u8_t try_times = 0;


	while(1)
	{
	    timeout = 0;
		ext_param.opcode = (file_store_context->tool_info.tool_type<<8) | cmd;
		ext_param.payload_len = *data_len;
		ext_param.rw_buffer = FILE_STORE_MODULE_RW_BUFFER;
		memset(FILE_STORE_MODULE_RW_BUFFER, 0, FILE_STORE_MODULE_RW_BUFFER_LEN);

		if(try_times++ >= 3)
		{
			SYS_LOG_INF("cmd 0x%4x failed %d times\n", ext_param.opcode, try_times-1);
			SYS_LOG_INF("no ACK received from PC TOOL\n");
			return -EIO;
		}

	    memcpy(&(ext_param.rw_buffer[6]), data_buffer, *data_len);

		if(stub_ext_write(tool_stub_dev_get(), &ext_param))
		{
			SYS_LOG_ERR("cmd: 0x%4x write failed\n", cmd);
			continue;
		}
		else
		{
			while(1) 
			{
	            ext_param.payload_len = 0;
				memset(FILE_STORE_MODULE_RW_BUFFER, 0, FILE_STORE_MODULE_RW_BUFFER_LEN);
	            SYS_LOG_INF("getting ACK.");
	            ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);
	            if (0 == ret_val) 
				{
	                if ((ext_param.rw_buffer[1] == file_store_context->tool_info.tool_type) && (ext_param.rw_buffer[2] == 0xfe)) 
					{
	                    SYS_LOG_INF("got ACK.");
	                    break;
	                }
	            } 
				else if(-EBADMSG == ret_val)
				{
					SYS_LOG_INF("drop duplicated data\n");
				}
				else 
				{
	                k_busy_wait(10);
	                timeout++;
	                SYS_LOG_INF("timeout++");
	                if (timeout >= 1) {
	                    //If it fails to receive ACK, re-sends data.
	                    SYS_LOG_INF("timeout, try again.");
	                    break;
	                }
	            }
	        }

			if(0 == ret_val)
				break;			
		}
	}
    return 0;
}

static int _file_store_receive_data(uint16_t cmd, void *data_buffer, u16_t *data_len)
{
	if(!file_store_context || !FILE_STORE_MODULE_RW_BUFFER){
		SYS_LOG_INF("not init, or NULL FILE_STORE_MODULE_RW_BUFFER\n");
		return -ESRCH;
	}
	if(!data_buffer){
		SYS_LOG_ERR("NULL data_buffer\n");
		return -1;
	}
    if(*data_len > FILE_STORE_MODULE_RW_BUFFER_LEN - 6){
		SYS_LOG_ERR("%s: data_len too long\n", __func__);
        return -1;
    }
	cmd = cmd & 0x00ff;

    s32_t ret_val;
	int try_times = 0;
	int invalid_pac_num = 0;
    stub_ext_param_t ext_param = {0};

    ext_param.opcode = (file_store_context->tool_info.tool_type<<8) | cmd;
    ext_param.payload_len = 0;
    ext_param.rw_buffer = FILE_STORE_MODULE_RW_BUFFER;
	memset(FILE_STORE_MODULE_RW_BUFFER, 0, FILE_STORE_MODULE_RW_BUFFER_LEN);
	
    SYS_LOG_DBG("cmd=0x%x, len=%d", cmd, *data_len);
	
    if(stub_ext_write(tool_stub_dev_get(), &ext_param))
	{
		SYS_LOG_INF("send request failed\n");
		return -EIO;
	}
	else
    {
        ext_param.payload_len = *data_len;

		while(1)
		{
			if(try_times >= 3)
			{	
				SYS_LOG_ERR("aset_read failed %d times\n", try_times);
				return -EIO;
			}
			
	        ret_val = stub_ext_read(tool_stub_dev_get(), &ext_param);
	        
			if(-EBADMSG == ret_val)
			{
				SYS_LOG_INF("drop duplicated data\n");
				invalid_pac_num++;
				if(invalid_pac_num == 10){
					invalid_pac_num = 0;
					try_times++;
				}
			}
			else if (0 != ret_val)
	        {
	        	//没读到数据
	        	k_busy_wait(10);
				try_times++;
	        }
	        else
	        {
	            memcpy((u8_t *)data_buffer, &(ext_param.rw_buffer[6]), *data_len);
				*data_len = *(uint16_t*)&ext_param.rw_buffer[4];//将data_len更新为实际收到的数据长度

				ext_param.opcode = (file_store_context->tool_info.tool_type<<8) | 0xfe;
				#if 0
				uint8_t *opcode_tool_type = (uint8_t *)&ext_param.opcode;
				uint8_t *opcode_ack = (uint8_t *)&ext_param.opcode + 1;
				*opcode_tool_type = file_store_context->tool_type;
				*opcode_ack = 0xfe;
				#endif
				SYS_LOG_INF("ext_param.opcode: 0x%x\n", ext_param.opcode);
				
	            ext_param.payload_len = 0;
	            if(stub_ext_write(tool_stub_dev_get(), &ext_param))
				{
					SYS_LOG_INF("send ACK failed\n");
					return -EIO;
				}
				break;
	        }
		}
    }

    return 0;
}

__unused static aadt_name_map_t aadt_name_map[] =
{
	{BTPLAYER_MODE_LINE_IN, "auxin.adt"},
	{BTPLAYER_MODE_BR_MUSIC, "bt_music.adt"},
	//{BTPLAYER_MODE_BR_CALL, "bt_call.adt"},
	{BTPLAYER_MODE_LE_AUDIO, "leaudio.adt"},
	{BTPLAYER_MODE_USOUND, "usound.adt"},
	{BTPLAYER_MODE_SPDIF, "spdif.adt"},

};

/*erase temp partition*/
static int _tool_file_store_erase(void)
{
	if(!file_store_context){
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	return flash_erase(file_store_context->nor_dev, file_store_context->part->offset, file_store_context->part->size);
}

static int _tool_file_store_write(int offs, uint8_t *buf, int size)
{
	if (!file_store_context)
	{
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	int err;
	int write_len = file_store_context->max_write_segment;

	SYS_LOG_INF("offs 0x%x, buf %p, size %d", offs, buf, size);

	while (size > 0) 
	{
		if (size < file_store_context->max_write_segment)	
			write_len = size;

		err = flash_write(file_store_context->nor_dev, offs, buf, write_len);
		if (err < 0) {
			SYS_LOG_ERR("flash write error %d, offs 0x%x, buf %p, size %d", err, offs, buf, size);
			return -EIO;
		}

		offs += write_len;
		buf += write_len;
		size -= write_len;
	}

	return 0;
}

static int _tool_file_store_read(int offs, uint8_t *buf, int size)
{
	if (!file_store_context)
	{
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}
	
	int err;
	int read_len = 0;//file_store_context->max_read_segment;

	SYS_LOG_INF("offs 0x%x, buf %p, size %d", offs, buf, size);

	while (size > 0) 
	{
		read_len = size < file_store_context->max_read_segment ? size : file_store_context->max_read_segment;
		/*if (size < file_store_context->max_read_segment)
			read_len = size;*/

		err = flash_read(file_store_context->nor_dev, offs, buf, read_len);
		if (err < 0) {
			SYS_LOG_ERR("flash read error %d, offs 0x%x, buf %p, size %d", err, offs, buf, size);
			return -EIO;
		}

		offs += read_len;
		buf += read_len;
		size -= read_len;
	}

	return 0;
}

static inline int _get_temp_part_free_space(void)
{
	if (!file_store_context)
	{
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	if(file_store_context->file_payload_offset < HEADER_SECTION_SIZE)
	{
		SYS_LOG_ERR("invalid file_payload_offset: 0x%x\n", file_store_context->file_payload_offset);
		return -1;
	}

	return (file_store_context->part->size - file_store_context->file_payload_offset);
}

/*读一遍前4k的区域以确认当前已有的AADT文件数*/
static int _scan_cur_file(void)
{	
	if (!file_store_context){
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}
	
	uint8_t temp_buff[32] = {0};
	int file_num = 0;
	int offset = 0;
	int ret = -1;
	tool_file_header_t *file_header = NULL;
	
	while(offset < HEADER_SECTION_SIZE)
	{
		ret = _tool_file_store_read(file_store_context->part->offset + offset, temp_buff, 32);
		if(0 != ret)
		{
			SYS_LOG_INF("flash read error1, ret: %d\n", ret);
			SYS_LOG_INF("part offset: 0x%x, part file_offset: 0x%x, part size: %d\n", 
				file_store_context->part->offset, file_store_context->part->file_offset, file_store_context->part->size);
			return ret;
		}

		uint8_t z = 0xff;
		if(!memcmp(&z, &temp_buff[0], sizeof(temp_buff[0]))){
			break;
		}
		/*debug*/
		else
		{
			printk("temp_buff[0]: 0x%x\n",temp_buff[0]);
			printk("temp_buff[0]: 0x%d\n",temp_buff[0]);
		
			file_header = (tool_file_header_t*)temp_buff;
			printk("tool file name: %s\n", file_header->file_name);
			printk("tool file payload offset: %d\n", file_header->payload_offset );
			printk("tool file payload len: %d\n", file_header->payload_len);	
		}
		/*debug*/

		++file_num;
		offset = file_num * 32;
	}
	
	file_store_context->file_header_offset = offset;
	file_store_context->file_num = file_num;

	if(0 == file_num)
	{
		file_store_context->file_payload_offset = HEADER_SECTION_SIZE;
	}
	else
	{
		ret = _tool_file_store_read(file_store_context->part->offset + offset-32, temp_buff, 32);
		if(0 != ret)
		{
			SYS_LOG_INF("flash read error2, ret: %d\n", ret);
			return ret;
		}
		file_header = (tool_file_header_t*)temp_buff;
		file_store_context->file_payload_offset = file_header->payload_offset + file_header->payload_len;
	}
	file_store_context->part_free_space = _get_temp_part_free_space();

	SYS_LOG_INF("file_num: %d\n", file_num);
	SYS_LOG_INF("header_offset: 0x%x\n", file_store_context->file_header_offset);
	SYS_LOG_INF("payload_offset: 0x%x\n", file_store_context->file_payload_offset);
	SYS_LOG_INF("part_free_space: 0x%x\n", file_store_context->part_free_space);
	
	return ret;
}

static int _no_burn_request_process(void)
{
	if (!file_store_context){
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	int ret = 0;

	/*如果file_store_context->burn_state为BURN_STOP则什么也不做，否则即为状态机错误*/
	if(BURN_STOP != file_store_context->burn_state)
	{
		/*error*//*需要错误处理*/
		SYS_LOG_ERR("state machine error, invalid file store cmd: %d\n", CMD_NO_BURN_REQUEST);
	}

	return ret;
}

static int _burn_start_process(void)
{
	if (!file_store_context){
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	int ret = 0;
	bool file_length_overflow = false;

	/*读取文件数据*/
	char file_data[FILE_PACKET_DATA_LEN+32] = {0};
	uint16_t receive_data_len = FILE_PACKET_DATA_LEN;
	if(_file_store_receive_data(STUB_CMD_READ_BURN_DATA, (void*)file_data, &receive_data_len))
	{
		SYS_LOG_ERR("get BURN_DATA failed\n");
		return -EIO;
	}
	else
	{
		if(BURN_STOP == file_store_context->burn_state)
		{
			file_store_context->burn_state = BURN_START;
			
			memset(&file_store_context->file_header, 0, sizeof(tool_file_header_t));
			memcpy(file_store_context->file_header.file_name, file_data, 13);		/*准备文件头*/
			file_store_context->file_header.payload_offset = file_store_context->file_payload_offset;
		}
		else
		{
			file_store_context->file_header.payload_len += receive_data_len;
			if(file_store_context->file_header.payload_len > TOOL_FILE_LEN)
				file_length_overflow = true;

			/*保存文件数据*/
			if(!file_length_overflow)
			{
				/*write aadt data to nor flash*/
				ret = _tool_file_store_write(file_store_context->part->offset + file_store_context->file_payload_offset, 
					file_data, receive_data_len);
				if(STATUS_NORMAL != ret)
				{
					SYS_LOG_INF("flash write error\n");
					return ret;
				}
				file_store_context->file_payload_offset += receive_data_len;
			}
		}
	}

	return ret;
}

static int _burn_stop_process(void)
{
	if (!file_store_context){
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	int ret = 0;

	if(BURN_STOP == file_store_context->burn_state)
	{
		/*状态机错误*//*各光标位置校正*/
		SYS_LOG_ERR("state machine error, invalid file store cmd: %d\n", CMD_BURN_STOP);
	}
	else
	{
		file_store_context->burn_state = BURN_STOP;
		
		/*每个文件固定分配1024字节*/
		file_store_context->file_payload_offset = file_store_context->file_header.payload_offset + TOOL_FILE_LEN;
		if(file_store_context->file_header.payload_len <= TOOL_FILE_LEN){
			file_store_context->file_header.payload_len = TOOL_FILE_LEN;
			file_store_context->file_header.is_valid = true;
		}
		
		/*写文件头*/
		ret = _tool_file_store_write(file_store_context->part->offset + file_store_context->file_header_offset, 
				(uint8_t*)&file_store_context->file_header, 32);
		if(STATUS_NORMAL != ret)
		{
			SYS_LOG_INF("flash write error\n");
			return ret;
		}
		
		file_store_context->file_header_offset += 32;
		file_store_context->file_num +=1;
		file_store_context->part_free_space = _get_temp_part_free_space();
		//tempCount++;
		
		_dump_context();
		
	}
	return ret;
}

static int _erase_flash_process(void)
{
	if (!file_store_context){
		SYS_LOG_INF("not init\n");
		return -ESRCH;
	}

	int ret = 0;
	
	if(0 == _tool_file_store_erase())
	{
		SYS_LOG_INF("temp part erased\n");
		
		if(0 != _scan_cur_file()){
			SYS_LOG_ERR("aadt file info update failed\n");
		}

		//is_temp_part_full = false;
		//tempCount = 0;
		ret = TEMP_PART_ERASED; 
	}
	
	return ret;
}

/*这个函数的功能类似于286A的tool_store_aadt_process*/
static int _store_file(uint8_t burn_state)
{
	int ret = -1;

	switch(burn_state)
	{
		case CMD_NO_BURN_REQUEST:
		{
			_no_burn_request_process();
			break;
		}
		case CMD_BURN_START:
		{
			_burn_start_process();			
			break;
		}
		case CMD_BURN_STOP:
		{
			_burn_stop_process();
			break;
		}
		case CMD_ERASE_FLASH:
		{
			_erase_flash_process();
			break;
		}

		default:
		{
			SYS_LOG_INF("invalid burn state: %d\n", burn_state);
			break;
		}
	}

	return ret;
}


/*
return: 0, if process goes normal.   
		others, if something goes wrong.
			negative num, posix standard errCode
			positive num, error status code for ack

temp分区满				ret=2
数据包CRC校验出错			ret=3  ?校验由DSP操作，应用无法获知
分区擦除完成				ret=4
*/
//int tool_store_aadt_process(uint8_t *buf)
int tool_file_store_process(void)
{
	int ret = -1;
	uint8_t burn_state = 0;
	uint16_t receive_data_len = 0;
	if(!file_store_context){
		return ret;
	}
	
	file_store_context->burn_state = BURN_STOP;

	do
	{
		/*获取burn_state*/
		receive_data_len = sizeof(burn_state);
		if(_file_store_receive_data(STUB_CMD_READ_BURN_STATE, (void*)&burn_state, &receive_data_len))
		{
			SYS_LOG_ERR("get BURN_STATE failed\n");
			return -EIO;
		}
		file_store_context->burn_state = burn_state;
	
		_store_file(burn_state);
	}
	while(BURN_STOP != file_store_context->burn_state);
	
	return ret;
}

int tool_file_store_deinit(uint8_t tool_type);

/*send burn_support message to PC tool*/
int tool_file_store_init(uint8_t tool_type, u8_t *tool_rw_buffer, uint16_t tool_buffer_size)
{
	int ret = -1;
	if(file_store_context){
		SYS_LOG_INF("already inited\n");
		return 0;
	}

	if(!(file_store_context = app_mem_malloc(sizeof(file_store_t)))){
		SYS_LOG_INF("file_store_context   failed\n");
		return -ENOMEM;
	}
	memset(file_store_context, 0, sizeof(file_store_t));

	/*这个接口根据file_id找对应的part，并且确保这个part的mirror id和当前运行的part的mirror id不是同一个*/
	//file_store_context->part = (struct partition_entry*)partition_get_mirror_part(PARTITION_FILE_ID_OTA_TEMP);
	file_store_context->part = (struct partition_entry*)partition_get_temp_part();
	
	if (NULL == file_store_context->part || 
		PARTITION_TYPE_TEMP != file_store_context->part->type ||
		STORAGE_SPINOR !=  file_store_context->part->storage_id) 
    {
		SYS_LOG_INF("part error\n");
		if(NULL != file_store_context->part)
			SYS_LOG_INF("type: %d, storage_id: %d, file_id: %d\n", 
			file_store_context->part->type, file_store_context->part->storage_id, file_store_context->part->file_id);
		else
			SYS_LOG_INF("ret part is NULL\n");
		return -EIO;
	}
	else
	{
		SYS_LOG_INF("part type: %d, storage_id: %d, file_id: %d\n", 
			file_store_context->part->type, file_store_context->part->storage_id, file_store_context->part->file_id);
		
		SYS_LOG_INF("part offset: 0x%x, part file_offset: 0x%x, part size: %d\n", 
			file_store_context->part->offset, file_store_context->part->file_offset, file_store_context->part->size);
	}

	char *storage_name = CONFIG_XSPI_NOR_ACTS_DEV_NAME;
	file_store_context->nor_dev = (struct device*)device_get_binding(storage_name);
	if (!file_store_context->nor_dev) {
		SYS_LOG_ERR("cannot found storage device %s", storage_name);
		return -EIO;
	}

	file_store_context->tool_info.tool_type = tool_type;
	file_store_context->burn_state = BURN_STOP;
	file_store_context->max_write_segment = STORAGE_DEFAULT_WRITE_SEGMENT_SIZE;
	file_store_context->max_read_segment = STORAGE_DEFAULT_READ_SEGMENT_SIZE;

	if(!FILE_STORE_MODULE_RW_BUFFER)
	{
		FILE_STORE_MODULE_RW_BUFFER = tool_rw_buffer;
		FILE_STORE_MODULE_RW_BUFFER_LEN = tool_buffer_size;
        if (FILE_STORE_MODULE_RW_BUFFER == NULL || tool_buffer_size < FILE_PACKET_DATA_LEN)
        {
            SYS_LOG_ERR("tool_rw_buffer is null or tool_buffer_size small than %d\n", FILE_PACKET_DATA_LEN);
			tool_file_store_deinit(tool_type);
            return -ENOMEM;
        }
	}

	tool_packet_header_t test_header = {0};
	SYS_LOG_INF("sizeof(test_header): %d\n", sizeof(test_header));
	burn_properties_t test_property = {0};
	SYS_LOG_INF("sizeof(test_property): %d\n", sizeof(test_property));

	ret = _scan_cur_file();
	if(ret){
		SYS_LOG_ERR("tool file info update failed\n");
		return ret;
	}

	/*notify support of file_store*/
	burn_properties_t aset_burn_property = {
		.IsBurn = 1,
		.reserved = {0},
	};

	uint16_t send_data_len = sizeof(aset_burn_property);
	if(_file_store_send_data(STUB_CMD_BURN_SUPPORT, (void*)&aset_burn_property, &send_data_len))
	{
		SYS_LOG_ERR("STUB_CMD_BURN_SUPPORT failed\n");
		SYS_LOG_ERR("disable file_store moduel\n");
		tool_file_store_deinit(tool_type);
		return -EIO;
	}

	SYS_LOG_INF("store_aadt init finished\n");
	return ret;
}

/*required*/
int tool_file_store_deinit(uint8_t tool_type)
{
	if(!file_store_context)
		return 0;
	if(file_store_context->tool_info.tool_type != tool_type){
		SYS_LOG_INF("tool_type incorrect\n");
		return -1;
	}
		
	if(FILE_STORE_MODULE_RW_BUFFER)
	{
        FILE_STORE_MODULE_RW_BUFFER = NULL;
	}
	SYS_LOG_INF("going to free file_store_context\n");

	app_mem_free(file_store_context);
	file_store_context = NULL;

	SYS_LOG_INF("tool_file_store_deinit finished\n");
	return 0;
}

/*------------------------------------------------------------------------*/
#if 0
static int _tdfs_fmap(const char *filename, void** addr, int* len)
{
	if(NULL == filename)
		return -1;
	uint8_t app_part_file_id = 4;

	struct partition_entry *part = (struct partition_entry*)partition_get_temp_part();
	struct partition_entry *app_part = (struct partition_entry*)partition_get_part(app_part_file_id);
	printk("app part offset:0x%x\n", app_part->offset);

	if (NULL == part || PARTITION_TYPE_TEMP != part->type || STORAGE_SPINOR !=  part->storage_id) 
    {
		SYS_LOG_INF("part error\n");
		return -EIO;
	}

	char *storage_name = DEVICE_DT_NAME(DT_NODELABEL(spinor));
	struct device *nor_dev = (struct device*)device_get_binding(storage_name);
	if (!nor_dev) {
		SYS_LOG_ERR("cannot found storage device %s", storage_name);
		return -EIO;
	}

	char temp_buff[32] = {0};
	int read_len = 32;
	int file_num = 0;
	int offset = 0;
	int ret = -1;

	int ret_offset = -1;
	int ret_len = -1;
	tool_file_header_t *aadt_pack = NULL;
	
	while(offset < 0x1000)
	{
		ret = flash_read(nor_dev, part->offset + offset, temp_buff, read_len);
		if(0 != ret)
		{
			SYS_LOG_INF("flash read error\n");
			return ret;
		}
		
		if(0xff == temp_buff[0]){
			break;
		}
		else
		{		
			aadt_pack = (tool_file_header_t*)temp_buff;
			if(!strcmp(aadt_pack->aadt_name, filename))
			{
				//ret_offset = part->offset + aadt_pack->payload_offset;
				ret_offset = part->offset + offset; //test  返回header的地址
				ret_len = aadt_pack->payload_len;
			}
			printk("aadt name: %s\n", aadt_pack->aadt_name);
			printk("aadt payload offset: 0x%x\n", aadt_pack->payload_offset );
			printk("aadt payload len: %d\n", aadt_pack->payload_len);	
		}

		++file_num;
		offset = file_num * 32;
	}

	//if(0)
	if(-1 != ret_offset && -1 != ret_len)
	{
		printk("ret_offset: 0x%x\n", ret_offset);
		printk("ret_len: %d\n", ret_len);
		
		if (addr)
			*addr = (void *)(CONFIG_FLASH_BASE_ADDRESS + ret_offset - app_part->offset);
		if (len)
			*len = ret_len;
	}
	else{
		if (addr)
			*addr = NULL;
		if (len)
			*len = 0;
		printk("no matched aadt file: %s\n", filename);
		return -1;
	}

	return 0;
}

void get_aadt_file(char* filename)
{
	void* adt_addr = NULL; 
	int file_len = 0;

	_tdfs_fmap(filename, &adt_addr, &file_len);

	SYS_LOG_INF("filename: %s, addr: 0x%x, fileLen: %d\n", filename, adt_addr, file_len);

	//尝试直接memcpy读取header;
	char temp_buff[32] = {0};
	tool_file_header_t *aadt_pack = NULL;
	memcpy(temp_buff, adt_addr, 32);
	aadt_pack = (tool_file_header_t*)temp_buff;

	printk("aadt_pack.name: %s\n", aadt_pack->aadt_name);
	printk("aadt_pack.payload_offset: %d\n", aadt_pack->payload_offset);
	printk("aadt_pack.payload_len: %d\n", aadt_pack->payload_len);

}
#endif
