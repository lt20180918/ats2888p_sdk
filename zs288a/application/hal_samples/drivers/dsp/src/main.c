/*
 * Copyright (c) 2023 Actions Semiconductor Co., Ltd.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdio.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <dsp.h>
#include <acts_ringbuf.h>



#define  CONFIG_DSP_NAME                "DSP"
#define  DSP_FILE_NAME                  "/NOR:K/MAIN.dsp"

static int dsp_recv_message_handler(struct dsp_msg *message)
{
    printk("recv dsp msg id %d, param1 0x%x, param2 0x%x\n", message->id, message->param1, message->param2);

	switch (message->id) {
	case DSP_CMD_NULL:
		break;
        
	default:
		return -ENOTTY;
	}

	return 0;
}
int main(void)
{
    struct device *dev = NULL;
    uint32_t entry_point = 0;
    int ret;

	/* find dsp device */
	dev = (struct device *)device_get_binding(CONFIG_DSP_NAME);
	if (dev == NULL) {
		printk("cannot find device \"%s\"\n", CONFIG_DSP_NAME);
		return -1;
	}

    ret = dsp_load_image(dev, DSP_FILE_NAME, &entry_point);
	if (ret) {
		printk("failed to load main image \"%s\"\n", DSP_FILE_NAME);
		return -1;
	}
    printk("load dsp image success, entry: 0x%x.\n", entry_point);

    dsp_register_msg_handler(dev, dsp_recv_message_handler);

	int argv[2] = {0x1111aaaa, 0x2222bbbb};
    ret = dsp_poweron(dev, entry_point, 2, argv);
	if (ret) {
		printk("failed to poweron dsp.\n");
		return -1;
	}
    printk("dsp poweron.\n");

    dsp_send_cmd(dev, 0X06, "dsp cmd test", strlen("dsp cmd test"));

	k_sleep(K_MSEC(10));

	struct dsp_msg msg;
	msg.id = 0x15;
	msg.param1 = 0x1234abcd;
	dsp_send_msg(dev, &msg);

	uint32_t debug_info = 0;
	for(int i=0; i<10; i++) {
		dsp_get_debuginfo(dev, i, &debug_info);
		printk("---------> debug tag[%d]: 0x%x\n", i, debug_info);
	}

    while (1)
    {
        ;
    }

    //return 0;
}

