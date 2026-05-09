/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/sys/printk.h>
#include <zephyr/shell/shell.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <string.h>
#include <stdlib.h>
#include <drivers/dvfs.h>
#include <soc.h>
#include <zephyr/drivers/flash.h>
#include <partition/partition.h>
#include <brom_interface.h>
#include "../../hal/actions/drivers/flash/spinor.h"

#define SPINOR	DT_NODELABEL(spinor)
#define SPINOR2	DT_NODELABEL(spinor2)
#define PROP(prop)	DT_PROP_OR(SPINOR, prop, 0)
#define PROP2(prop)	DT_PROP_OR(SPINOR2, prop, 1)
#define UDISK_VADDR      (0x13000000)
#if defined(CONFIG_SOC_FALCON) || defined(CONFIG_SOC_FALCON2)
#define SPI0_CACHE_INVALIDATE       (0x40014000 + 0x0004)
#elif defined CONFIG_SOC_EAGLE
#define SPI0_CACHE_INVALIDATE       (0xC0014000 + 0x0004)
#endif
#define MAX_TEST_LEN	0x8000
#define RECORD_NUM  10
#define ONCE_TEST_SIZE  0x10000

#define DELAY_CHAIN_NUM		64

uint32_t NOR_MAX_SIZE;
uint32_t READ_BLOCK_ONCE;
uint32_t nor_psram_buf[MAX_TEST_LEN/4];
uint32_t nor_tmp_buf[MAX_TEST_LEN/4];
static uint32_t rand_data_buf[MAX_TEST_LEN/4];

uint64_t test_size;
static uint32_t record_cmp[3][RECORD_NUM];
static uint32_t record_num, g_loop;

static uint8_t use_flash;
static int dvfs_level_id;
static struct k_work  dvfs_work;
volatile bool b_dvfs_test, b_dvfs_set;
static uint32_t g_test_offset, g_test_size;

const struct device *nor_dev = NULL;
#if defined(CONFIG_SOC_FALCON) || defined(CONFIG_SOC_FALCON2)
#define DVFS_NUM_LEVEL  5
const uint32_t g_dvfs_nor[DVFS_NUM_LEVEL] = {DVFS_LEVEL_S2, DVFS_LEVEL_NORMAL, DVFS_LEVEL_PERFORMANCE, DVFS_LEVEL_MID_PERFORMANCE, DVFS_LEVEL_HIGH_PERFORMANCE};
#elif defined CONFIG_SOC_EAGLE
#define DVFS_NUM_LEVEL  7
const uint32_t g_dvfs_nor[DVFS_NUM_LEVEL] = {DVFS_LEVEL_S2, DVFS_LEVEL_SYS, DVFS_LEVEL_NORMAL, DVFS_LEVEL_PERFORMANCE, DVFS_LEVEL_MID_PERFORMANCE, DVFS_LEVEL_HIGH_PERFORMANCE, DVFS_LEVEL_ULTRA_PERFORMANCE};
#endif

uint32_t get_partition_offset(uint8_t sid, uint8_t id)
{
    const struct partition_entry *parti;

    parti = partition_get_stf_part(sid, id);
    if (parti != NULL) {
        printk("part %d offset=0x%x\n", id, parti->offset);
        return (parti->offset);
    }
    printk("get part %d offset err!\n", id);

    return 0;
}

uint32_t get_partition_size(uint8_t sid, uint8_t id)
{
    const struct partition_entry *parti;

    parti = partition_get_stf_part(sid, id);
    if (parti != NULL) {
        printk("part %d size=0x%x\n", id, parti->size);
        //boundary limit
        return (((parti->size) > NOR_MAX_SIZE) ? (NOR_MAX_SIZE - parti->offset) : (parti->size));
    }
    printk("get part %d size err!\n", id);

    return 0;
}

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

    if (cpu_addr & (0x1fffff) || cpu_addr < 0x10000000 || cpu_addr > 0x18000000)  {
        /* invalid cpu addr 0x%x for mapping to 1MB, bit[4~20] must be 0 */
        printk("func %s -c %d \n", __func__, __LINE__);
        return -1;
    }
    if (nor_addr & (0xfff) )  {
        /* invalid nor_addr  must be 4KB align */
        printk("func %s -c %d \n", __func__, __LINE__);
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

    printk("mapping dev_addr:nor_addr:0x%x, crc:%d, nor_bus_addr:0x%x\n", nor_addr, enable_crc, nor_bus_addr);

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

static void record_err_data(uint32_t off, uint32_t nor_val, uint32_t ok_val)
{
    if (record_num < RECORD_NUM) {
        record_cmp[0][record_num] = off;
        record_cmp[1][record_num] = nor_val;
        record_cmp[2][record_num] = ok_val;
        record_num++;
    }
}

static int nor_read_speed(const struct shell *shell, const struct device *nor_dev, uint32_t  offset,  uint32_t size)
{
    uint64_t start_ms;
    uint32_t k, btn_ms;
    int ret;
    char *buf = (char *)nor_psram_buf;  // k_malloc(READ_BLOCK_ONCE);

    shell_print(shell, "spinor read speed size=%d KB, offset=0x%x\n", size/1024, offset);

    start_ms = k_uptime_get();
    for (k = 0; k < size; k += READ_BLOCK_ONCE, offset += READ_BLOCK_ONCE) {
        ret = flash_read((const struct device *)nor_dev, offset, buf, READ_BLOCK_ONCE);
        if (ret < 0) {
            shell_print(shell, "flash read fail\n");
            break;
        }
    }
    btn_ms = k_uptime_get() - start_ms;
    if (btn_ms == 0)
        btn_ms = 1;

    shell_print(shell, "use %d ms, read once=%d,  nor speed =%d KB/s\n", btn_ms, READ_BLOCK_ONCE, (size/1024)*1000/btn_ms);

    return 0;
}

static int nor_erase_speed(const struct shell *shell, const struct device *nor_dev, uint32_t  offset,  uint32_t size, bool b_bk)
{
    uint64_t start_ms;
    uint32_t k, btn_ms;
    int ret;

    if (b_bk) {
        start_ms = k_uptime_get();
        ret =  flash_erase(nor_dev, offset, size);
        if (ret < 0) {
            shell_print(shell, "flash erase fail\n");
        }
        btn_ms = k_uptime_get() - start_ms;
        if(btn_ms == 0)
            btn_ms = 1;
        shell_print(shell, "block erase use %d ms, erase speed=%d KB/s\n", btn_ms,  (size/1024)*1000/btn_ms);
    } else {
        start_ms = k_uptime_get();
        for (k = 0; k < size; k += 4*1024) {
            ret =  flash_erase(nor_dev, offset+k, 4*1024);
            if (ret < 0 ) {
                shell_print(shell, "flash erase fail\n");
            }
        }
        btn_ms = k_uptime_get() - start_ms;
        if(btn_ms == 0)
            btn_ms = 1;
        shell_print(shell, "sector erase use %d ms, erase speed=%d KB/s\n", btn_ms,  (size/1024)*1000/btn_ms);
    }

    return 0;
}

static int nor_write_speed(const struct shell *shell, const struct device *nor_dev, uint32_t  offset,  uint32_t size)
{
    uint64_t start_ms;
    uint32_t k, btn_ms, off, i;
    int ret;
    uint32_t *buf = nor_psram_buf;

    for (k = 0; k < READ_BLOCK_ONCE/4; k++)
        buf[k] = k;
    shell_print(shell, "spinor write speed test, size=%d KB, offset=0x%x\n", size/1024, offset);
    off = offset;

    start_ms = k_uptime_get();
    for (k = 0; k < size; k += READ_BLOCK_ONCE, offset += READ_BLOCK_ONCE) {
        ret = flash_write(nor_dev, offset, buf, READ_BLOCK_ONCE);
        if (ret < 0) {
            shell_print(shell, "flash write fail\n");
            break;
        }
    }
    btn_ms = k_uptime_get() - start_ms;
    if (btn_ms == 0)
        btn_ms = 1;
    shell_print(shell, "use %d ms, write once=%d,  nor speed =%d KB/s\n", btn_ms, READ_BLOCK_ONCE, (size/1024)*1000/btn_ms);

    shell_print(shell,"--cmp write and read---\n");
    for (k = 0; k < size; k += READ_BLOCK_ONCE, off += READ_BLOCK_ONCE) {
        ret = flash_read(nor_dev, off, buf, READ_BLOCK_ONCE);
        if (ret < 0) {
            shell_print(shell, "flash read fail\n");
            break;
        }
        for (i = 0; i < READ_BLOCK_ONCE/4; i++) {
            if (buf[i] != i) {
                shell_print(shell, "cmp fail: off=0x%x,val=0x%x != 0x%x\n", (off+i*4), buf[i], i);
                break;
            }
        }
    }
    shell_print(shell, "---spinor write speed test finshed ---\n");

    return 0;
}

static __ramfunc int spinor_read_cmp(uint32_t size)
{
    uint32_t i;
    int ret = 0;
    uint32_t *buf = (uint32_t *)UDISK_VADDR;
    uint32_t *buf_src = nor_psram_buf;

    for (i = 0; i < size/4; i++) {
        if (buf[i] != buf_src[i]) {
            ret = -1;
        }
    }

    return ret;
}

static int nor_write_read_cmp(uint32_t offset,  uint32_t size, uint32_t randval)
{
    uint32_t k, off, i, val;
    int ret,fun_ret = 0;
    uint32_t *buf = nor_psram_buf;
    uint32_t *buf_tmp = nor_psram_buf;

    if (!nor_dev) {
        printk("spinor dev binding failed!\n");
        return -EINVAL;
    }
    printk("spinor write read cmp test, size=%d KB, offset=0x%x\n", size/1024, offset);
    ret =  flash_erase(nor_dev, offset, size);
    if (ret < 0) {
        printk("flash erase fail\n");
        fun_ret = -1;
    }

    for (k = 0, off = offset ; k < size; k += READ_BLOCK_ONCE, off += READ_BLOCK_ONCE) {
        for (i = 0; i < READ_BLOCK_ONCE/4; i++)
            buf[i] = (k*i + off + randval) ^ rand_data_buf[i];
        ret = flash_write(nor_dev, off, buf, READ_BLOCK_ONCE);
        if (ret < 0) {
            printk("flash write fail\n");
            fun_ret = -1;
            break;
        }
    }
    printk("---cmp write and read blk=%d---\n", READ_BLOCK_ONCE);
    for (k = 0, off = offset ; k < size; k += READ_BLOCK_ONCE, off += READ_BLOCK_ONCE) {
        ret = flash_read(nor_dev, off, buf_tmp, READ_BLOCK_ONCE);
        if (ret < 0) {
            printk("flash read fail\n");
            fun_ret = -1;
            break;
        }
        for (i = 0; i < READ_BLOCK_ONCE/4; i++) {
            val = (k*i + off + randval) ^ rand_data_buf[i];
            if (buf_tmp[i] != val) {
                printk("cmp fail: off=0x%x,val=0x%x != 0x%x\n", (off+i*4), buf_tmp[i], val);
                fun_ret = -1;
                record_err_data(off+i*4, buf_tmp[i], val);
            }
        }
    }
    if (fun_ret == 0)
        printk("---erase->write->read cmp finshed ok---\n");
    else
        printk("---erase->write->read cmp finshed fail---\n");

    return fun_ret;
}

static int shell_spinor_read_speed(const struct shell *shell, size_t argc, char **argv)
{
    uint32_t offset, size;
    char *pend;

    if (!nor_dev) {
        shell_print(shell, "spinor dev binding failed!\n");
        return -EINVAL;
    }

    if (argc == 3) {
        offset =  strtoul(argv[1], &pend, 0);
        size = strtoul(argv[2], &pend, 0);
    } else {
        offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
        size = get_partition_size(use_flash, PARTITION_FILE_ID_UDISK);
    }

    READ_BLOCK_ONCE = 32;
    if (size < READ_BLOCK_ONCE) {
        shell_print(shell,"spinor read speed test size must larger than %d Bytes!\n", READ_BLOCK_ONCE);
        return -EINVAL;
    }
    shell_print(shell,"---spinor read speed test: offset=0x%x, size=0x%x ---\n", offset, size);
    while (READ_BLOCK_ONCE <= MAX_TEST_LEN) {
        if (size > READ_BLOCK_ONCE) {
            nor_read_speed(shell, nor_dev, offset, size);
            READ_BLOCK_ONCE *= 2;
        } else {
            break;
        }
    }

    return 0;
}

static int spinor_erase_write_speed(const struct shell *shell, uint32_t read_once, uint32_t offset, uint32_t size, bool b_bk)
{
    READ_BLOCK_ONCE = read_once;
    if (size < READ_BLOCK_ONCE) {
        shell_print(shell,"size must larger than %d Bytes.\n", READ_BLOCK_ONCE);
        return 0;
    }
    nor_erase_speed(shell, nor_dev, offset, size, b_bk);
    nor_write_speed(shell, nor_dev, offset, size);
    return 0;
}

static int shell_spinor_erase_write_speed(const struct shell *shell, size_t argc, char **argv)
{
    uint32_t offset, size, i;
    char *pend;

    if (!nor_dev) {
        shell_print(shell, "spinor dev binding failed!\n");
        return -EINVAL;
    }
    if (argc == 3) {
        offset =  strtoul(argv[1], &pend, 0);
        size = strtoul(argv[2], &pend, 0);
    } else {
        offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
        size = get_partition_size(use_flash, PARTITION_FILE_ID_UDISK);
    }
    shell_print(shell,"---spinor erase write speed test : offset=0x%x, size=0x%x ---\n", offset, size);

    for(i = 64; i <= (64*1024); i*=2) {
        if (i % 4096 == 0) {
            spinor_erase_write_speed(shell, i, offset, size, true);
        } else {
            spinor_erase_write_speed(shell, i, offset, size, false);
        }
    }

    return 0;
}

#ifdef CONFIG_SPINOR_SECURITY_REGISTERS

static unsigned int g_tmp_buf[256];
#define NOR_UID_BYTE                    16
#define NOR_SE_PAGE_SIZE  				256
#define NOR_SE_PAGE_MASK 				(NOR_SE_PAGE_SIZE-1)
#define NOR_SE_MAX_SIZE_EACH_REGN	  	1024

static int shell_spinor_security_registers_test(const struct shell *shell, size_t argc, char **argv)
{
    unsigned int start_ms,end_ms, i, k;
    unsigned int *pb = g_tmp_buf;
    unsigned int offset = 200;

    if (!nor_dev) {
        printk("spinor dev binding failed!\n");
        return -EINVAL;
    }

    spinor_uniqueid_read(nor_dev, pb, NOR_UID_BYTE);
    shell_print(shell, "uid=0x%x, 0x%x, 0x%x, 0x%x\n", pb[0], pb[1], pb[2], pb[3]);

    for (i = 1; i < 4; i++) {// test security1-security3
        start_ms = k_cycle_get_32();
        spinor_security_registers_erase(nor_dev, i);
        end_ms = k_cyc_to_ms_near32(k_cycle_get_32() - start_ms) ;
        shell_print(shell, "scurity erase %d use=%d ms\n", i, end_ms);
        spinor_security_registers_read(nor_dev, i, offset,  pb, NOR_SE_PAGE_SIZE);
        
        for (k = 0; k < NOR_SE_PAGE_SIZE/4; k++) {// check erase ok
            if(pb[k] != 0xffffffff) {
                shell_print(shell, "erase check fail %d : off=0x%x, 0x%x!=0xffffffff\n", i, k*4, pb[k]);
                break;
            }
        }
        
        for (k = 0; k < NOR_SE_PAGE_SIZE/4; k++) {
            pb[k] = k + 0x12345600*i;
        }

        start_ms = k_cycle_get_32();
        spinor_security_registers_write(nor_dev, i, offset, pb, NOR_SE_PAGE_SIZE);
        end_ms = k_cyc_to_ms_near32(k_cycle_get_32() - start_ms) ;
        shell_print(shell, "scurity write 1KB %d use=%d ms\n", i, end_ms);
    }

    for (i = 1; i < 4; i++) {
        memset(pb, 0, NOR_SE_PAGE_SIZE);
        spinor_security_registers_read(nor_dev, i, offset,  pb, NOR_SE_PAGE_SIZE);
        for (k = 0; k < NOR_SE_PAGE_SIZE/4; k++) {
            if (pb[k] != k + 0x12345600*i) {
                shell_print(shell, "scurity read cmp fail:%d,off=0x%x,0x%x!=0x%x\n", i, k*4, pb[k], k + 0x12345600*i);
                break;
            }
        }
    }
    shell_print(shell, "secutrity test finished\n");

    //security1 otp, for test only!
    shell_print(shell, "secutrity lock test locking security1... \n");
	spinor_security_registers_lock(nor_dev, 1);
    shell_print(shell, "secutrity lock test lock security1 finished! \n");
    //erase security1 and readback security1 registers check
	spinor_security_registers_erase(nor_dev, 1);
	memset(pb, 0, NOR_SE_PAGE_SIZE);
	spinor_security_registers_read(nor_dev, 1, offset,  pb, NOR_SE_PAGE_SIZE);
	for (k = 0; k < NOR_SE_PAGE_SIZE/4; k++) {
		if (pb[k] != k + 0x12345600*1) {
			shell_print(shell, "scurity read cmp fail:%d,off=0x%x,0x%x!=0x%x\n", 1, k*4, pb[k], k + 0x12345600*1);
			shell_print(shell, "security registers lock test lock security1 failed!\n");
			break;
		}
	}
	shell_print(shell, "secutrity registers lock test lock security1 check finished\n");

    return 0;
}
#endif

static int shell_use_flash(const struct shell *shell, size_t argc, char **argv)
{
    uint8_t fid = 0;
    char *pend;
    struct spinor_info *sni;
    unsigned char cid;

    if (argc == 2) {
        fid = strtoul(argv[1], &pend, 0);
        if (fid != 0 && fid != 2) {
            shell_print(shell, "params err! flash id %d should be 0 or 2!\n", fid);
            return -EINVAL;
        }
    } else {
        fid = 0;
    }

    switch(fid) {
        case 0:
        default:
            nor_dev = DEVICE_DT_GET_OR_NULL(SPINOR);
            shell_print(shell, "use system nor.\n");
            use_flash = STORAGE_ID_NOR;
            break;
        case 2:
            nor_dev = DEVICE_DT_GET_OR_NULL(SPINOR2);
            shell_print(shell, "use data nor.\n");
            use_flash = STORAGE_ID_DATA_NOR;
            break;
    }

    if (!nor_dev) {
        printk("spinor dev binding failed!\n");
        return -EINVAL;
    }

    sni = DEV_DATA(nor_dev);
    cid = (sni->chipid & 0xff0000)>>16;
    if (cid == 25) {
        NOR_MAX_SIZE = 0x2000000; //32MB
    } else if (cid == 24) {
        NOR_MAX_SIZE = 0x1000000; //16MB
    } else if (cid == 23) {
        NOR_MAX_SIZE = 0x800000; //8MB
    } else if (cid == 22) {
        NOR_MAX_SIZE = 0x400000; //4MB
    } else if (cid == 21) {
        NOR_MAX_SIZE = 0x200000; //2MB
    }  else {
        printk("spinor capacity err!\n");
        return -EINVAL;
    }

    printk("use delaychain %d \n", sni->spi.delay_chain);

    return 0;
}

static int shell_spinor_set_clk(const struct shell *shell, size_t argc, char **argv)
{
    uint8_t clk = 0;
    char *pend;

    if (!nor_dev) {
        printk("spinor dev binding failed!\n");
        return -EINVAL;
    }

    if (argc == 2) {
        clk = strtoul(argv[1], &pend, 0);
        if (clk == 0 || clk > 100) {
            shell_print(shell, "params err! clk %d should be in range 0 to 100!\n", clk);
            return -EINVAL;
        }
    } else {
        clk = 96;
    }

    if (use_flash == STORAGE_ID_NOR) {
	    clk_set_rate(CLOCK_ID_SPI0, clk * 1000000);
    } else if (PROP2(spi_bus) <= 3) {
	    clk_set_rate(CLOCK_ID_SPI0+PROP2(spi_bus), clk * 1000000);
    } else {
#ifdef CONFIG_SOC_FALCON
        if (PROP2(spi_bus) == 4) {
	        clk_set_rate(CLOCK_ID_SPI4, clk * 1000000);
        } else {
	        clk_set_rate(CLOCK_ID_SPI5, clk * 1000000);
        }
#endif
    }

    return 0;
}

static int shell_spinor_test(const struct shell *shell, size_t argc, char **argv)
{
    uint32_t offset, size;
    char *pend;

    if (argc == 3) {
        offset = strtoul(argv[1], &pend, 0);
        size = strtoul(argv[2], &pend, 0);
    } else {
        offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
        size = get_partition_size(use_flash, PARTITION_FILE_ID_UDISK);
    }
    shell_print(shell,"--- spinor erase->write->read cmp test : offset=0x%x, size=0x%x --- \n", offset, size);
    READ_BLOCK_ONCE = 4096;
    nor_write_read_cmp(offset, size, k_uptime_get());

    return 0;
}

extern void xspi_nor_enable_status_qe(struct spinor_info *sni);
extern void xspi_setup_bus_width(struct spinor_info *sni, u8_t bus_width);
static int shell_spinor_switch_bus_width(const struct shell *shell, size_t argc, char **argv)
{
    char *pend;
    uint8_t use_flash_bak;
    uint32_t offset, size;
    struct spinor_info *sni;

    if (argc == 3) {
        offset = strtoul(argv[1], &pend, 0);
        size = strtoul(argv[2], &pend, 0);
    } else {
        offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
        size = get_partition_size(use_flash, PARTITION_FILE_ID_UDISK);
    }
    shell_print(shell,"--- spinor test offset=0x%x, size=0x%x --- \n", offset, size);

    use_flash_bak = use_flash;
    if (use_flash != STORAGE_ID_NOR) {
        use_flash = STORAGE_ID_NOR;
        //only test mcp spinor.
        nor_dev = DEVICE_DT_GET_OR_NULL(SPINOR);
    }
    sni = DEV_DATA(nor_dev);

    printk("switch to 1x mode\n");
    sni->spi.bus_width = 1;
	sni->spi.flag &= ~SPI_FLAG_SPI_4XIO;
	/* enable 1x mode */
	xspi_setup_bus_width(sni, 1);
#if defined CONFIG_SOC_FALCON
	sys_write32(0x23001, GPION_CTL(0));
	sys_write32(0x23001, GPION_CTL(1));
	sys_write32(0x23001, GPION_CTL(2));
	sys_write32(0x23001, GPION_CTL(3));
    sys_write32(0x1800, GPION_CTL(4));
    sys_write32(0x1800, GPION_CTL(5));
#elif defined CONFIG_SOC_EAGLE
	sys_write32(0x3029, GPION_CTL(0));
	sys_write32(0x3029, GPION_CTL(1));
	sys_write32(0x3029, GPION_CTL(2));
	sys_write32(0x3029, GPION_CTL(3));
	sys_write32(0x1800, GPION_CTL(6));
	sys_write32(0x1800, GPION_CTL(7));
#endif

    READ_BLOCK_ONCE = 4096;
    nor_write_read_cmp(offset, size, k_uptime_get());
    printk("1x mode read write test finished\n");

    printk("switch to 4x mode\n");
    sni->spi.bus_width = 4;
	sni->spi.flag |= SPI_FLAG_SPI_4XIO;
    xspi_nor_enable_status_qe(sni);
	/* enable 1x mode */
	xspi_setup_bus_width(sni, 4);

#if defined CONFIG_SOC_FALCON
    sys_write32(0x23001, GPION_CTL(4));
    sys_write32(0x23001, GPION_CTL(5));
#elif defined CONFIG_SOC_EAGLE
    sys_write32(0x3021, GPION_CTL(6));
    sys_write32(0x3021, GPION_CTL(7));
#endif

    nor_write_read_cmp(offset, size, k_uptime_get());
    printk("4x mode read write test finished\n");

    if (use_flash_bak != STORAGE_ID_NOR) {
        use_flash = use_flash_bak;
        //revert nor_dev.
        nor_dev = DEVICE_DT_GET_OR_NULL(SPINOR2);
    }

    return 0;
}

static void dvfs_nor_work(struct k_work *work)
{
    uint32_t ms;
    if (!b_dvfs_set) {
        printk("dvfs set=%d\n", dvfs_level_id);
        dvfs_set_level(dvfs_level_id, "nor test");
        b_dvfs_set = true;
    } else {
        printk("dvfs unset=%d\n", dvfs_level_id);
        dvfs_unset_level(dvfs_level_id, "nor test");
        b_dvfs_set = false;
        dvfs_level_id = g_dvfs_nor[k_uptime_get()%DVFS_NUM_LEVEL];
    }

    if (b_dvfs_test) {
        ms = k_uptime_get()%1000 + 500;
        k_msleep(ms);
        k_work_submit(&dvfs_work);
    }
}

static int shell_spinor_dvfs(const struct shell *shell,  size_t argc, char **argv)
{
    char *pend;
    uint32_t test_mb, i;

    if (argc < 2) {
        shell_print(shell, "usage:\n");
        shell_print(shell, "dvfs_spinor (start|stop) [offset size]\n");
        return -EINVAL;
    }

    if (strcmp(argv[1], "start") == 0) {
        if (b_dvfs_test) {
            printk("dvfs spinor test already start, please stop first!\n");
            return 0;
        }
        if (argc == 4) {
            g_test_offset = strtoul(argv[2], &pend, 0);
            g_test_size = strtoul(argv[3], &pend, 0);
        } else {
            g_test_offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
            g_test_size = get_partition_size(use_flash, PARTITION_FILE_ID_UDISK);
        }
    } else if (strcmp(argv[1], "stop") == 0) {
        b_dvfs_test = false;
        if (b_dvfs_set) {
            dvfs_unset_level(dvfs_level_id, "nor test");
            b_dvfs_set = false;
        }
        test_mb = test_size>>20;
        printk("stop dvfs spinor test, test %d mb, loop=%d\n", test_mb, g_loop);
        if (record_num) {
            printk("test fail, num=%d\n", record_num);
            for (i = 0; i < record_num; i++) {
                printk("%d cmp fail: off=0x%x, val=0x%x != 0x%x(act)\n", i, record_cmp[0][i], record_cmp[1][i], record_cmp[2][i]);
            }
        }

        return 0;
    } else {
        return -EINVAL;
    }

    record_num = 0;
    test_size = 0;
    g_loop = 0;
    printk("---start dvfs spinor test offset=0x%x, size=0x%x ---\n", g_test_offset, g_test_size);
    b_dvfs_test = true;
    dvfs_level_id = DVFS_LEVEL_NORMAL;
    dvfs_unset_level(dvfs_get_current_level(), "nor test");
    k_work_init(&dvfs_work, dvfs_nor_work);
    k_work_submit(&dvfs_work);

    return 0;
}

static int spinor_data_check(uint32_t offset, uint32_t size, uint32_t randval)
{
    return nor_write_read_cmp(offset, size, randval);
}

static __ramfunc void spinor0_setup_delaychain(u8_t ns)
{
    uint32_t val;
    val = sys_read32(SPI0_DELAYCHAIN);
    val = (val & ~(0x3F << 0)) | (ns << 0);
    sys_write32(val, SPI0_DELAYCHAIN);
    sys_write32(1, SPICACHE_INVALIDATE);
    while ((sys_read32(SPICACHE_INVALIDATE) & 0x1) == 1);
    soc_udelay(100);
}

//delaychain only impact spinor read.
__ramfunc int scan_spinor0_delaytran(uint8_t *delaytran, int num, uint32_t offset, uint32_t size)
{
    int ret, i;
    uint32_t key;
    memset(delaytran, 0, num);
    key = irq_lock();
    for (i = 1; i < num; i++) {
        spinor0_setup_delaychain(i);
        ret = spinor_read_cmp(size);
        if (ret)
            delaytran[i] = 0;
        else
            delaytran[i] = 1;
    }
    spinor0_setup_delaychain(PROP(delay_chain));
    irq_unlock(key);

    return 0;
}

#if DT_NODE_HAS_STATUS(SPINOR2, okay)
static void spinor2_setup_delaychain(u8_t ns)
{
    struct spinor_info *sni = DEV_DATA(nor_dev);
    sni->spi.delay_chain = ns;
    printk("using delaychain %d \n", sni->spi.delay_chain);
    soc_udelay(100);
}
#endif

static int scan_spinor2_delaytran(uint8_t *delaytran, int num, uint32_t offset, uint32_t size, uint32_t randval)
{
#if DT_NODE_HAS_STATUS(SPINOR2, okay)
    int ret, i;

    if (PROP2(spi_bus) != 1 && PROP2(spi_bus) != 2) {
        printk("spi_bus = %d; only support spi1/spi2 now, please check!\n", PROP2(spi_bus));
        return -1;
    }
    memset(delaytran, 0, num);
    for (i = 0; i < num; i++) {
        spinor2_setup_delaychain(i);
        ret = spinor_data_check(offset, size, randval);
        if (ret != 0)
            delaytran[i] = 0;
        else
            delaytran[i] = 1;
    }
    spinor2_setup_delaychain(PROP2(delay_chain));

#endif
    return 0;
}

//dvfs_vdd need re-check.
static int shell_spinor_scan_delaychain(const struct shell *shell,  size_t argc, char **argv)
{
    int i, k;
    uint32_t offset = 0, size = 0;
    uint32_t randval = k_uptime_get();
    uint8_t delaytran[DVFS_NUM_LEVEL][DELAY_CHAIN_NUM], d_min, d_max, d_num=0;

    offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
    size = 0x1000;
    READ_BLOCK_ONCE = 4096;
    if (use_flash == STORAGE_ID_NOR) {
        d_num = DELAY_CHAIN_NUM;
        clear_mapping(4);
        create_mapping(4, offset, UDISK_VADDR, false, false);
    } else {
        d_num = DELAY_CHAIN_NUM / 2;
    }
    printk(" ----spinor delaytran sacan =%d------\n", spinor_data_check(offset, size, randval));

    dvfs_unset_level(dvfs_get_current_level(), "nor test");
    for (i = 0; i < DVFS_NUM_LEVEL; i++) {
        printk("--scan dvfs_level=%d ---\n", g_dvfs_nor[i]);
        dvfs_set_level(g_dvfs_nor[i], "nor test");
        if (use_flash == STORAGE_ID_NOR) {
            scan_spinor0_delaytran(delaytran[i], d_num, offset, size);
        } else {
            scan_spinor2_delaytran(delaytran[i], d_num, offset, size, randval);
        }
        dvfs_unset_level(g_dvfs_nor[i], "nor test");
        printk("\n--scan dvfs_level=%d -finished:", g_dvfs_nor[i]);
        for (k = 0; k < d_num; k++) {
            printk("%d,", delaytran[i][k]);
        }
        printk("\n");
    }
    printk("\n ----spinor delaytran scan data:------\n");
    for (i = 0; i < DVFS_NUM_LEVEL; i++) {
        printk("%d, dvfs_level=%d, delaychain_total: ", i, g_dvfs_nor[i]);
        d_max = d_min = 0;
        for (k = 0; k < d_num; k++) {
            printk("%d,", delaytran[i][k]);
            if (d_min == 0) {
                if (delaytran[i][k])
                    d_min = k;
            }
            if (delaytran[i][k])
                d_max = k;
        }
        if ((d_max == d_min) || ((d_max - d_min) == 1)) {
            k = d_min;
        } else {
            k = d_min + (d_max - d_min) * 3/8;
            for (; k <= d_max; k++) {
                if (delaytran[i][k-1] && delaytran[i][k] && delaytran[i][k+1]) {
                    break;
                }
            }
            if (!delaytran[i][k]) {
                k = d_min;
            }
        }
        printk("range=%d--%d, best=%d\n", d_min, d_max, k);
    }
    printk("Notice: The best value is for reference only!\n");

    return 0;
}

static uint32_t nor_cal_offset(int rand)
{
    uint32_t index, num, off;
    num = (g_test_size / ONCE_TEST_SIZE);
    if (num == 0)
        num = 1;
    index = (k_uptime_get()+rand) % num;
    off =  index * ONCE_TEST_SIZE;
    if (off >= g_test_size)
        off = 0;

    return (off + g_test_offset);
}

int main(void)
{
    uint32_t offset, test_mb;
    uint32_t i, num;
    unsigned char cid;

    //set nor_dev default to system nor
    use_flash = STORAGE_ID_NOR;
    nor_dev = DEVICE_DT_GET_OR_NULL(SPINOR);
    if (!nor_dev) {
        printk("spinor dev binding failed!\n");
        return -EINVAL;
    }
	struct spinor_info *sni = DEV_DATA(nor_dev);
	cid = (sni->chipid & 0xff0000)>>16;
    if (cid == 25) {
        NOR_MAX_SIZE = 0x2000000; //32MB
    } else if (cid == 24) {
        NOR_MAX_SIZE = 0x1000000; //16MB
    } else if (cid == 23) {
        NOR_MAX_SIZE = 0x800000; //8MB
    } else if (cid == 22) {
        NOR_MAX_SIZE = 0x400000; //4MB
    } else if (cid == 21) {
        NOR_MAX_SIZE = 0x200000; //2MB
    }  else {
        printk("spinor capacity err!\n");
        return -EINVAL;
    }
	printk("read spi nor chipid:0x%x, cid=%d, capacity=0x%x \n", sni->chipid, cid, NOR_MAX_SIZE);

    b_dvfs_test = false;
    printk("nor test! %s\n", CONFIG_BOARD);
    test_size = 0;
    memcpy(rand_data_buf, (void*)0x10001000, MAX_TEST_LEN); //set rand data for nor write read cmp
    while(1) {
        if (b_dvfs_test) {
            READ_BLOCK_ONCE = 4096;
            for (offset = g_test_offset; offset < (g_test_offset+g_test_size); offset += 0x20000) {
                test_size += 0x20000;
                if (nor_write_read_cmp(offset, 0x20000, k_uptime_get())) {
                    b_dvfs_test = false;
                    if (b_dvfs_set) {
                        dvfs_unset_level(dvfs_level_id, "nor test");
                        b_dvfs_set = false;
                    }
                    printk("----sequence write test fail, stop dvfs nor test----\n");
                    break;
                }
                if (!b_dvfs_test)
                    break;
                k_msleep(10);
            }
            if (b_dvfs_test) {
                num = (g_test_size / ONCE_TEST_SIZE) * 2;
                for (i = 0; i < num; i++) {
                    offset = nor_cal_offset(i);
                    test_size += ONCE_TEST_SIZE;
                    if (offset + test_size > NOR_MAX_SIZE) {
                        offset = get_partition_offset(use_flash, PARTITION_FILE_ID_UDISK);
                    }
                    if (nor_write_read_cmp(offset, ONCE_TEST_SIZE, k_uptime_get())) {
                        b_dvfs_test = false;
                        if (b_dvfs_set) {
                            dvfs_unset_level(dvfs_level_id, "nor test");
                            b_dvfs_set = false;
                        }
                        printk("----ramdom write test fail, stop dvfs nor test----\n");
                        break;
                    }
                    k_msleep(2);
                    if (!b_dvfs_test)
                        break;
                }
            }
            g_loop++;
            test_mb = test_size >> 20;
            printk("\n\n\n-----%d--------test size= %d MB----------\n\n\n",  g_loop, test_mb);
        } else {
            k_msleep(500);
        }
    }

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(sub_spinor,
    SHELL_CMD(use_flash, NULL, "use_flash [fid]; fid=0 system nor; fid=2 data nor", shell_use_flash),
    SHELL_CMD(set_clk, NULL, "set_clk [clk]; clk unit is MHz", shell_spinor_set_clk),
    SHELL_CMD(api_test, NULL, "api_test [offset size]", shell_spinor_test),
    SHELL_CMD(read_speed, NULL, "read_speed [offset size]", shell_spinor_read_speed),
    SHELL_CMD(erase_write_speed, NULL, "erase_write_speed [offset size]", shell_spinor_erase_write_speed),
    SHELL_CMD(dvfs_test, NULL, "dvfs_test (start|stop) [offset size]", shell_spinor_dvfs),
    SHELL_CMD(scan_delaychain, NULL, "scan_delaychain ", shell_spinor_scan_delaychain),
#ifdef CONFIG_SPINOR_SECURITY_REGISTERS
    SHELL_CMD(security_registers_test, NULL, "security registers erase/write/read/lock test", shell_spinor_security_registers_test),
#endif
    SHELL_CMD(switch_bus_width_test, NULL, "test mcp spinor switch 1xIO/4xIO and do api_test [offset size]", shell_spinor_switch_bus_width),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(spinor, &sub_spinor, "spinor commands", NULL);

