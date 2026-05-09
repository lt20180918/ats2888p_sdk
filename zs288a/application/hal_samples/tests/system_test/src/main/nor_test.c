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
#include <zephyr/drivers/flash.h>


#define XIP_TEST_BUF	(unsigned int *)0x10000000
#define XIP_TEST_LEN	0x80000
#define TEST_FAIL_DUMP_LEN  0x1000
 
 static __ramfunc unsigned int nor_check_sum(unsigned int *pbuf, unsigned int len)
 { 	
	 unsigned int ck = 0, i;
	 for(i = 0; i < len/4; i++)
		 ck += pbuf[i];
	 return ck;
 } 
 static __ramfunc void spi0_setup_delaychain( u8_t ns)
 {
 	uint32_t val;
	val = sys_read32(SPI0_DELAYCHAIN);
	val = (val & ~(0x3F << 0)) | (ns << 0);
	sys_write32(val, SPI0_DELAYCHAIN);
	sys_write32(1, SPICACHE_INVALIDATE);
	while ((sys_read32(SPICACHE_INVALIDATE) & 0x1) == 1)
		;
	soc_udelay(100);
 }
 static __ramfunc uint32_t spi0_read_delaychain(void)
{
	return sys_read32(SPI0_DELAYCHAIN)&0x3f;
}

 static __ramfunc int scan_delaytran(uint8_t *delaytran, int num, uint32_t ck)
 {
 	int i;
	uint32_t key, bk_dl ,ck_val;
	bk_dl = spi0_read_delaychain();
	memset(delaytran, 0, num);
	key = irq_lock();
	for(i = 1; i < num; i++){		
		spi0_setup_delaychain(i);
		ck_val = nor_check_sum(XIP_TEST_BUF, XIP_TEST_LEN);
		if(ck_val != ck)
			delaytran[i] = 0;
		else
			delaytran[i] = 1;
		soc_udelay(10);
	}
	spi0_setup_delaychain(bk_dl);
	irq_unlock(key);
	return 0;
 }
 
#define DELAY_CHAIN_NUM		64
 static int shell_cmd_nor_scan(const struct shell *shell, size_t argc, char **argv)
{
	uint8_t delaytran[DELAY_CHAIN_NUM], d_min, d_max;
	uint32_t ck, k;
	ck = nor_check_sum(XIP_TEST_BUF, XIP_TEST_LEN);
	printk("\n ----nor delaytran sacan ck=0x%x:------\n", ck);
	scan_delaytran(delaytran, DELAY_CHAIN_NUM, ck);
	d_max =d_min = 0;
	for (k = 0; k < DELAY_CHAIN_NUM; k++){
		printk("%d,", delaytran[k]);
		if(d_min == 0) {
			if(delaytran[k])
				d_min = k;
		}
		if(delaytran[k])
			d_max = k;
	}
	printk("\n range=%d--%d, best=%d\n", d_min, d_max, (d_min+d_max)/2);
	return 0;
}

#define READ_BLOCK_ONCE  512 
 static int test_read_speed( const struct device *nor_dev, uint32_t	offset,  uint32_t size, uint32_t onelen)
 {
	 uint64_t  start_ms;
	 uint32_t  k, btn_ms;
	 int ret;
	 char *buf = k_malloc(onelen);
	 if(buf == NULL){
		 printk("malloc fail\n");
		 return -1;
	 } 
	 printk("nor read speed size=%d kb, offset=0x%x, onelen=%d\n", size/1024, offset, onelen);

	 start_ms = k_uptime_get();
	 for(k = 0; k < size; k += onelen, offset+=onelen) {
		  ret = flash_read((const struct device *)nor_dev, offset, buf, onelen);
		  if(ret < 0 ) {
			 printk("flash read fail\n");
			 break;
		  }
	 }
	 btn_ms = k_uptime_get() - start_ms;
	 if(btn_ms == 0)
		 btn_ms = 1;
	 k_free(buf);
	 printk("use %d ms, read once=%d,  nor speed =%d kb/s\n", btn_ms, onelen, (size/1024)*1000/btn_ms ); 
	 return 0;
 }
 
 int shell_cmd_test_read_speed(const struct shell *shell, size_t argc, char **argv)
 {
	 uint32_t  offset, onelen, alen;
	 char *pend;
	 const struct device *f_dev;
	 if(argc != 5){
		 shell_print(shell,"fread dev_name(sd/flash/spinand) offset size onelen\n");
		 return -1;
	 }
	 f_dev = device_get_binding(argv[1]);
	 if (!f_dev) {
		 shell_print(shell,"flash %s binding failed!\n", argv[1]);
		 return EINVAL;
	 }
	 offset =  strtoul(argv[2], &pend, 0);
	 alen = strtoul(argv[3], &pend, 0);
	 onelen = strtoul(argv[3], &pend, 0);
	 test_read_speed(f_dev, offset, alen, onelen);
	 return 0;
 }

 extern int print_buf(const struct shell *shell, char *ptr, int len);
 int shell_cmd_flash_read(const struct shell *shell, size_t argc, char **argv)
 {
	 uint32_t  offset, size, alen, ck;
	 char *pend,  *buf;
	 int  ret;
	 const struct device *f_dev;
	 if(argc != 4){
		 shell_print(shell,"fread dev_name(sd/flash/spinand) offset size\n");
		 return -1;
	 }
	 f_dev = device_get_binding(argv[1]);
	 if (!f_dev) {
		 shell_print(shell,"flash %s binding failed!\n", argv[1]);
		 return EINVAL;
	 }
	 offset =  strtoul(argv[2], &pend, 0);
	 size = strtoul(argv[3], &pend, 0);
	 buf = k_malloc(READ_BLOCK_ONCE);
	 if(buf == NULL){
		 shell_print(shell, "malloc fail\n");
		 return -1;
	 }
	 shell_print(shell,"fread: offset=0x%x, size=0x%x\n", offset, size);
	 alen = 0;
	 ck = 0;
	 while(alen < size){
		 ret = flash_read(f_dev, offset, buf, READ_BLOCK_ONCE);
		 if(ret < 0 ) {
			 shell_print(shell, "flash read fail\n");
		 }else{
		 	printk("r offset=0x%x:\n", offset);
			print_buf(shell, buf, READ_BLOCK_ONCE);
		 }
		 offset += READ_BLOCK_ONCE;
		 alen += READ_BLOCK_ONCE;
 	}
	k_free(buf);
	return 0; 
 }


 int shell_cmd_flash_write(const struct shell *shell, 	 size_t argc, char **argv)
 {
	  uint32_t	offset, size, alen, i, val;
	  char *pend;
	  char *buf, ch;
	  int  ret;
	  const struct device *f_dev;
	  if(argc != 4){
		  shell_print(shell,"fwrite dev_name(sd/flash/spinand) offset size\n");
		  return -1;
	  }
	  f_dev = device_get_binding(argv[1]);
	  if (!f_dev) {
		  shell_print(shell,"flash %s binding failed!\n", argv[1]);
		  return EINVAL;
	  }
	  offset =	strtoul(argv[2], &pend, 0);
	  size = strtoul(argv[3], &pend, 0);
	  buf = k_malloc(READ_BLOCK_ONCE);
	  if(buf == NULL){
		  shell_print(shell, "malloc fail\n");
		  return -1;
	  }
	  shell_print(shell,"fwrite: offset=0x%x, size=0x%x\n", offset, size);
	  alen = 0;
	  flash_erase(f_dev, offset, (size+0x1000-1)&0xfff);
	  while(alen < size){
	  	  val =  k_cycle_get_32();
		  for(i = 0; i < READ_BLOCK_ONCE; i++)
		  	buf[i] = val + i;	  	  
		  ret = flash_write(f_dev, offset, buf, READ_BLOCK_ONCE);
		  if(ret < 0 ) {
			  shell_print(shell, "flash read fail\n");
		  }else{
			 printk("w offset=0x%x:\n", offset);
			 print_buf(shell, buf, READ_BLOCK_ONCE);
		  }
		  memset(buf, 0, READ_BLOCK_ONCE);
		  flash_read(f_dev, offset, buf, READ_BLOCK_ONCE);
		  for(i = 0; i < READ_BLOCK_ONCE; i++){
		  		ch =  (val + i);
		  		if(buf[i] != ch){
					printk("err----off=0x%x: 0x%2x != 0x%2x---\n", offset+i, buf[i], ch);
					break;
		  		}
		  }
		  offset += READ_BLOCK_ONCE;
		  alen += READ_BLOCK_ONCE;
	 }
	 k_free(buf);
	 return 0; 
 }
#define SCAN_TEST_SIZE 0x20000
static uint32_t flash_read_checksum(const struct device *nor_dev, uint32_t	offset, char *tbuf)
{
	uint32_t alen, ck;
	alen = 0;
	ck = 0;
	 while(alen < SCAN_TEST_SIZE){
		 flash_read(nor_dev, offset, tbuf, READ_BLOCK_ONCE);
		 offset += READ_BLOCK_ONCE;
		 alen += READ_BLOCK_ONCE;
		 ck += nor_check_sum((uint32_t *)tbuf, READ_BLOCK_ONCE);
	}
	return ck;
}
#include <../drivers/flash/spinor.h>
static int nor_scan_notxip(const struct device *nor_dev, uint32_t	offset, char *tbuf, uint8_t *delaytran, uint32_t ck)
{
 	int i;
	uint32_t key, bk_dl ,ck_val;
	struct spinor_info *sni = DEV_DATA(nor_dev);
	bk_dl = sni->spi.delay_chain;
	memset(delaytran, 0, DELAY_CHAIN_NUM);
	key = irq_lock();
	for(i = 1; i < DELAY_CHAIN_NUM; i++){		
		sni->spi.delay_chain = i;
		ck_val = flash_read_checksum(nor_dev, offset, tbuf);
		if(ck_val != ck)
			delaytran[i] = 0;
		else
			delaytran[i] = 1;
		soc_udelay(10);
	}
	sni->spi.delay_chain = bk_dl;
	irq_unlock(key);

	return 0;
}

int shell_cmd_scan_dev(const struct shell *shell, size_t argc, char **argv)
 {
	  uint32_t	offset, i, alen, ck, off, k;
	  char *pend, *buf;
	  uint8_t delaytran[DELAY_CHAIN_NUM], d_min, d_max;
	  const struct device *f_dev;
	  if(argc != 3){
		  shell_print(shell,"scan_dev dev_name(sd/flash/spinand) offset\n");
		  return -1;
	  }
	  f_dev = device_get_binding(argv[1]);
	  if (!f_dev) {
		  shell_print(shell,"flash %s binding failed!\n", argv[1]);
		  return EINVAL;
	  }
	  offset =	strtoul(argv[2], &pend, 0);
	  buf = k_malloc(READ_BLOCK_ONCE);
	  if(buf == NULL){
		  shell_print(shell, "malloc fail\n");
		  return -1;
	  }
	  shell_print(shell,"scan_dev: offset=0x%x\n", offset);
	  alen = 0;
	  ck = 0;
	  off = offset;
	  flash_erase(f_dev, off, SCAN_TEST_SIZE);
	  while(alen < SCAN_TEST_SIZE){
		  for(i = 0; i < READ_BLOCK_ONCE; i++)
		  	buf[i] =  k_cycle_get_32() + i;	  	 
		  flash_write(f_dev, off, buf, READ_BLOCK_ONCE);
		  off += READ_BLOCK_ONCE;
		  alen += READ_BLOCK_ONCE;
		  ck += nor_check_sum((uint32_t *)buf, READ_BLOCK_ONCE);
	 }
	printk("\n ----nor delaytran sacan ck=0x%x:------\n", ck);	
	nor_scan_notxip(f_dev, offset, buf, delaytran, ck);
	d_max =d_min = 0;
	for (k = 0; k < DELAY_CHAIN_NUM; k++){
		printk("%d,", delaytran[k]);
		if(d_min == 0) {
			if(delaytran[k])
				d_min = k;
		}
		if(delaytran[k])
			d_max = k;
	}
	printk("\n range=%d--%d, best=%d\n", d_min, d_max, (d_min+d_max)/2);	  
	k_free(buf);
	return 0;
 }

SHELL_STATIC_SUBCMD_SET_CREATE(sub_nor,
	SHELL_CMD(nor_scan, NULL, "nor_scan", shell_cmd_nor_scan),
	SHELL_CMD(fread, NULL, "fread dev_name(sd/flash/spinand) offset size", shell_cmd_flash_read),
	SHELL_CMD(fwrite, NULL, "fwrite dev_name(sd/flash/spinand) offset size", shell_cmd_flash_write),
	SHELL_CMD(nor_speed, NULL, "nor_speed dev_name(sd/flash/spinand) offset size onelen", shell_cmd_test_read_speed),
	SHELL_CMD(scan_dev, NULL, "scan_dev dev_name(sd/flash/spinand) offset", shell_cmd_scan_dev),
	
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(nor, &sub_nor, "nor commands", NULL);
