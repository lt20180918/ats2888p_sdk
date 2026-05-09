/*
*******************************************************************************
*                                ACTOS
*                               boot5130.h
*
*                (c) Copyright 2019, Actions Co,Ltd.
*                        All Right Reserved
*
* File:
* By:
* Version:v0.1
* Update Data:2019-12-5  9:16:27
*******************************************************************************
*/

#ifndef __BOOTLARK_H__
#define __BOOTLARK_H__

#include "stdio.h"
#include "stdarg.h" 
#include "types.h" 


#define IMAGE_VADDR		        (0x10000000)
#define PARAM_PARITION_VADDR    (0x12000000)
#define IMAGE_MIRROR_VADDR      (0x13000000)

//image maigc (ACTH)
#define IMAGE_MAGIC0            (0x48544341)
#define IMAGE_MAGIC1            (0x41435448)

/* image head 0x38 size */
typedef struct image_head {
	uint32_t  ih_magic0;
	uint32_t  ih_magic1;   //
	uint32_t  ih_load_addr;    /*load addr, include header*/
	uint8_t   ih_name[8];  //
	uint32_t  ih_entry;
	uint32_t ih_img_size;
	uint32_t ih_img_chksum;   /*if not sign, use check sum��ih_img_size not include header */ 
	uint32_t ih_hdr_chksum;      /* include header. */
	uint16_t ih_hdr_size;       /* Size of image header (bytes). */
	uint16_t ih_ptlv_size;   /* Size of protected TLV area (bytes). */
	uint16_t ih_tlv_size;    /*tlv size*/
	uint16_t ih_version;       
	uint32_t ih_flags;            
	uint8_t  ih_ext_ictype[7];
	uint8_t  ih_storage_type;   // mbrec
}image_head_t;


int create_mapping(int id, unsigned int nor_addr, unsigned int cpu_addr, int enable_crc, int enable_rand);
void clear_mapping(int id);
int system_mirror_check(void);
void system_boot(void);
int partition_table_init(void);

#endif	/* __BOOTLARK_H__ */

