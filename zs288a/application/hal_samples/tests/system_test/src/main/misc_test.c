/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/sys/printk.h>
#include <zephyr/shell/shell.h>
#include <zephyr/linker/linker-defs.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>
#include <soc.h>
#include <string.h>
#include <stdlib.h>
#include <common.h>
#include <drivers/input/input_dev.h>
#include <drivers/adc.h>
#include <zephyr/sys/byteorder.h>


static void adckey_scan_callback(struct device *dev, struct input_value *val)
{
    if (val->keypad.type != EV_KEY)
    {
        printk("input type %d not support\n", val->keypad.type);
        return;
    }
    printk("adckey type: %d, code:%d, value:%d\n", val->keypad.type, val->keypad.code, val->keypad.value);
}
 static int shell_cmd_adckey(const struct shell *shell, size_t argc, char **argv)
{
	const struct device *dev;
	if (argc !=  2 ) {
		shell_print(shell, "usage:onoff open(close)\n");
		return -1;
	}

	dev = device_get_binding( DEVICE_DT_NAME(ADCKEYNODE));
	if(dev == NULL){
		printk("cannot found key dev %s\n",  DEVICE_DT_NAME(ADCKEYNODE));
		return -1;
	}
	if(!strcmp(argv[1], "open")){
		printk("open adckey=%s\n", DEVICE_DT_NAME(ADCKEYNODE));
		input_dev_enable(dev);
		input_dev_register_notify(dev, adckey_scan_callback);
	}else{
		printk("close adckey\n");
		input_dev_disable(dev);
		input_dev_unregister_notify(dev, adckey_scan_callback);
	}

	return 0;
}

static void onoffkey_scan_callback(struct device *dev, struct input_value *val)
{
    printk("onoffkey type: %d, code:%d, value:%d\n", val->keypad.type, val->keypad.code, val->keypad.value);
}
 static int shell_cmd_offkey(const struct shell *shell, size_t argc, char **argv)
{
	const struct device *dev;
	if (argc !=  2 ) {
		shell_print(shell, "usage:onoff open(close)\n");
		return -1;
	}
	dev = device_get_binding( DEVICE_DT_NAME(ONOFFKEYNODE));
	if(dev == NULL){
		printk("cannot found key dev %s\n",  DEVICE_DT_NAME(ONOFFKEYNODE));
		return -1;
	}
	if(!strcmp(argv[1], "open")){
		printk("open onofkey\n");
		input_dev_enable(dev);
		input_dev_register_notify(dev, onoffkey_scan_callback);
	}else{
		printk("close onofkey\n");
		input_dev_disable(dev);
		input_dev_unregister_notify(dev, onoffkey_scan_callback);
	}
	return 0;
}
 
#define PMUADCNODE	DT_NODELABEL(pmuadc)
 static int shell_cmd_adc_get(const struct shell *shell, size_t argc, char **argv)
 {
	 const struct device *dev;
	 int ret;
	 struct adc_sequence seq;
	 uint8_t adc_buf[4];
	 uint32_t adc_val,  ch;
	 struct adc_channel_cfg ch_cfg = {0};

	 if (argc !=  2 ) {
		 shell_print(shell, "usage:adc channel\n");
		 return -1;
	 }
	 dev = device_get_binding(DEVICE_DT_NAME(PMUADCNODE));
	 if(dev == NULL){
		 printk("cannot found adc dev %s\n",  DEVICE_DT_NAME(PMUADCNODE));
		 return -1;
	 }
	 ch = strtoul(argv[1], NULL, 0);
	 ch_cfg.channel_id = ch;
	 adc_channel_setup(dev, &ch_cfg);
	 seq.channels = BIT(ch); 
	 seq.buffer = &adc_buf[0];
	 seq.buffer_size = sizeof(adc_buf);
	 ret = adc_read(dev, &seq);
	 if(ret < 0){
		 printk("adc read ch=%d fail\n", ch);
		 return -EINVAL;
	 }
	 adc_val = sys_get_le16(seq.buffer);
	 printk("ch%d: adc=%d\n",ch, adc_val);
	 return 0;
 }





SHELL_STATIC_SUBCMD_SET_CREATE(sub_misc,
	SHELL_CMD(adckey, NULL, "adckey open(close)", shell_cmd_adckey),
	SHELL_CMD(onoff, NULL, "onoff open(close)", shell_cmd_offkey),
	SHELL_CMD(adc, NULL, "adc channel", shell_cmd_adc_get),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(misc, &sub_misc, "misc commands", NULL);
