#include <string.h>
#include <zephyr/types.h>
#include "components.h"
#include <drivers/ipmsg.h>
#include <drivers/bluetooth/bt_drv.h>
#include <zephyr/device.h>
#include <drivers/ipmsg.h>
#include <drivers/rtc.h>

// move to soc_actdump.c

ACTLOG_MODULE_REGISTER(dump_rtc, ACTLOG_LEVEL_INFO);

const actdump_addr_t actdump_mem_regions[] = {
// sram region
#ifdef CONFIG_SOC_FALCON
    {(uintptr_t)0x2ff18000, (uintptr_t)0x2ff20000, 0}, // ShareRAM (32K)
#endif
#ifdef CONFIG_SOC_EAGLE
    {(uintptr_t)0x20ff8400, (uintptr_t)0x2100E400, 0}, // ShareRAM (16K)
                                                       // soc peripheral register
    {(uintptr_t)0xC0000000, (uintptr_t)0xC0050000, 0}, // ignore USB(0x40050000)
    {(uintptr_t)0xC0054000, (uintptr_t)0xC009C000, 0},
#endif
//{(uintptr_t)0x2ff20000, (uintptr_t)0x2ff30000, TYPE_BTCPU_DBG},  // BTRAM (64K)
//{(uintptr_t)0x31000000, (uintptr_t)0x31000400, 0},  // TraceRAM (1K)
//{(uintptr_t)&__ramdump_sram_start, (uintptr_t)&__ramdump_sram_end, 0},  // RAM0 ~ RAM16 (992K)

#ifndef CONFIG_SOC_NO_PSRAM
// psram region
//{(uintptr_t)&__ramdump_psram_start, (uintptr_t)&__ramdump_psram_end, 0},
#endif

    // soc peripheral register
    //{(uintptr_t)0x40000000, (uintptr_t)0x40050000, 0}, // ignore USB(0x40050000)
    //{(uintptr_t)0x40054000, (uintptr_t)0x4009C000, 0},

    // cortex-m4 peripheral register
    //{(uintptr_t)0xe000e000, (uintptr_t)0xe000f000, 0},

    {0, 0} /* End of list */
};

uint32_t actdump_get_datetime(uint8_t *buf, int len)
{
    buf[0] = '\0';

    // #ifdef CONFIG_RTC_ACTS
    // const struct device *rtc_dev = device_get_binding("RTC0");
    const struct device *rtc_dev = device_get_binding(DEVICE_DT_NAME(RTCNODE));
    // get date & time
    struct rtc_time tm;
    uint8_t tmp_buf[22];

    if (rtc_dev) {
        rtc_get_time(rtc_dev, &tm);
        printk("rtc_time: %02d-%02d-%02d  %02d:%02d:%02d:%03d\n", 1900 + tm.tm_year, tm.tm_mon + 1,
               tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_ms);
        snprintf(tmp_buf, sizeof(tmp_buf), "%04d%02d%02d-%02d%02d%02d", 1900 + tm.tm_year,
                 tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
        printk("rtc test %s\n", tmp_buf);
        if (len > sizeof(tmp_buf)) {
            len = sizeof(tmp_buf);
        }
        memcpy(buf, tmp_buf, len);
    }
    // #endif

    return strlen(buf);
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
    const struct device *btc_dev = device_get_binding("BTC");
    if (btc_dev) {
        ipmsg_stop((struct device *)btc_dev);
    }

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

#if defined(CONFIG_ARM)
void actdump_sys_dump(unsigned int reason, const struct arch_esf *esf)
{
    const struct _callee_saved *callee = esf->extra_info.callee;
    mcpu_dbg_t mcpu_dbg;
    memset(&mcpu_dbg, 0, sizeof(mcpu_dbg_t));
    mcpu_dbg.r[0] = esf->basic.a1;
    mcpu_dbg.r[1] = esf->basic.a2;
    mcpu_dbg.r[2] = esf->basic.a3;
    mcpu_dbg.r[3] = esf->basic.a4;
    mcpu_dbg.r[4] = callee->v1;
    mcpu_dbg.r[5] = callee->v2;
    mcpu_dbg.r[6] = callee->v3;
    mcpu_dbg.r[7] = callee->v4;
    mcpu_dbg.r[8] = callee->v5;
    mcpu_dbg.r[9] = callee->v6;
    mcpu_dbg.r[10] = callee->v7;
    mcpu_dbg.r[11] = callee->v8;
    mcpu_dbg.r[12] = esf->basic.ip;
    mcpu_dbg.r[13] = callee->psp;
    mcpu_dbg.r[14] = esf->basic.lr;
    mcpu_dbg.r[15] = esf->basic.pc;
    mcpu_dbg.xpsr = esf->basic.xpsr;
    mcpu_dbg.msp = esf->extra_info.msp;
    mcpu_dbg.psp = mcpu_dbg.r[13];
    mcpu_dbg.exc_ret = esf->extra_info.exc_return;

    // EXC_RETURN(bit4): frame type (0-ext, 1-std)
    if (mcpu_dbg.exc_ret & (1 << 4)) {
        // correct sp without FP
        mcpu_dbg.r[13] += 0x20;
        mcpu_dbg.psp += 0x20;

        // CONTROL(bit2): FPCA=0
        mcpu_dbg.control &= ~(1 << 2);
    } else {
        // correct sp with FP
        mcpu_dbg.r[13] += 0x68;
        mcpu_dbg.psp += 0x68;

        // CONTROL(bit2): FPCA=1
        mcpu_dbg.control |= (1 << 2);
    }

    // EXC_RETURN(bit2): SPSEL (0-MSP, 1-PSP)
    if (mcpu_dbg.exc_ret & (1 << 2)) {
        // CONTROL(bit1): SPSEL=1
        mcpu_dbg.control |= (1 << 1);
    } else {
        // CONTROL(bit1): SPSEL=0
        mcpu_dbg.control &= ~(1 << 1);
    }
    actdump_save(&mcpu_dbg, 0, NULL);
}

#elif defined(CONFIG_CSKY)
void actdump_sys_dump(unsigned int reason, const struct arch_esf *esf1)
{
    mcpu_dbg_t mcpu_dbg;
    memset(&mcpu_dbg, 0, sizeof(mcpu_dbg_t));
    mcpu_dbg.r[0] = esf1->r0;
    mcpu_dbg.r[1] = esf1->r1;
    mcpu_dbg.r[2] = esf1->r2;
    mcpu_dbg.r[3] = esf1->r3;
    mcpu_dbg.r[4] = esf1->r4;
    mcpu_dbg.r[5] = esf1->r5;
    mcpu_dbg.r[6] = esf1->r6;
    mcpu_dbg.r[7] = esf1->r7;
    mcpu_dbg.r[8] = esf1->r8;
    mcpu_dbg.r[9] = esf1->r9;
    mcpu_dbg.r[10] = esf1->r10;
    mcpu_dbg.r[11] = esf1->r11;
    mcpu_dbg.r[12] = esf1->r12;
    mcpu_dbg.r[13] = esf1->r13;
    mcpu_dbg.r[14] = esf1->r14;
    mcpu_dbg.r[15] = esf1->r15;
    mcpu_dbg.xpsr = esf1->epsr;
    mcpu_dbg.msp = esf1->epc;
    mcpu_dbg.psp = mcpu_dbg.r[13];
    actdump_save(&mcpu_dbg, 0, NULL);
}
#else
#error "not support this arch for actdump_sys_dump"
#endif
