/**
 *  ***************************************************************************
 *  Copyright (c) 2014-2020 Actions (Zhuhai) Technology. All rights reserved.
 *
 *  \file       soc_cache.c
 *  \brief      spinor0 cache interface
 *  \author     liaotianyang
 *  \version    1.00
 *  \date       2020/10/24
 *  ***************************************************************************
 *
 *  \History:
 *  Version 1.00
 *       Initial release
 */

#include <boot.h>
#include <types.h>
#include <partition/partition.h>


const char system_partition[] = "fw0_sys";
const char system_mirror_partition[] = "fw1_sys";
const char recovery_partition[] = "fw0_rec";
const char system_temp_partition[] = "fw0_temp";

uint32_t checksum32_add(uint32_t *data, uint32_t words)
{
    uint32_t sum = 0, i;

    for (i = 0; i < words; i++) {
        sum += data[i];
    }

    return sum;
}

int part_crc_is_enabled(const struct partition_entry *part)
{
    return (part->flag & 0x1) ? 1 : 0;
}

int part_rand_is_enabled(const struct partition_entry *part)
{
    return (part->flag & 0x2) ? 1 : 0;
}

int app_image_check(uint32_t *buf, uint32_t *boot_offset)
{
	uint32_t run_addr, ck_sum, run_off;
	int err_code = 0;
	image_head_t *head;
	
	head = (image_head_t *)&buf[0];	
	run_off = 0x204;
	
	if(head->ih_magic0 != IMAGE_MAGIC0 || head->ih_magic1 != IMAGE_MAGIC1){
		head = (image_head_t *)&buf[0x200/4];
		if(head->ih_magic0 != IMAGE_MAGIC0 || head->ih_magic1 != IMAGE_MAGIC1){
			head = (image_head_t *)&buf[0];
			if(head->ih_img_size != 0){ //  not keil download
				err_code = 1;
				return err_code;
			}
		}else{
			run_off = 4;
		}
	}
	
	run_addr = buf[run_off/4];
	if ((run_addr < IMAGE_VADDR) || ((run_addr & 0x1) != 1)){
		err_code = 2;
		return err_code;
	}
	
	if(boot_offset != NULL) {
		*boot_offset = run_off-4;
	}
	
	if(0xFFFFFFFF != checksum32_add((uint32_t*)head, head->ih_hdr_size/4)) {
		err_code = 3;
		return err_code;
	}
	
	if(run_off == 0x204) {
		//ota_app.bin
		ck_sum = checksum32_add(buf+head->ih_hdr_size/4, head->ih_img_size/4) + head->ih_img_chksum;
	}else{
		//app.bin
		ck_sum = checksum32_add(buf, head->ih_img_size/4) - head->ih_hdr_chksum;
	}
	
	if(ck_sum != 0xFFFFFFFF){
		err_code = 4;
		return err_code;
	}
	
	return 0;
}




typedef void (*func_entry_t)(void);

/* system boot */
void system_boot(void)
{
	int result;
	uint32_t boot_offset = 0xffffffff;
    const struct partition_entry *part;

    clear_mapping(3);

    part = partition_get_part(PARTITION_FILE_ID_SYSTEM);
    create_mapping(3, part->offset, IMAGE_VADDR, part_crc_is_enabled(part), part_rand_is_enabled(part));

	//check system part
	result = app_image_check((uint32_t *)IMAGE_VADDR, &boot_offset);
	if ((result) || (0xffffffff == boot_offset)) {
		clear_mapping(3);
		printf("system part check fail: %d, go to adfu!\n", result);
	} else {
		printf("map addr: %x, boot offset %x\n", IMAGE_VADDR, boot_offset);
		printf("system part check pass, boot!\n");
		uint32_t *p = (uint32_t *)(IMAGE_VADDR + boot_offset);
		printf("0x%04x 0x%04x 0x%04x 0x%04x 0x%04x 0x%04x 0x%04x 0x%04x\n", p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7]);
	}
}

