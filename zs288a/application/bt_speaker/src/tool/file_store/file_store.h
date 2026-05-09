#ifndef STORE_AADT_H
#define STORE_AADT_H
/*烧录相关的都是通用命令，不区分工具类型*/
/*单独在file_store.c里面封装烧录用的读写接口(tool通信)，然后将接口提供给工具调用*/
/*最好连烧录用的读写接口都不透露给工具，任何工具只需要调用process即可完成烧录*/
/*如果没有要烧录的东西，则process直接返回，否则就处理完再返回*/
/*如果做成全部烧完一个文件后process才返回，则在烧录期间不能处理任何音效参数调整*/
/*但是按理说烧录期间PC端工具的调节功能本就是不可用的*/

typedef enum
{
	TYPE_ASET		= 0x03,
	TYPE_RETT		= 0x08,
}tool_type_e;

int tool_file_store_init(uint8_t tool_type, u8_t *tool_rw_buffer, uint16_t tool_buffer_size);
int tool_file_store_deinit(uint8_t tool_type);
int tool_file_store_process(void);

#endif