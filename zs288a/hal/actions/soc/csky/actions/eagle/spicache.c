/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief SPICACHE profile interface for Actions SoC
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include "soc.h"
#include "spicache.h"


#ifdef CONFIG_SOC_SPICACHE_PROFILE
static void spicache_update_profile_data(struct spicache_profile *profile)
{
	if (!profile->spi_id) {
		profile->hit_cnt = sys_read32(SPICACHE_RANGE_ADDR_HIT_COUNT);
		profile->miss_cnt = sys_read32(SPICACHE_RANGE_ADDR_MISS_COUNT);
		profile->total_hit_cnt = sys_read32(SPICACHE_TOTAL_HIT_COUNT);
		profile->total_miss_cnt = sys_read32(SPICACHE_TOTAL_MISS_COUNT);
	} 
}

int spicache_profile_get_data(struct spicache_profile *profile)
{
	if (!profile)
		return -EINVAL;

	spicache_update_profile_data(profile);

	return 0;
}

int spicache_profile_stop(struct spicache_profile *profile)
{
	if (!profile)
		return -EINVAL;

	profile->end_time = k_cycle_get_32();
	spicache_update_profile_data(profile);

	if (!profile->spi_id)
		sys_write32(sys_read32(SPICACHE_CTL) & ~(1 << 4), SPICACHE_CTL);

	return 0;
}

int spicache_profile_start(struct spicache_profile *profile)
{
	if (!profile)
		return -EINVAL;

	if (!profile->spi_id) {
		sys_write32(profile->start_addr, SPICACHE_PROFILE_ADDR_START);
		sys_write32(profile->end_addr, SPICACHE_PROFILE_ADDR_END);
	} 
	profile->start_time = k_cycle_get_32();

	if (!profile->spi_id)
		sys_write32(sys_read32(SPICACHE_CTL) | (1 << 4), SPICACHE_CTL);

	return 0;
}
#endif

int spicache_master_enable(int spi_id, SPI_CACHE_MASTER master_id)
{
	if (!spi_id) {
		if ((master_id >= SPI0_CACHE_MASTER_DMA) && (master_id <= SPI0_CACHE_MASTER_DE))
			sys_write32(sys_read32(SPICACHE_CTL) | (1<<((master_id - SPI0_CACHE_MASTER_DMA) + 9)), SPICACHE_CTL);
	}
	return 0;
}

int spicache_master_disable(int spi_id, SPI_CACHE_MASTER master_id)
{
	if (!spi_id) {
		if ((master_id >= SPI0_CACHE_MASTER_DMA) && (master_id<=SPI0_CACHE_MASTER_DE))
			sys_write32(sys_read32(SPICACHE_CTL) & ~(1<<((master_id - SPI0_CACHE_MASTER_DMA) + 9)), SPICACHE_CTL);
	}
	return 0;
}

int spicache_set_priority(int spi_id, SPI_CACHE_PRIORITY priority)
{
	if (!spi_id) {
		sys_write32((sys_read32(SPICACHE_CTL) & ~(0xf<<20)) | ((priority - SPI0_CACHE_PRIORITY_POLL)<<20), SPICACHE_CTL);
	}
	return 0;
}


void * cache_to_uncache(void *vaddr)
{
	void *pvadr = vaddr;

	if (buf_is_nor(vaddr)) {
		pvadr = (void *) (SPI0_UNCACHE_ADDR + (((uint32_t)vaddr) - SPI0_BASE_ADDR));
	} 
	return pvadr;
}

void * cache_to_unmap_uncache(void *vaddr)
{
	void *pvadr = vaddr;

	if (buf_is_nor(vaddr)) {
		uint32_t vaddr_val = (uint32_t)vaddr;
		if ((vaddr_val & 0xff000000) == CONFIG_FLASH_BASE_ADDRESS) {
			//pvadr = (void *) (SPI0_UNCACHE_ADDR + (vaddr_val - CONFIG_FLASH_BASE_ADDRESS + get_system_phy_addr()));
			pvadr = (void *) (SPI0_UNCACHE_ADDR + (vaddr_val - CONFIG_FLASH_BASE_ADDRESS));
		} else if ((vaddr_val & 0xff000000) == CONFIG_SPI_XIP_VADDR) {
			pvadr = (void *) ((vaddr_val - CONFIG_SPI_XIP_VADDR + SPI0_UNCACHE_ADDR));
		}
	}
	return pvadr;
}

void * cache_to_uncache_by_master(void *vaddr, SPI_CACHE_MASTER master_id)
{
	if ((master_id >= SPI0_CACHE_MASTER_DMA) && (master_id<=SPI0_CACHE_MASTER_DE))
		return cache_to_unmap_uncache(vaddr);

	return cache_to_uncache(vaddr);
}

void * uncache_to_cache(void *paddr)
{
	void *vaddr = paddr;

	if (buf_is_nor_un(paddr)) {
		vaddr = (void *) (SPI0_BASE_ADDR + (((uint32_t)paddr) - SPI0_UNCACHE_ADDR));
	} 
	return vaddr;
}


void * uncache_to_cache_by_master(void *paddr, SPI_CACHE_MASTER master_id)
{
	return uncache_to_cache(paddr);
}


void * uncache_to_wt_wna_cache(void *paddr)
{
	void *vaddr = paddr;

	return vaddr;
}

void * cache_to_wt_wna_cache(void *vaddr)
{
	void *pvadr = vaddr;

	return pvadr;
}

void * wt_wna_cache_to_cache(void *vaddr)
{
	void *pvadr = vaddr;
	
	return pvadr;
}


