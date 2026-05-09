#ifndef DC5V_UART_H
#define DC5V_UART_H

typedef struct  // DC5V_COM 通讯设置
{
    uint8_t   Enable_DC5V_UART_Comm_Mode;  // 启用 DC5V_COM 通讯模式, CFG_TYPE_BOOL
    uint8_t   DC5V_UART_Switch_Voltage;    // DC5V_COM 切换电压,      CFG_TYPE_DC5V_UART_SWITCH_VOLT
    uint8_t   Redirect_Console_Print;      // 重定向控制台打印,       CFG_TYPE_BOOL
    uint8_t   DC5V_UART_Parity_Select;     // DC5V_COM 奇偶校验位,    CFG_TYPE_UART_PARITY_BIT
    uint32_t  DC5V_UART_Comm_Baudrate;     // DC5V_COM 通讯波特率 (bps)

} CFG_Type_DC5V_UART_Comm_Settings;

/*√*/
enum CFG_TYPE_DC5V_UART_SWITCH_VOLT
{
    DC5V_UART_SWITCH_VOLT_NA    = 0x0,  // 0.2V
    DC5V_UART_SWITCH_VOLT_0_5_V = 0x1,	// 0.5 V
    DC5V_UART_SWITCH_VOLT_1_0_V = 0x2,	// 1.0 V
    DC5V_UART_SWITCH_VOLT_1_5_V = 0x3,	// 1.5 V
    DC5V_UART_SWITCH_VOLT_2_0_V = 0x4,	// 2.0 V
    DC5V_UART_SWITCH_VOLT_3_0_V = 0x5,	// 3.0 V
    DC5V_UART_SWITCH_VOLT_4_0_V = 0x6,	// 4.0 V
    DC5V_UART_SWITCH_VOLT_4_5_V = 0x7,  // 4.5 V
};

enum CFG_TYPE_BOOL
{
    YES = 1,
    NO  = 0,
};

typedef enum
{
    UART_SET_BAUDRATE = 1,
    UART_INQUIRY_STATE,
    UART_CHECK_WRITE_FINISH,
    UART_IS_IN_OTA_PROCESS,

    UART_IS_RX_FIFO_EMPTY = 10,
    UART_READ_BYTE_DATA,
    UART_RX_DMA_ACCESS_SWITCH,
    UART_RX_DRQ_SWITCH,
    UART_RX_IRQ_SWITCH,
    UART_CLEAR_RX_IRQ_PENDING,
}uart_ioctl_cmd_e;


typedef enum
{
    DC5V_UART_INIT = 1,
    DC5V_UART_SUSPEND,
    DC5V_UART_RESUME,
    DC5V_UART_SET_RX_DATA_HANDLER,
    DC5V_UART_SET_RX_BUF_SIZE,
    DC5V_UART_READ,
    DC5V_UART_WRITE,
    DC5V_UART_IOCTL,
    DC5V_UART_CHECK_IO_TIME,
    DC5V_UART_SET_ENABLE,
    DC5V_UART_RUN_RXDEAL,
    DC5V_UART_STOP_RXDEAL,
}DC5V_UART_OPS;


int dc5v_uart_operate(uint32_t cmd, void* param1, uint32_t param2, uint32_t param3);

#endif
