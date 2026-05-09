/********************************************************************************
 *                            USDK(US283A_master)
 *                            Module: SYSTEM
 *                 Copyright(c) 2003-2017 Actions Semiconductor,
 *                            All Rights Reserved.
 *
 * History:
 *      <author>      <time>                      <version >          <desc>
 *      wuyufan   2017119-1:36:45             1.0             build this file
 ********************************************************************************/
/*!
 * \file     stub.c
 * \brief    stub
 * \author
 * \version  1.0
 * \date  2017119-1:36:45
 *******************************************************************************/

/*
 * stub_interface.c
 */
#include <string.h>
#include <stub.h>
#include <stdlib.h>
#include "stub_usb.h"

#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(usb_stub, LOG_LEVEL_INF);


struct stub_usb_data_t
{
	struct device *phy_dev;
    u32_t stub_usb_timeout;
};

/*send data to HOST*/
/*这个cmd是PC工具的协议*/
static int _stub_usb_write(struct device *dev, u16_t opcode, u8_t *data_buffer, u32_t data_len)
{
    struct stub_usb_data_t *stub = dev->data;
    stub_trans_cmd_t cmd;
    int ret_val = 0;

    cmd.type = 0xae;
    cmd.opcode = (u8_t)(opcode >> 8);
    cmd.sub_opcode = (u8_t)opcode;
    cmd.reserv = 0;
    cmd.data_len = data_len;       //usually is 0

    if (data_buffer != NULL)
	{
       	memcpy(data_buffer, &cmd, sizeof(cmd));
        ret_val = usb_stub_ep_write((u8_t *)data_buffer, (data_len + STUB_COMMAND_HEAD_SIZE), stub->stub_usb_timeout);
        //ret_val = usb_stub_ep_write((u8_t *)data_buffer, (data_len), stub->stub_usb_timeout);
    }
	else
	{
        ret_val = usb_stub_ep_write((u8_t *)&cmd, (data_len + STUB_COMMAND_HEAD_SIZE), stub->stub_usb_timeout);
    }

	if((data_len + STUB_COMMAND_HEAD_SIZE) != ret_val)
	{
		printk("%s, write failed\n", __func__);
		return -EIO;
	}

    return 0;
}

/*receive data from HOST*/
/*这个cmd是PC工具的协议*/
static int _stub_usb_read(struct device *dev, u16_t opcode, u8_t *data_buffer, u32_t data_len)
{
    struct stub_usb_data_t *stub = dev->data;
    stub_trans_cmd_t cmd;
    int ret_val = 0;

    cmd.type = 0xae;
    cmd.opcode = (u8_t)(opcode >> 8);
    cmd.sub_opcode = (u8_t)opcode;
    cmd.reserv = 0;
    cmd.data_len = data_len;        //usually is 0

    ret_val = usb_stub_ep_write((u8_t *)&cmd, (u32_t)sizeof(cmd), stub->stub_usb_timeout);

    if (sizeof(cmd) != ret_val){
    	printk("%s, request send failed: %d\n", __func__, ret_val);
        return -EIO;
    }

    if (cmd.opcode == 0xff){
		//这里依然不能确保接收到的数据就是type，可能错位接收
        data_len = 1;
    }

    ret_val = usb_stub_ep_read(data_buffer, data_len, stub->stub_usb_timeout);
	if(data_len != ret_val){
		if(ret_val > 0)
			printk("%s, data receive failed, %d | %d\n", __func__, ret_val, data_len);
        return -EIO;
	}

    return 0;
}

/*发或收cmd，顺带算个校验和*/
static int _stub_usb_ext_rw(struct device *dev, stub_ext_param_t *ext_param, u32_t rw_mode)
{
    struct stub_usb_data_t *stub = dev->data;
    int i, cmd_len;
    u16_t *pdata;
    stub_ext_cmd_t *stub_ext_cmd;
    u16_t check_sum;
    int ret_val = 0;

    stub_ext_cmd = (stub_ext_cmd_t *) ext_param->rw_buffer;

    pdata = (u16_t *) stub_ext_cmd;

    cmd_len = sizeof(stub_ext_cmd_t) + ext_param->payload_len;	// 6+n

    if (EXT_RW_WRITE == rw_mode)		/*send cmd to HOST*/
    {
        stub_ext_cmd->type = 0xAE;
        stub_ext_cmd->opcode = (u8_t)(ext_param->opcode >> 8);
        stub_ext_cmd->sub_opcode = (u8_t)(ext_param->opcode);
		stub_ext_cmd->reserved = 0;
        stub_ext_cmd->payload_len = ext_param->payload_len;

        check_sum = 0;
        for (i = 0; i < (cmd_len / 2); i++)
        {
            check_sum += pdata[i];
        }
//      	printk("%s:check sum: 0x%x\n", __func__, check_sum);

		//将rw_buffer之后空的两字节填上check_sum. cmd_len包括stub_ext_cmd_t和payload_len
        pdata[cmd_len / 2] = check_sum;	

        //send command data
        ret_val = usb_stub_ep_write((u8_t *)stub_ext_cmd,(u32_t)cmd_len + 2, stub->stub_usb_timeout);
//      	printk("ext stub write len: %d\n", ret_val);
        if ((cmd_len + 2) != ret_val)
        {
			printk("%s, usb_stub_ep_write failed: %d\n", __func__, ret_val);
			return -EIO;
        }
    }
    else if(EXT_RW_READ == rw_mode)	/*receive cmd from HOST*/
    {
        ret_val = usb_stub_ep_read((u8_t *)stub_ext_cmd, (u32_t)cmd_len + 2, stub->stub_usb_timeout);
//      	printk("ext stub read len: %d\n", ret_val);
        if((cmd_len + 2) == ret_val)
        {
            check_sum = 0;
            for (i = 0; i < (cmd_len / 2); i++){
                check_sum += pdata[i];
            }

            if (pdata[cmd_len / 2] != check_sum){
                printk("%s, EXT_RW_READ: check sum error\n", __func__);
				return -EBADMSG;
            }
        }
		else	/*长度不对的错误数据直接不算校验和，算作失败*/
		{
			printk("%s, usb_stub_ep_read failed: %d\n", __func__, ret_val);
			if(ret_val > 0){
				printk("expected read len: %d\n", cmd_len + 2);
			}
			return -EIO;
		}
    }
	else
	{
		printk("%s: invalid rw_mode\n", __func__);
	}

    return 0;
}

int stub_usb_ioctl(struct device *dev, u16_t op_code, void *param1, void *param2)
{
    return -1;
}

static int _stub_usb_raw_rw(struct device *dev, u8_t *buf, u32_t data_len, u32_t rw_mode)
{
	return -1;
}

static int _stub_usb_close(struct device *dev)
{
    return usb_stub_exit();
}

static int _stub_usb_open(struct device *dev)
{
    return usb_stub_init();
}

static const struct stub_driver_api usb_stub_driver_api =
{
    .open = _stub_usb_open,
    .close = _stub_usb_close,
    .write = _stub_usb_write,
    .read = _stub_usb_read,
    .raw_rw = _stub_usb_raw_rw,
    .ext_rw = _stub_usb_ext_rw,
    .ioctl = stub_usb_ioctl,
};

static int _stub_usb_init(const struct device *dev)
{
    struct stub_usb_data_t *stub = dev->data;

    stub->stub_usb_timeout = 500;

    return 0;
}

static struct stub_usb_data_t stub_usb_data;

#if DT_NODE_HAS_STATUS(USBSTUBNODE, okay)
DEVICE_DT_DEFINE(USBSTUBNODE,
			&_stub_usb_init, NULL,
			&stub_usb_data, NULL,
			PRE_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE,
			&usb_stub_driver_api);
#else 
DEVICE_DEFINE(usb_stub, CONFIG_STUB_DEV_USB_NAME,
            &_stub_usb_init, NULL, &stub_usb_data, NULL,
		    POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &usb_stub_driver_api);
#endif


