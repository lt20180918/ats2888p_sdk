/*
 * Copyright (c) 2019 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file actdump
 */
#include <string.h>
#include <stdio.h>
#include "actdump.h"
#include "actdbg_storage_port.h"

#ifdef CONFIG_ACTLOG2
#include "actlog.h"
ACTLOG_MODULE_REGISTER(actdump, CONFIG_ACTDUMP_LOG_LEVEL);
#define CONFIG_ACTDUMP_PRINT(...) ACTLOG_ERR(__VA_ARGS__)
#else
#define CONFIG_ACTDUMP_PRINT(...) printk(__VA_ARGS__)
#endif

actdump_inst_t ACTDUMP_SECTION actdump_inst;

ACTDBG_WEAK actdump_addr_t actdump_mem_regions[] = {
    {0, 0} /* End of list */
};

ACTDBG_WEAK uint32_t actdump_get_datetime(uint8_t *buf, int len)
{
    buf[0] = '\0';
    return strlen((const char *)buf);
}
ACTDBG_WEAK void actdump_print_rtc_to_log(void)
{
}
ACTDBG_WEAK void actdump_btcpu_ipmsg(void)
{
    return;
}

ACTDBG_WEAK void *actdump_btcpu_info(void)
{
    return NULL;
}

ACTDBG_WEAK void actdump_mcu_info(mcpu_dbg_t *mcu, const struct arch_esf *esf)
{
    return;
}

static int actdump_stgdev_find(actdbg_backend_t *handle)
{
    const struct actdbg_stgdev_reg *stdev;
    actdump_inst_t *actdump = &actdump_inst;

    if (!handle) {
        return -ACTDBG_ERR_INVAL;
    }

    if ((handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) == 0) {
        return 0;
    }

    stdev = actdbg_stgdev_find(handle, NULL);
    if (stdev == NULL) {
        CONFIG_ACTDUMP_PRINT("dump not find storage\n");
        return -ACTDBG_ERR_INVAL;
    }
    actdump->file_id = actdbg_stgdev_get_index(handle, stdev->type_name);
    CONFIG_ACTDUMP_PRINT("dump fileid=%d\n", actdump->file_id);
    /// actdump->blk_off = ACTDBG_ROUND_UP(actdump->stgdev_reg->base_addr, ACTDUMP_HEADER_BLK_SZ) -
    return 0;
}

static int actdump_backend_output(actdump_inst_t *actdump, uint8_t *buf, uint32_t len)
{
    // int ret;
    // ret =  actdbg_stg_write(actdump->handle, actdump->file_id, buf, len);
    // ACTLOG_INF("dump write id=%d, ret=%d, len=0x%x\n", actdump->file_id, ret, len);
    // return ret;
    return actdbg_backend_direct(actdump->handle, buf, len);
}

static uint32_t actdump_save_mcpu(mcpu_dbg_t *mcpu_dbg, void *mcpu_info)
{
    memset(mcpu_dbg, 0, sizeof(mcpu_dbg_t));

    if (mcpu_info) {
        memcpy(mcpu_dbg, mcpu_info, sizeof(mcpu_dbg_t));
    }

    return sizeof(mcpu_dbg_t);
}

static uint32_t actdump_save_btcpu(btcpu_dbg_t *btcpu_dbg, void *bt_info)
{
    memset(btcpu_dbg, 0, sizeof(btcpu_dbg_t));
    if (bt_info) {
        memcpy(btcpu_dbg->bt_info, bt_info, sizeof(btcpu_dbg->bt_info));
    }

    return sizeof(btcpu_dbg_t);
}

static uint32_t actdump_save_dsp(dsp_dbg_t *dsp_dbg, void *dsp_info)
{
    memset(dsp_dbg, 0, sizeof(dsp_dbg_t));
    if (dsp_info) {
        memcpy(dsp_dbg->dsp_info, dsp_info, sizeof(dsp_dbg_t));
    }

    return sizeof(dsp_dbg_t);
}

// #define ACTDUMP_CHECK_BUF

#ifdef ACTDUMP_CHECK_BUF
static uint8_t ACTDUMP_SECTION save_buffer[4096];
static uint8_t ACTDUMP_SECTION temp_buffer[4096];

extern void print_buffer(const char *addr, int width, int count, int linelen,
                         unsigned long disp_addr);

#endif

void *actdump_memcpy(void *d, const void *s, size_t n)
{
    /* attempt word-sized copying only if buffers have identical alignment */

    unsigned char *d_byte = (unsigned char *)d;
    const unsigned char *s_byte = (const unsigned char *)s;

    if ((((unsigned int)d ^ (unsigned int)s_byte) & 0x3) == 0) {

        /* do byte-sized copying until word-aligned or finished */

        while (((unsigned int)d_byte) & 0x3) {
            if (n == 0) {
                return d;
            }
            *(d_byte++) = *(s_byte++);
            n--;
        };

        /* do word-sized copying as long as possible */

        unsigned int *d_word = (unsigned int *)d_byte;
        const unsigned int *s_word = (const unsigned int *)s_byte;

        while (n >= sizeof(unsigned int)) {
            *(d_word++) = *(s_word++);
            n -= sizeof(unsigned int);
        }

        d_byte = (unsigned char *)d_word;
        s_byte = (unsigned char *)s_word;
    }

    /* do byte-sized copying until finished */

    while (n > 0) {
        *(d_byte++) = *(s_byte++);
        n--;
    }

    return d;
}

static uint32_t actdump_compress_data(actdump_inst_t *actdump, char *input_data, int ilen)
{
    char *src = input_data;
    uint32_t out_sz;

#ifdef ACTDUMP_CHECK_BUF
    uint32_t decompress_size;

    memcpy(save_buffer, src, ilen);
#endif

    actdump_memcpy(actdump->handle->flz_out_buf + actdump->handle->flz_out_buf_size, src, ilen);
    src = (char *)(actdump->handle->flz_out_buf + actdump->handle->flz_out_buf_size);

    // compress buffer
    out_sz =
        actdbg_flz_compress_level(1, actdump->handle->flz_cache, actdump->handle->flz_cache_size,
                                  src, ilen, actdump->handle->flz_out_buf);
    if (out_sz <= 0) {
        CONFIG_ACTDUMP_PRINT("compress error!");
        return 0;
    }

    if (out_sz > ilen) {
        CONFIG_ACTDUMP_PRINT("Warning:compress data %p size 0x%x exceeds input size 0x%x\n",
                             input_data, out_sz, ilen);
    }

#ifdef ACTDUMP_CHECK_BUF
    decompress_size = actdbg_flz_decompress(actdump->handle->flz_out_buf, out_sz, temp_buffer,
                                            sizeof(temp_buffer));
    if (decompress_size <= 0) {
        CONFIG_ACTDUMP_PRINT("decompress error!");
        return 0;
    }

    if (memcmp(src, save_buffer, ilen) != 0) {
        CONFIG_ACTDUMP_PRINT("work addr data changed %p size 0x%x \n", input_data, ilen);
    }

    if (decompress_size != ilen) {
        CONFIG_ACTDUMP_PRINT("data size changed %p size 0x%x 0x%x\n", input_data, ilen,
                             decompress_size);
    }

    if (memcmp(src, temp_buffer, decompress_size) != 0) {
        CONFIG_ACTDUMP_PRINT("input addr %p src 0x%p, size 0x%x decopress size 0x%x out_sz %x\n",
                             input_data, src, ilen, decompress_size, out_sz);
        CONFIG_ACTDUMP_PRINT("orig data:\n");
        print_buffer(input_data, 4, ilen / 4, 16, -1);
        CONFIG_ACTDUMP_PRINT("src data:\n");
        print_buffer(src, 4, ilen / 4, 16, -1);
        CONFIG_ACTDUMP_PRINT("decompress data:\n");
        print_buffer(temp_buffer, 4, decompress_size / 4, 16, -1);
    }
#endif

    return out_sz;
}
static uint32_t actdump_save_block(actdump_inst_t *actdump, char *src, int ilen)
{
    compr_head_t *phead = &actdump->compr_head;
    uint32_t out_sz, byte;

    out_sz = actdump_compress_data(actdump, src, ilen);
    if (out_sz == 0) {
        return 0;
    }

    // fill header
    phead->magic = MAGIC_FLZ;
    phead->hdr_size = sizeof(compr_head_t);
    phead->org_sz = ilen;
    phead->img_sz = out_sz;
    // align output
    byte = (out_sz % 4);
    if (byte > 0) {
        memset(actdump->handle->flz_out_buf + out_sz, 0, 4 - byte);
        out_sz += 4 - byte;
    }

    // write flash
    actdump_backend_output(actdump, (uint8_t *)phead, sizeof(compr_head_t));
    actdump_backend_output(actdump, actdump->handle->flz_out_buf, out_sz);

    return (sizeof(compr_head_t) + out_sz);
}

static int actdump_save_check_img_sz(actdump_inst_t *actdump, int img_sz)
{
    int flash_size;

    if ((actdump->handle->output_mode & ACTDBG_OUTPUT_MODE_BINARY) == 0) {
        return 0;
    }

    flash_size = actdbg_stg_get_total_size(actdump->handle, actdump->file_id);

    // CONFIG_ACTDUMP_PRINT("check flash size %x img sz %x\n", flash_size, img_sz);

    if ((flash_size <= 0) || (flash_size < img_sz)) {
        return -ENOMEM;
    }

    return 0;
}

static uint32_t actdump_save_region(actdump_inst_t *actdump, uint16_t type, actdump_addr_t *addr,
                                    uint32_t img_sz)
{
    actdump_region_t *pregion = &actdump->region;
    uint32_t in_sz, out_sz, in_off;
    uint32_t region_img_sz;

    // fill actdump region header
    memset(pregion, 0, sizeof(actdump_region_t));
    pregion->magic = MAGIC_RAMR;
    pregion->type = type;
    pregion->hdr_sz = sizeof(actdump_region_t);
    pregion->org_sz = addr->next - addr->start;
    pregion->address = addr->start;

    // write actdump region header
    actdump_backend_output(actdump, (uint8_t *)pregion, sizeof(actdump_region_t));

    in_off = 0;
    region_img_sz = img_sz;
    while (in_off < pregion->org_sz) {
        in_sz = pregion->org_sz - in_off;
        if (in_sz > actdump->handle->flz_out_buf_size) {
            in_sz = actdump->handle->flz_out_buf_size;
        }
        out_sz = actdump_save_block(actdump, (char *)(pregion->address + in_off), in_sz);
        if (out_sz <= 0) {
            return 0;
        }
        // next block
        in_off += in_sz;
        pregion->img_sz += out_sz;
        region_img_sz += out_sz;
        if (actdump_save_check_img_sz(actdump, region_img_sz) < 0) {
            CONFIG_ACTDUMP_PRINT("ERROR:save img sz too large 0x%x\n", region_img_sz);
            return -ENOMEM;
        }
    }

    // ACTLOG_INF("[region] type=%d, mem_addr=0x%x, mem_sz=0x%x, img_sz=0x%x\n",
    //	pregion->type, pregion->address, pregion->org_sz, pregion->img_sz);
    CONFIG_ACTDUMP_PRINT("[region] type=%d, mem_addr=0x%x, mem_sz=0x%x, img_sz=0x%x\n",
                         pregion->type, pregion->address, pregion->org_sz, pregion->img_sz);

    return (sizeof(actdump_region_t) + pregion->img_sz);
}

static uint32_t actdump_save_header(actdump_inst_t *actdump, int img_sz, int org_sz)
{
    actdump_head_t *phead = &actdump->head;
    // fill actdump header
    memset(phead, 0, sizeof(actdump_head_t));
    phead->magic = MAGIC_RAMD;
    phead->version = ACTDUMP_VERSION;
    phead->hdr_sz = sizeof(actdump_head_t);
    phead->img_sz = img_sz;
    phead->org_sz = org_sz;

    // get uid & cpuid
    actdump->inc_uid++;
    phead->inc_uid = actdump->inc_uid;
    // Todo
#ifdef CONFIG_FALCON
    phead->cpu_id = ((SCB->CPUID & SCB_CPUID_PARTNO_Msk) >> SCB_CPUID_PARTNO_Pos);
#endif

#ifdef CONFIG_SOC_EAGLE
    phead->cpu_id = 0xC802;
#endif

#ifdef CONFIG_ACTDBG_OSAL_FREERTOS
    phead->cpu_id = 0xA5A5;
#endif

    // get date & time
    actdump_get_datetime(phead->datetime, sizeof(phead->datetime));

    // compute image crc
    // phead->img_chksum = actdump_get_chksum(actdump, offset + phead->hdr_sz, img_sz);

    // compute header crc
    phead->hdr_chksum = actdbg_crc32(0, (const uint8_t *)phead, phead->hdr_sz - 4);

    // write actdump header
    actdump_backend_output(actdump, (uint8_t *)phead, sizeof(actdump_head_t));

    CONFIG_ACTDUMP_PRINT("[header v%d] %s org_sz=0x%x, img_sz=0x%x, uid=%d\n", phead->version,
                         (char *)phead->datetime, phead->org_sz, phead->img_sz, phead->inc_uid);

    return (sizeof(actdump_head_t));
}

static bool actdump_check_head(actdump_head_t *phead)
{
    if (phead->magic == MAGIC_RAMD) {
        if (phead->hdr_chksum == actdbg_crc32(0, (const uint8_t *)phead, phead->hdr_sz - 4)) {
            CONFIG_ACTDUMP_PRINT("[header v%d] %s uid=%d, region=%d\n", phead->version,
                                 (char *)phead->datetime, phead->inc_uid, phead->img_sz);
            return 0;
        }
    }

    CONFIG_ACTDUMP_PRINT("[header] fail magic=0x%x\n", phead->magic);
    return -ENOMEM;
}

static bool actdump_check_region(actdump_region_t *pregion)
{
    if (pregion->magic != MAGIC_RAMR) {
        // ACTLOG_INF("[region] fail magic=0x%x\n", pregion->magic);
        return -ENOMEM;
    }

    if (pregion->hdr_sz != sizeof(actdump_region_t)) {
        // ACTLOG_INF("[region] fail hdr sze=0x%x\n", pregion->hdr_sz);
        return -ENOMEM;
    }

    // ACTLOG_INF("[region] type=%d, mem_addr=0x%x, mem_sz=0x%x\n",pregion->type, pregion->address,
    // pregion->org_sz);
    return 0;
}

static bool actdump_check_compr(compr_head_t *pflz)
{
    if (pflz->magic == MAGIC_FLZ) {
        return 0;
    } else {
        // CONFIG_ACTDUMP_PRINT("[compr] fail magic=0x%x\n", pflz->magic);
        return -ENOMEM;
    }
}

static int actdump_transfer(void *priv_data, uint8_t *data_buf, int data_size,
                            int (*traverse_cb)(void *priv_data, uint8_t *data, uint32_t max_len))
{
    actdump_inst_t *actdump = &actdump_inst;
    uint32_t offset;
    int len, used_size, alen = 0;
    uint32_t *pbuf = (uint32_t *)data_buf;

    used_size = actdbg_output_binary_get_used_size(actdump->handle, actdump->file_id);
    if (used_size < 0) {
        CONFIG_ACTDUMP_PRINT("transfer get size=%d fail\n", used_size);
        return -ACTDBG_ERR_INVAL;
    }
    CONFIG_ACTDUMP_PRINT("transfer size=0x%x\n", used_size);
    offset = 0;
    while (1) {
        len = actdbg_stg_read(actdump->handle, actdump->file_id, offset, pbuf, data_size);
        if (len == 0) {
            break;
        }
        if (traverse_cb) {
            traverse_cb(priv_data, (uint8_t *)pbuf, len);
        }
        alen += len;
        offset += len;
        if (len != data_size) {
            break;
        }
    }
    if (used_size != len) {
        CONFIG_ACTDUMP_PRINT("transfer size=0x%x !=0x%x \n", alen, used_size);
    }

    return 0;
}

static int actdump_find_file_header(uint32_t *buffer, int buffer_size, uint32_t flash_offset)
{
    int bytes_read;

    while (1) {
        bytes_read = actdbg_stg_read(actdump_inst.handle, actdump_inst.file_id, flash_offset,
                                     buffer, buffer_size);
        if (bytes_read != buffer_size) {
            return -1;
        }

        for (int i = 0; i < buffer_size / 4; i++) {
            if (buffer[i] == MAGIC_RAMD) {
                return 0;
            } else {
                return -2;
            }
        }
    }
}

static int actdump_read_header(actdump_head_t *header, uint32_t flash_offset)
{
    int bytes_read = actdbg_stg_read(actdump_inst.handle, actdump_inst.file_id, flash_offset,
                                     (uint32_t *)header, sizeof(actdump_head_t));

    if (bytes_read != sizeof(actdump_head_t)) {
        CONFIG_ACTDUMP_PRINT("actdump read header failed\n");
        return -1;
    }

    return 0;
}

static int actdump_read_region(actdump_region_t *region, uint32_t flash_offset)
{
    int bytes_read = actdbg_stg_read(actdump_inst.handle, actdump_inst.file_id, flash_offset,
                                     (uint32_t *)region, sizeof(actdump_region_t));

    if (bytes_read != sizeof(actdump_region_t)) {
        CONFIG_ACTDUMP_PRINT("actdump read region failed\n");
        return -1;
    }

    return 0;
}

static int actdump_read_compressed_data_header(compr_head_t *header, uint32_t flash_offset)
{
    int bytes_read = actdbg_stg_read(actdump_inst.handle, actdump_inst.file_id, flash_offset,
                                     (uint32_t *)header, sizeof(compr_head_t));

    if (bytes_read != sizeof(compr_head_t)) {
        CONFIG_ACTDUMP_PRINT("actdump read compr header failed\n");
        return -1;
    }

    return 0;
}

int actdump_print_info(uint8_t *data_buf, int data_size)
{
    uint32_t i;

    uint32_t flash_offset = 0;
    uint32_t *buffer = (uint32_t *)data_buf;

    if (actdump_stgdev_find(actdump_inst.handle)) {
        return -1;
    }

    int used_size = actdbg_output_binary_get_used_size(actdump_inst.handle, actdump_inst.file_id);
    if (used_size <= 0) {
        return -2;
    }

    CONFIG_ACTDUMP_PRINT("actdump used size 0x%x\n", used_size);

    while (flash_offset <= used_size) {

        CONFIG_ACTDUMP_PRINT("check head off=0x%x used_size=0x%x\n", flash_offset, used_size);

        if (actdump_find_file_header(buffer, 4, flash_offset)) {
            flash_offset += 4;
            continue;
        }

        if (actdump_read_header(&actdump_inst.head, flash_offset)) {
            flash_offset += 4;
            continue;
        }

        if (actdump_check_head(&actdump_inst.head)) {
            flash_offset += 4;
            continue;
        }

        CONFIG_ACTDUMP_PRINT("find head off=0x%x\n", flash_offset);

        flash_offset += sizeof(actdump_head_t);

        // region segments num
        for (i = 0; i < actdump_inst.head.img_sz; i++) {

            CONFIG_ACTDUMP_PRINT("check region off=0x%x\n", flash_offset);

            if (actdump_read_region(&actdump_inst.region, flash_offset)) {
                continue;
            }

            if (actdump_check_region(&actdump_inst.region)) {
                continue;
            }

            CONFIG_ACTDUMP_PRINT("[region %d] type=%d, mem_addr=0x%x, mem_sz=0x%x \n", i,
                                 actdump_inst.region.type, actdump_inst.region.address,
                                 actdump_inst.region.org_sz);

            flash_offset += sizeof(actdump_region_t);

            while (flash_offset <= used_size) {

                // CONFIG_ACTDUMP_PRINT("check compr off=0x%x\n", flash_offset);

                if (actdump_read_compressed_data_header(&actdump_inst.compr_head, flash_offset)) {
                    break;
                }

                if (actdump_check_compr(&actdump_inst.compr_head)) {
                    break;
                }
#if 0
				CONFIG_ACTDUMP_PRINT("[compr] off=0x%x imgsize=0x%x orgsize=0x%x\n", flash_offset, (uint32_t)ROUND_UP(actdump_inst.compr_head.img_sz, 4), \
					actdump_inst.compr_head.org_sz);
				actdbg_osal_ms_sleep(10);
#endif

                flash_offset += sizeof(compr_head_t) + ROUND_UP(actdump_inst.compr_head.img_sz, 4);
            }

            // CONFIG_ACTDUMP_PRINT("actdump used size 0x%x flash offset %x region %d total %d\n",
            // used_size, flash_offset, i, actdump_inst.head.img_sz);

            // actdbg_osal_ms_sleep(10);
        }
    }

    return 0;
}

#if 0
static int actdump_print_info(uint8_t *data_buf, int data_size)
{
	actdump_inst_t *actdump = &actdump_inst;
	actdump_head_t *phead = &actdump->head;
	actdump_region_t *pregion = &actdump->region;
	compr_head_t *pcompr = &actdump->compr_head;
	uint32_t offset, h_off;
	uint32_t *pbuf = (uint32_t *)data_buf;
	char *ptmp = (char *)pbuf;
	int len, i, used_size, num, clen, tlen;
	if (actdump_stgdev_find(actdump->handle)) {
        ACTLOG_ERR("no device!");
		return -ACTDBG_ERR_EMPTY;
    }
	used_size = actdbg_output_binary_get_used_size(actdump->handle, actdump->file_id);
    if (used_size < 0) {
		CONFIG_ACTDUMP_PRINT("dump get size=0x%x fail\n", used_size);
        return -ACTDBG_ERR_INVAL;
    }
	CONFIG_ACTDUMP_PRINT("dump  size=0x%x\n", used_size);
	offset = 0;
	h_off = 0;
    while (1) { // r
        len = actdbg_stg_read(actdump->handle, actdump->file_id, offset, pbuf, data_size);
        if (len != data_size) {
			CONFIG_ACTDUMP_PRINT("actdbg_stg_read size=0x%x != 0x%x end\n", len, data_size);
        	return -1;
        }
		num = len/4;
		for(i = 0; i < num; i++){
			if(pbuf[i] == MAGIC_RAMD)
				break;
		}
		if(i != num){
			CONFIG_ACTDUMP_PRINT("find head off=0x%x\n", offset+i*4);
			offset += len;
			if(i != 0){
				h_off = num - i;
				memmove(pbuf, &pbuf[i], h_off*4);
				len = actdbg_stg_read(actdump->handle, actdump->file_id, offset, &pbuf[h_off], data_size-h_off*4);
				offset += len;
			}
			break;
		}else{
			offset += len;
		}
    }
	h_off = 0;
	while(1){
		memcpy(phead, ptmp+h_off, sizeof(actdump_head_t));
		if(!actdump_check_head(phead))
			break;
		h_off += sizeof(actdump_head_t);
		ptmp = (char *)pbuf;
		if(phead->org_sz == 0)
			break;

		for(i = 0; i < phead->img_sz; i++){ // region
			memcpy(pregion, ptmp+h_off, sizeof(actdump_region_t));
			if(!actdump_check_region(pregion))
				return -1;
			h_off += sizeof(actdump_region_t);
			while(1) {
				memcpy(pcompr, ptmp+h_off, sizeof(compr_head_t));
				if(!actdump_check_compr(pcompr)){
					break;
				}
				h_off += sizeof(compr_head_t);
				clen = ROUND_UP(pcompr->img_sz, 4);
				num = h_off + clen;
				while (num >  data_size) {
					len = actdbg_stg_read(actdump->handle, actdump->file_id, offset, pbuf, data_size);
					if(len != data_size){
						//CONFIG_ACTDUMP_PRINT("0 size=0x%x != 0x%x flz=0x%x\n", len, ACTDUMP_SECTOR_SZ, clen);
						return -1;
					}
					offset += len;
					num -= len;
				}
				if(num){
					tlen = data_size -num;
					memmove(pbuf, ptmp+num, tlen);
					len = actdbg_stg_read(actdump->handle, actdump->file_id, offset, (uint32_t *)(ptmp+tlen),  num);
					if(len != num){
						//CONFIG_ACTDUMP_PRINT("1 size=0x%x != 0x%x flz=0x%x\n", len, num, clen);
						return -1;
					}
					offset += len;
				}
				h_off = 0;
			}

		}

	}

	return 0;

}
#endif
int actdump_dump(void *priv_data, uint8_t *data_buf, int data_size,
                 int (*traverse_cb)(void *priv_data, uint8_t *data, uint32_t max_len))
{
    if (traverse_cb == NULL) {
        return actdump_print_info(data_buf, data_size);
    } else {
        return actdump_transfer(priv_data, data_buf, data_size, traverse_cb);
    }
}
int actdump_clear(void)
{
    CONFIG_ACTDUMP_PRINT("actdump_clear\n");
    actdbg_stg_clear(actdump_inst.handle, actdump_inst.file_id);
    return 0;
}

int actdump_save(mcpu_dbg_t *mcpu_dbg, int btcpu_info, void *dsp_info)
{
    actdump_inst_t *actdump = &actdump_inst;
    actdump_addr_t *paddr;
    uint32_t out_sz, img_sz, org_sz;

    if (actdump_stgdev_find(actdump->handle)) {
        CONFIG_ACTDUMP_PRINT("no device!\n");
        return -ACTDBG_ERR_EMPTY;
    }

    // save actdump regions
    img_sz = 0;
    org_sz = 0;
    if (mcpu_dbg) {
        img_sz++;
        org_sz += sizeof(mcpu_dbg_t);
    }
    if (btcpu_info) {
        img_sz++;
        org_sz += sizeof(btcpu_dbg_t);
    }
    if (dsp_info) {
        img_sz++;
        org_sz += sizeof(dsp_dbg_t);
    }

    paddr = (actdump_addr_t *)actdump_mem_regions;
    while (paddr->start && paddr->next) {
        out_sz = (paddr->next - paddr->start);
        img_sz++;
        org_sz += out_sz;
        CONFIG_ACTDUMP_PRINT("%d mem_addr=0x%x, mem_sz=0x%x\n", img_sz, (uint32_t)paddr->start,
                             out_sz);
        paddr++;
    }

    // save actdump header
    actdump_save_header(actdump, img_sz, org_sz);

    img_sz = 0;
    org_sz = 0;
    // save maincpu register
    if (mcpu_dbg) {
        actdump_save_mcpu(&actdump->mcpu_dbg, mcpu_dbg);
        actdump->addr_dbg.start = (uintptr_t)&actdump->mcpu_dbg;
        actdump->addr_dbg.next = actdump->addr_dbg.start + sizeof(mcpu_dbg_t);
        out_sz = actdump_save_region(actdump, TYPE_MCPU_DBG, &actdump->addr_dbg, img_sz);
        if (out_sz <= 0) {
            return -ACTDBG_ERR_INVAL;
        }
        // next region
        org_sz += sizeof(mcpu_dbg_t);
        img_sz += out_sz;
    }

    // save btcpu debug info
    if (btcpu_info) {
        // stop btcpu
        actdump_btcpu_ipmsg();
        actdump_save_btcpu(&actdump->btcpu_dbg, actdump_btcpu_info());

        actdump->addr_dbg.start = (uintptr_t)&actdump->btcpu_dbg;
        actdump->addr_dbg.next = actdump->addr_dbg.start + sizeof(btcpu_dbg_t);
        out_sz = actdump_save_region(actdump, TYPE_BTCPU_DBG, &actdump->addr_dbg, img_sz);
        if (out_sz <= 0) {
            return -ACTDBG_ERR_INVAL;
        }

        // next region
        org_sz += sizeof(btcpu_dbg_t);
        img_sz += out_sz;
    }

    // save dsp debug info
    if (dsp_info) {
        actdump_save_dsp(&actdump->dsp_dbg, dsp_info);
		
        actdump->addr_dbg.start = (uintptr_t)&actdump->dsp_dbg;
        actdump->addr_dbg.next = actdump->addr_dbg.start + sizeof(dsp_dbg_t);
        out_sz = actdump_save_region(actdump, TYPE_DSP_DBG, &actdump->addr_dbg, img_sz);
        if (out_sz <= 0) {
            return -ACTDBG_ERR_INVAL;
        }

        // next region
        org_sz += sizeof(dsp_dbg_t);
        img_sz += out_sz;
    }

    // save memory/register with address
    paddr = (actdump_addr_t *)actdump_mem_regions;
    while ((paddr->start != 0) && (paddr->next != 0)) {
        // filter by type
        switch (paddr->filter) {
        case TYPE_MCPU_DBG:
            if (!mcpu_dbg) {
                paddr++;
                continue;
            }
            break;
        case TYPE_BTCPU_DBG:
            if (!btcpu_info) {
                paddr++;
                continue;
            }
            break;
        case TYPE_DSP_DBG:
            if (!dsp_info) {
                paddr++;
                continue;
            }
            break;
        case TYPE_ADDR:
        default:
            break;
        }

        out_sz = actdump_save_region(actdump, TYPE_ADDR, paddr, img_sz);
        if (out_sz <= 0) {
            return -ACTDBG_ERR_INVAL;
        }
        // next region
        org_sz += (paddr->next - paddr->start);
        img_sz += out_sz;
        paddr++;
    }
    CONFIG_ACTDUMP_PRINT("org_sz=0x%x, img_sz=0x%x\n", org_sz, img_sz);

    return 0;
}

ACTDBG_WEAK void actdump_sys_dump(unsigned int reason, const struct arch_esf *esf)
{
    mcpu_dbg_t mcpu_dbg;
    memset(&mcpu_dbg, 0, sizeof(mcpu_dbg_t));
    actdump_mcu_info(&mcpu_dbg, esf);
    actdump_save(&mcpu_dbg, 0, NULL);
}

int actdump_init(actdbg_backend_t *handle)
{
    actdump_inst_t *actdump = &actdump_inst;
    actdump->handle = handle;
    // init TEMP partiton and device
    actdump_stgdev_find(actdump->handle);
    return 0;
}
