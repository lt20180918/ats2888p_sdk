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

#include <types.h>
#include <sys_io.h>
#include <stdio.h>


#define SPI_CACHE_MAPPING_ADDR0     (0x40010000 + 0x00000300)
#define SPI_CACHE_ADDR0_ENTRY       (0x40010000 + 0x00000304)
#define SPI0_CACHE_INVALIDATE       (0x40014000 + 0x0004)

static void cache_invalid(void)
{
    sys_write32(1, SPI0_CACHE_INVALIDATE);
    while ((sys_read32(SPI0_CACHE_INVALIDATE) & 0x1) == 1) {
        ;
    }
}


/**
 * \brief  spinor0 cache entry create mapping
 * page_mask definition as belown:
 *  - 0: 1MB
 *  - 1: 2MB
 *  - 3: 4MB
 *  - 7: 8MB
 *  ...
 *  - 0x3F: 64MB
 */
int create_mapping(int id, unsigned int nor_addr, unsigned int cpu_addr, int enable_crc, int enable_rand)
{
    uint32_t nor_bus_addr;

    //printf("mapping nor_addr:0x%x, crc:%d, cpu_addr:0x%x\n",nor_addr, enable_crc, cpu_addr);

    if (cpu_addr & (0x1fffff) || cpu_addr < 0x10000000 || cpu_addr > 0x18000000)  {
        /* invalid cpu addr 0x%x for mapping to 1MB, bit[4~20] must be 0 */
        return -1;
    }
    if (nor_addr & (0xfff) )  {
        /* invalid nor_addr  must be 4KB align */
        return -2;
    }

    sys_write32(cpu_addr | 0xf, SPI_CACHE_MAPPING_ADDR0 + 8 * id); //map 16MB

    if (enable_crc) {
        nor_bus_addr = (1u << 31) | nor_addr;
    } else {
        nor_bus_addr = nor_addr;
    }
	
    if (enable_rand) {
        nor_bus_addr = (1u << 30) | nor_bus_addr;
    }	

    sys_write32(nor_bus_addr, SPI_CACHE_ADDR0_ENTRY + 8 * id);

	printf("mapping dev_addr:nor_addr:0x%x, crc:%d, nor_bus_addr:0x%x\n",nor_addr, enable_crc, nor_bus_addr);

    return 0;
}


/**
 * \brief  spinor0 cache entry clear mapping
 */
void clear_mapping(int id)
{
    sys_write32(0x0, SPI_CACHE_MAPPING_ADDR0 + 8 * id);
    sys_write32(0x0, SPI_CACHE_ADDR0_ENTRY + 8 * id);
    cache_invalid();
}

