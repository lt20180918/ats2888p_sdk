#ifndef _STUB_HAL_H
#define _STUB_HAL_H

#include <stub.h>

struct stub_device
{
    struct device * stub_dev;
    u8_t open_flag;
};


extern int stub_mod_cmd(struct stub_device*, void *, void *, void *, int);


/*启动stub,设备与pc连接*/
/*int stub_init(bool need_uninstall_led, char *dev_name)*/
//#define act_stub_open(a, b)  (int)stub_mod_cmd((void*)(uint32)(a), (void*)(b), (void*)(0), STUB_OP_OPEN)
struct stub_device* act_stub_open(char *dev_name);

/*关闭stub,设备与pc断开连接*/
/*int stub_exit(struct stub_device* stub)*/
//#define act_stub_close(d) (int)stub_mod_cmd((struct stub_device*)(d), (void*)(0), (void*)(0), (void*)(0), STUB_OP_CLOSE)
int act_stub_close(struct stub_device** stub);

/*读取数据pc发送的数据*/
/*int stub_read(struct stub_device* stub, uint8 opcode, uint8 *data_buffer, uint32 data_len)*/
/*opcode：协议命令字;data_buffer：存放数据的buffer指针;data_len：数据长度*/
#define stub_get_data(d, a, b, c)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(b), (void*)(c), STUB_OP_READ)

/*向pc发送数据*/
/*int stub_write(struct stub_device* stub, uint8 opcode, uint8 *data_buffer, uint32 data_len)*/
/*opcode：协议命令字;data_buffer：存放数据的buffer指针;data_len：数据长度*/
#define stub_set_data(d, a, b, c)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(b), (void*)(c), STUB_OP_WRITE)

/*预留扩展*/
/*int stub_ioctl(struct stub_device* stub, uint8 op_code, void *param1, void *param2)*/
#define stub_ioctrl_set(d, a, b, c) (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(b), (void*)(c), STUB_OP_IOCTL)

/*读取数据pc发送的数据*/
/*int stub_read(struct stub_device* stub, uint8 opcode, uint8 *data_buffer, uint32 data_len)*/
/*opcode：协议命令字;data_buffer：存放数据的buffer指针;data_len：数据长度*/
/*要求同步read*/
#define stub_ext_read(d, a)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(EXT_RW_READ), (void*)(0), STUB_OP_EXT_RW)

/*读取数据pc发送的数据*/
/*int stub_read(struct stub_device* stub, uint8 opcode, uint8 *data_buffer, uint32 data_len)*/
/*opcode：协议命令字;data_buffer：存放数据的buffer指针;data_len：数据长度*/
#define stub_ext_write(d, a)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(EXT_RW_WRITE), (void*)(0), STUB_OP_EXT_RW)

/*读取数据pc发送的数据*/
/*int stub_read(struct stub_device* stub, uint8 opcode, uint8 *data_buffer, uint32 data_len)*/
/*opcode：协议命令字;data_buffer：存放数据的buffer指针;data_len：数据长度*/
#define stub_raw_read(d, a, b)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(b), (void*)(0), STUB_OP_RAW_RW)

/*读取数据pc发送的数据*/
/*int stub_read(struct stub_device* stub, uint8 opcode, uint8 *data_buffer, uint32 data_len)*/
/*opcode：协议命令字;data_buffer：存放数据的buffer指针;data_len：数据长度*/
#define stub_raw_write(d, a, b)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)(a), (void*)(b), (void*)(1), STUB_OP_RAW_RW)

/* 获取连接状态; a: 检测连接标志, 0: 返回上次连接状态, 1: 重新检测连接状态;
   返回值 <= 0: 未连接, > 0: 已连接 (返回 UART_RX1: A21 或 A16). */
#define stub_get_connect_state(d, a)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)GET_CONNECT_STATE, (void*)(a), (void*)(0), STUB_OP_IOCTL)

/* 设置 LED 指示灯状态 (每一位表示一个指示灯); a: LED 指示灯编号掩码, b: 状态 . */
#define stub_set_led_state(d, a, b)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)SET_LED_STATE, (void*)(a), (void*)(b), STUB_OP_IOCTL)

/* 设置调试模式; 1: 允许调试打印, 0: 禁止调试打印. */
#define stub_set_debug_mode(d, a)  (int)stub_mod_cmd((struct stub_device*)(d), (void*)SET_DEBUG_MODE, (void*)(a), (void*)(0), STUB_OP_IOCTL)

#endif
