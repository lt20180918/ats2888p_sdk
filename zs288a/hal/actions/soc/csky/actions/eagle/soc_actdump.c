#include <string.h>
#include <zephyr/types.h>
#include "components.h"
#include <drivers/ipmsg.h>
#include <drivers/bluetooth/bt_drv.h>
#include <zephyr/device.h>
#include <drivers/ipmsg.h>
#include <drivers/rtc.h>
#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(soc_dump, CONFIG_LOG_DEFAULT_LEVEL);

const actdump_addr_t actdump_mem_regions[] = {

	{(uintptr_t)0x20ff8400, (uintptr_t)0x2100E400, 0},  // ShareRAM (16K)
		//soc peripheral register
	{(uintptr_t)0xC0000000, (uintptr_t)0xC0050000, 0}, // ignore USB(0x40050000)
	{(uintptr_t)0xC0054000, (uintptr_t)0xC009C000, 0},
	{(uintptr_t)CONFIG_SRAM_BASE_ADDRESS, (uintptr_t)(CONFIG_SRAM_BASE_ADDRESS+CONFIG_SRAM_SIZE*1024), 0},

	//{(uintptr_t)0x2ff20000, (uintptr_t)0x2ff30000, TYPE_BTCPU_DBG},  // BTRAM (64K)
	//{(uintptr_t)0x31000000, (uintptr_t)0x31000400, 0},  // TraceRAM (1K)

	{0, 0} /* End of list */
};

uint32_t actdump_get_datetime(uint8_t *buf, int len)
{
	buf[0] = '\0';
	const struct device *rtc_dev = device_get_binding(DEVICE_DT_NAME(RTCNODE));
	struct rtc_time tm;
	uint8_t tmp_buf[22];

	if (rtc_dev) {
		rtc_get_time(rtc_dev, &tm);
		printk("rtc_time: %02d-%02d-%02d  %02d:%02d:%02d:%03d\n",
			1900 + tm.tm_year, tm.tm_mon + 1, tm.tm_mday,
			tm.tm_hour, tm.tm_min, tm.tm_sec, tm.tm_ms);
		snprintf(tmp_buf, sizeof(tmp_buf), "%04d%02d%02d-%02d%02d%02d", 
			1900 + tm.tm_year, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
		if (len > sizeof(tmp_buf)) {
			len = sizeof(tmp_buf);
		}
		memcpy(buf, tmp_buf, len);
	}
	return strlen(buf);
}

void actdump_print_rtc_to_log(void)
{
	char buf[24];
	actdump_get_datetime((uint8_t *)buf, 23);
	buf[23] = 0;
	LOG_WRN("----rtc:%s----\n", buf);
}

void actdump_btcpu_ipmsg(void) 
{
    const struct device *btc_dev = device_get_binding("BTC");
    if (btc_dev) {
        ipmsg_stop((struct device *)btc_dev);
    }
    return;
}

//extern struct btc;
void *actdump_btcpu_info(void) 
{
    //int i;
	//unsigned int *pdata;

	// if (!btc.bt_info_id) {
	// 	return NULL;
	// }

	// pdata = (unsigned int*)RBUF_FR_OF((RBUF_FR_OF(btc.bt_info_id))->buf_off);
	// if (pdata) {
	// 	printk("Dump btcpu info\n");
	// 	for (i = 0; i < 32; ) {
	// 		printk("%x: %08x %08x %08x %08x\n", (i*4), pdata[i], pdata[i + 1], pdata[i + 2], pdata[i + 3]);
	// 		i +=4;
	// 	}
	// }
	return (void*)NULL;
}
void actdump_mcu_info(mcpu_dbg_t *mcu, const struct arch_esf *esf1)
{
	mcu->r[0] = esf1->r0;
	mcu->r[1] = esf1->r1;
	mcu->r[2] = esf1->r2;
	mcu->r[3] = esf1->r3;
	mcu->r[4] = esf1->r4;
	mcu->r[5] = esf1->r5;
	mcu->r[6] = esf1->r6;
	mcu->r[7] = esf1->r7;
	mcu->r[8] = esf1->r8;
	mcu->r[9] = esf1->r9;
	mcu->r[10] = esf1->r10;
	mcu->r[11] = esf1->r11;
	mcu->r[12] = esf1->r12;
	mcu->r[13] = esf1->r13;
	mcu->r[14] = esf1->r14;
	mcu->r[15] = esf1->r15;
	mcu->xpsr = esf1->epsr;
	mcu->msp = esf1->epc;
	mcu->psp = mcu->r[13];
}
