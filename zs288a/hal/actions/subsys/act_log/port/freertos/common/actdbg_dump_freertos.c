#include <string.h>
#include <types.h>
#include "components.h"
#include <device.h>
#include <rtc.h>

// move to soc_actdump.c
#ifdef CONFIG_ACTLOG2
ACTLOG_MODULE_REGISTER(dump_rtc, ACTLOG_LEVEL_INFO);
#endif

const actdump_addr_t actdump_mem_regions[] = {
	//ddr region
	//{(uintptr_t)0x48000000, (uintptr_t)0x50000000, 0},  // DDR
	//sram region
	//{(uintptr_t)0x58000000, (uintptr_t)0x58200000, 0},  // SRAM
	//soc peripheral register
	{(uintptr_t)0xB0100000, (uintptr_t)0xB0114000, 0},
	{(uintptr_t)0xB011C000, (uintptr_t)0xB0150000, 0},  //ignore USB
	{(uintptr_t)0xB0154000, (uintptr_t)0xB016C000, 0},

#if 0
	//dsp iram/dram region
	{(uintptr_t)0x5A000000, (uintptr_t)0x5A080000, 0},
	{(uintptr_t)0x5B000000, (uintptr_t)0x5B080000, 0},
	{(uintptr_t)0x5B080000, (uintptr_t)0x5B100000, 0},
	{(uintptr_t)0x5C000000, (uintptr_t)0x5C080000, 0},
	{(uintptr_t)0x5D000000, (uintptr_t)0x5D080000, 0},
	{(uintptr_t)0x5D080000, (uintptr_t)0x5D100000, 0},
#endif

    {0, 0} /* End of list */
};

uint32_t actdump_get_datetime(uint8_t *buf, int len)
{
    buf[0] = '\0';

#ifdef CONFIG_RTC
    struct device *rtc_dev = device_get_binding("RTC");

    // get date & time
    struct rtc_time tm;
    uint8_t tmp_buf[96];

    if (rtc_dev) {
        rtc_get_tm_time(rtc_dev, &tm);
        printk("rtc_time: %02d-%02d-%02d  %02d:%02d:%02d\n", 1900 + tm.tm_year, tm.tm_mon + 1,
               tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        snprintf((char *)tmp_buf, sizeof(tmp_buf), "%04d%02d%02d-%02d%02d%02d", 1900 + tm.tm_year,
                 tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        printk("rtc test %s\n", tmp_buf);
        if (len > sizeof(tmp_buf)) {
            len = sizeof(tmp_buf);
        }
        memcpy(buf, tmp_buf, len);
    }
#endif

    return strlen((const char *)buf);
}


void actdump_print_rtc_to_log(void)
{
    char buf[24];
    actdump_get_datetime((uint8_t *)buf, 23);
    buf[23] = 0;
    printf("----rtc:%s----\n", buf);
}

void actdump_btcpu_ipmsg(void)
{
#if 0
	const struct device *btc_dev = device_get_binding("BTC");
    if (btc_dev) {
        ipmsg_stop((struct device *)btc_dev);
	}
#endif
    return;
}

// extern struct btc;
void *actdump_btcpu_info(void)
{
    // int i;
    // unsigned int *pdata;

    // if (!btc.bt_info_id) {
    // 	return NULL;
    // }

    // pdata = (unsigned int*)RBUF_FR_OF((RBUF_FR_OF(btc.bt_info_id))->buf_off);
    // if (pdata) {
    // 	printk("Dump btcpu info\n");
    // 	for (i = 0; i < 32; ) {
    // 		printk("%x: %08x %08x %08x %08x\n", (i*4), pdata[i], pdata[i + 1], pdata[i + 2],
    // pdata[i + 3]); 		i +=4;
    // 	}
    // }

    return (void *)NULL;
}


void actdump_sys_dump(unsigned int reason, const struct arch_esf *esf)
{
    mcpu_dbg_t mcpu_dbg;
    memset(&mcpu_dbg, 0, sizeof(mcpu_dbg_t));
    mcpu_dbg.r[0] = esf->r0;
    mcpu_dbg.r[1] = esf->r1;
    mcpu_dbg.r[2] = esf->r2;
    mcpu_dbg.r[3] = esf->r3;
    mcpu_dbg.r[4] = esf->r4;
    mcpu_dbg.r[5] = esf->r5;
    mcpu_dbg.r[6] = esf->r6;
    mcpu_dbg.r[7] = esf->r7;
    mcpu_dbg.r[8] = esf->r8;
    mcpu_dbg.r[9] = esf->r9;
    mcpu_dbg.r[10] = esf->r10;
    mcpu_dbg.r[11] = esf->fp;
    mcpu_dbg.r[12] = esf->ip;
    mcpu_dbg.r[13] = esf->sp;
    mcpu_dbg.r[14] = esf->lr;
    mcpu_dbg.r[15] = esf->pc;
    mcpu_dbg.xpsr = esf->cpsr;
    actdump_save(&mcpu_dbg, 0, NULL);
}
