#ifndef FILE_STORE_PRIVATE_H
#define FILE_STORE_PRIVATE_H
#include <zephyr/drivers/flash.h>
#include <partition/partition.h>
#include <os_common_api.h>
#include <bt_player.h>
#include <media_player.h>
#include <stub_command.h>
#include <stub_hal.h>
#include "../tool_private.h"

#define CONFIG_XSPI_NOR_ACTS_DEV_NAME DEVICE_DT_NAME(DT_NODELABEL(spinor))
#define STORAGE_DEFAULT_WRITE_SEGMENT_SIZE		4096
#define STORAGE_DEFAULT_READ_SEGMENT_SIZE		1024

#define FILE_STORE_MODULE_RW_BUFFER 			file_store_context->tool_info.tool_rw_buffer
#define FILE_STORE_MODULE_RW_BUFFER_LEN 		file_store_context->tool_info.rw_buffer_size
#define FILE_PACKET_DATA_LEN					512
#define TOOL_FILE_LEN							1024

typedef enum 
{
	CMD_NO_BURN_REQUEST	= 0,
	CMD_BURN_START 		= 1,
	CMD_BURN_STOP		= 2,
	CMD_ERASE_FLASH		= 10,  //pending
}burn_cmd_e;

typedef enum
{
	BURN_START = 1,
	BURN_STOP = 2,
	BURNING = 3,

}burn_state_e;

typedef enum {
	STORAGE_SPINOR = 0,
	STORAGE_SD,
	STORAGE_NAND,
	STORAGE_EXT_NOR,
	STORAGE_MAX_TYPE
} media_storage_type_e;

enum 
{
	HEADER_SECTION_SIZE = 0x1000,
};

typedef struct {
	char file_name[8+1+3+1];	
	int payload_offset;			
	int payload_len;			
	bool is_valid;				
	char reserved[10];
} tool_file_header_t;

/*used only in call scene*/
enum stream_direction
{
	UPLOAD = 1,
	DOWNLOAD = 2,
};

typedef struct aadt_name_map
{
	int cur_mode;
	char* aadt_name;
}aadt_name_map_t;

typedef struct 
{
	uint8_t tool_type;
	uint16_t rw_buffer_size;
	uint8_t reserved;
	uint8_t* tool_rw_buffer;
}tool_info_t;

typedef struct file_store
{
	struct partition_entry *part;	/*part->offset, temp分区起始地址*/
	struct device *nor_dev;
	tool_info_t tool_info;
	uint8_t burn_state;
	int file_num;
	int part_free_space;
	int max_write_segment;
	int max_read_segment;

	int file_header_offset;		/*header区域，下一个可写的header起始点，相对于store_aadt_context.part->offset*/
	int file_payload_offset;	/*payload区域，下一个可写的payload起始点，相对于store_aadt_context.part->offset*/

	char file_name[8+1+3+1];
	tool_file_header_t file_header;/*本次保存的文件头*/
}file_store_t;

typedef __attribute__((aligned(2))) struct tool_packet_header
{
	uint8_t protocol_type;
	uint8_t tool_type;
	uint8_t cmd_code;
	uint8_t attribute;
	uint16_t payload_len;
}tool_packet_header_t
//__attribute__((packed));
;

typedef struct
{
	BYTE IsBurn;      //是否支持一键烧录，true为支持，false为不支持
	BYTE reserved[7];
}burn_properties_t;
//__attribute__((packed));

typedef struct aadt_packet_header_format
{
	uint16_t cmd_id;
	uint16_t payload_len;
	uint8_t stream_direction;
	uint8_t reserved[3];
}aadt_packet_header_format_t
__attribute__((aligned(1)));

#endif