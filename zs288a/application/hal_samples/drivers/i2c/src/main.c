/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/sys/__assert.h>
#include <stdbool.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <drivers/i2c.h>
#include <soc.h>
/*
 * Copyright (c) 2020 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#define I2C0NODE  DT_NODELABEL(i2c0)
#define I2C1NODE  DT_NODELABEL(i2c1)
#define I2C2NODE  DT_NODELABEL(i2c2)
#define I2C3NODE  DT_NODELABEL(i2c3)
#define I2C4NODE  DT_NODELABEL(i2c4)
#define I2C5NODE  DT_NODELABEL(i2c5)

#define MASTER      BIT(4)
#define ADD_BIT_7   BIT(0)
#define SPEED_SHEFT 1
#define SPEED_MASK  (0x7 << SPEED_SHEFT)
#define SPEED(x)    (x << SPEED_SHEFT)

#define SPEED_100    SPEED(1)
#define SPEED_400    SPEED(2)
#define SPEED_1000   SPEED(3)
#define SPEED_3400   SPEED(4)

// #define YL90

#ifndef CONFIG_I2C_SLAVE
/**
 * @file
 * @brief I2C Driver Shell implementation
 */
static int i2c_write_async_done(void *cb_data, struct i2c_msg *msgs,
    uint8_t num_msgs, bool is_err)
{
  printk("i2c_write_async_done!\n");
  return 0;
}
static int i2c_read_async_done(void *cb_data, struct i2c_msg *msgs,
    uint8_t num_msgs, bool is_err)
{
  if(cb_data ==NULL)
    return 0;
  uint8_t *r_str = (uint8_t *)cb_data;
  printk("i2c_read_async_done!\n");
  printk("r_str:%0x, %0x\n",r_str[0],r_str[1]);
  return 0;
}
#endif

#ifdef YL90
static int i2c_write_read_async_done(void *cb_data, struct i2c_msg *msgs,
      uint8_t num_msgs, bool is_err)
{
  if(cb_data ==NULL)
    return 0;
  uint8_t *r_str = (uint8_t *)cb_data;
  printk("i2c_write_read_async_done!\n");
  printk("r_str:%0x, %0x\n",r_str[0],r_str[1]);
  return 0;
}

#define EPROM_ADDR 0x50
static int async_io_i2c_test()
{
  uint8_t ret;
	uint8_t w_str[4] = {0x00, 0x00, 0xA0, 0xA1};
  uint8_t wr_str[2] = {0};
	uint8_t r_str[2] = {0};
  #if DT_NODE_HAS_STATUS(I2C3NODE, okay)
  struct device *const iic_dev_1 = (struct device *)DEVICE_DT_GET(I2C3NODE);
	if (!iic_dev_1) {
		printk("iic1 device not found!");
		return 0;
	}else
	{
		printk("iic1 device has been found!\n");
	}
	ret = i2c_write_async(iic_dev_1, w_str, 4, EPROM_ADDR, i2c_write_async_done, NULL);
  if (ret != 0)
  {
    printk("i2c_write_async failed!\n");
  }
	k_msleep(2);

	ret = i2c_write_read_async(iic_dev_1, EPROM_ADDR, w_str, 2, wr_str, 2, i2c_write_read_async_done, wr_str);
  if (ret != 0)
  {
    printk("i2c_write_read_async failed!\n");
  }

  /* write  inter reg for read addr*/
  ret = i2c_write_async(iic_dev_1, w_str, 2, EPROM_ADDR, i2c_write_async_done, NULL);
  if (ret != 0)
  {
    printk("i2c_write_async failed!\n");
  }
  k_msleep(2);
	ret = i2c_read_async(iic_dev_1, r_str, 2, EPROM_ADDR, i2c_read_async_done, r_str);
  if (ret != 0)
  {
    printk("i2c_read_async failed!\n");
  }
  #else
    printk("can not access i2c3 dev\n");
    return 0;
  #endif
	return 0;

}

static int sync_io_i2c_test()
{
  uint8_t ret;
  uint8_t i;
	uint8_t w_str[4] = {0x00, 0x00, 0xA0, 0xA1};
  uint8_t wr_str[2] = {0};
	uint8_t r_str[2] = {0};
  #if DT_NODE_HAS_STATUS(I2C3NODE, okay)
	struct device *const iic_dev_1 = (struct device *)DEVICE_DT_GET(I2C3NODE);

	if (!iic_dev_1) {
		printk("iic1 device not found!");
		return 0;
	}else
	{
		printk("iic1 device has been found!\n");
	}
	ret = i2c_write(iic_dev_1, w_str, 4, EPROM_ADDR);
  if (ret != 0)
  {
    printk("i2c_write failed!\n");
  }
  k_msleep(2);//device behavior
	ret = i2c_write_read(iic_dev_1, EPROM_ADDR, w_str, 2, wr_str, 2);
  if (ret != 0)
  {
    printk("i2c_write_read failed!\n");
  }
  for(i=0;i<2;i++)
  {
    printk("wr_str[%d]:%0x\n",i,wr_str[i]);
  }

  /* write  inter reg for read addr*/
  ret = i2c_write(iic_dev_1, w_str, 2, EPROM_ADDR);
  if (ret != 0)
  {
    printk("i2c_write failed!\n");
  }
  k_msleep(2);//device behavior
	ret = i2c_read(iic_dev_1, r_str, 2, EPROM_ADDR);
  if (ret != 0)
  {
    printk("i2c_read failed!\n");
  }
  for(i=0;i<2;i++)
  {
    printk("r_str[%d]:%0x\n",i,r_str[i]);
  }
  #else
    printk("can not access i2c3 dev\n");
    return 0;
  #endif
	return 0;

}
#endif

#ifdef CONFIG_I2C_SLAVE
int i2c_slave_write_requested_cb(struct i2c_slave_config *config)
{
	printk("go into write_requested\n");

	return 0;
}

int i2c_slave_read_requested_cb(struct i2c_slave_config *config, uint8_t *val)
{
	printk("go into read_requested\n");
	*val = 0x86;
	return 0;
}

int i2c_slave_write_received_cb(struct i2c_slave_config *config, uint8_t val)
{
	printk("go into write_received\n");
	printk("val:0x%x\n", val);
	return 0;
}

int i2c_slave_read_processed_cb(struct i2c_slave_config *config, uint8_t *val)
{
	printk("go into read_processed\n");
	*val = 0xae;
	return 0;
}

int i2c_slave_stop_cb(struct i2c_slave_config *config)
{
	printk("go into stop\n");

	return 0;
}

struct i2c_slave_callbacks slave_callbacks = {
.write_requested = i2c_slave_write_requested_cb,
.read_requested = i2c_slave_read_requested_cb,
.write_received = i2c_slave_write_received_cb,
.read_processed = i2c_slave_read_processed_cb,
.stop = i2c_slave_stop_cb,
};

struct i2c_slave_config slave_config = {
.address = 0x2b,
.callbacks = &slave_callbacks,
};

static void i2c_slave_test()
{
	printk("\n==== i2c slave mode test====\n");
  #if DT_NODE_HAS_STATUS(I2C1NODE, okay)
	struct device *const iic_dev_1 = (struct device *)DEVICE_DT_GET(I2C1NODE);

	if (!iic_dev_1) {
		printk("iic1 device not found!");
    return;
	}else
	{
		printk("iic1 device has been found!\n");
	}
	i2c_slave_register(iic_dev_1, &slave_config);
  i2c_configure(iic_dev_1, 0x12);
  // i2c_slave_unregister(i2c_0, &slave_config);
  #endif
  return;
}

#else
static void i2c_master_test()
{
  uint8_t w_str[4] = {0xAA,0xBB,0xCC,0xDD};
  uint8_t r_str[4] = {0};
  int ret;
  uint32_t i2c_config = 0;
	printk("\n==== i2c master mode test====\n");
	k_msleep(2);
  #if DT_NODE_HAS_STATUS(I2C1NODE, okay)
	struct device *const iic_dev_1 = (struct device *)DEVICE_DT_GET(I2C1NODE);

	if (!iic_dev_1) {
		printk("iic1 device not found!");
		return;
	}else
	{
		printk("iic1 device has been found!\n");
	}
  i2c_config |= SPEED_400 | MASTER;
  i2c_config &= ~ADD_BIT_7;
  i2c_configure(iic_dev_1, i2c_config);
	i2c_write_async(iic_dev_1, w_str, 4, 0x2b, i2c_write_async_done, NULL);
  k_msleep(20);
	ret = i2c_read_async(iic_dev_1, r_str, 4, 0x2b, i2c_read_async_done, r_str);
  if (ret != 0)
  {
    printk("i2c_read_async failed!\n");
  }
  #endif
  return;
}
#endif

int main(void)
{
  #ifdef CONFIG_I2C_SLAVE
    i2c_slave_test();
  #else
    i2c_master_test();
    #ifdef YL90
      sync_io_i2c_test();
      async_io_i2c_test();
    #endif
  #endif
  return 0;
}