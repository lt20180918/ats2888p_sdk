/*
 * Copyright (c) 2018 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/drivers/flash.h>
//#include <zephyr/drivers/spi.h>
#include <zephyr/logging/log.h>
#include <soc.h>
#include "spinor.h"
#include <zephyr/linker/linker-defs.h>
#include <linker/linker-defs_acts.h>
#include <linker/section_tags_acts.h>
#include <drivers/dvfs.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/pm/device.h>

/***************************dts configs*******************************/
#define SPINOR	DT_NODELABEL(spinor)
#define PROP(prop)	DT_PROP(SPINOR, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(SPINOR, prop)
/****************************************************/

/* spinor parameters */
#define SPINOR_WRITE_PAGE_SIZE_BITS	8
#define SPINOR_ERASE_SECTOR_SIZE_BITS	12
#define SPINOR_ERASE_BLOCK_SIZE_BITS	16

#define SPINOR_WRITE_PAGE_SIZE		(1 << SPINOR_WRITE_PAGE_SIZE_BITS)
#define SPINOR_ERASE_SECTOR_SIZE	(1 << SPINOR_ERASE_SECTOR_SIZE_BITS)
#define SPINOR_ERASE_BLOCK_SIZE		(1 << SPINOR_ERASE_BLOCK_SIZE_BITS)
#define SPINOR_WRITE_PAGE_MASK		(SPINOR_WRITE_PAGE_SIZE - 1)
#define SPINOR_ERASE_SECTOR_MASK	(SPINOR_ERASE_SECTOR_SIZE - 1)
#define SPINOR_ERASE_BLOCK_MASK		(SPINOR_ERASE_BLOCK_SIZE - 1)

#define	SPINOR_CMD_PROGRAM_ERASE_RESUME		0x7a  	/* nor resume */
#define	SPINOR_CMD_PROGRAM_ERASE_SUSPEND	0x75   /* nor suspend */

LOG_MODULE_REGISTER(spinor_acts, CONFIG_FLASH_LOG_LEVEL);

static spinor_callback_t ahb_status_callback = NULL;

__sleepfunc void spinor_exit_continuous(struct spi_info *si)
{
	p_spinor_api->continuous_read_reset((struct spinor_info *)si);
}

__sleepfunc  void spinor_acts_prepare(struct spi_info *si)
{
	/* wait for spi ready */
	while (!(sys_read32(SPI_STA(si->base)) & SPI_STA_READY)){

	}

	if (!(si->flag & SPI_FLAG_NO_NEED_EXIT_CONTINUOUS_READ)) {
		#ifdef CONFIG_SPI0_NOR_QPI_MODE
		if (!(si->flag & SPI_FLAG_QPI_MODE))
		#endif
			spinor_exit_continuous(si);
	}
}

#ifdef CONFIG_SPI0_NOR_QPI_MODE
#define SPIMEM_TFLAG_MIO_CMD_ADDR_DATA	0x04
__ramfunc static void xspi_nor_enable_qpi(struct spinor_info *sni)
{
	if (sni->spi.bus_width != 4)
		return;
	p_spinor_api->transfer(sni, XSPI_NOR_CMD_QPI_ENABLE, 0, 0, NULL, 0, 0, 0);
	sni->spi.flag &= ~SPI_FLAG_QPI_MODE;
}

__ramfunc static void xspi_nor_disable_qpi(struct spinor_info *sni)
{
	if (sni->spi.bus_width != 4)
		return;
	p_spinor_api->transfer(sni, XSPI_NOR_CMD_QPI_DISABLE, 0, 0, NULL, 0, 0, SPIMEM_TFLAG_MIO_CMD_ADDR_DATA);
	sni->spi.flag |= SPI_FLAG_QPI_MODE;
}

__ramfunc static void xspi_nor_qpi_init(struct spinor_info *sni)
{
	struct acts_spi_reg *spi= (struct acts_spi_reg *)sni->spi.base;

	if (sni->spi.bus_width == 4) {
		xspi_nor_enable_qpi(sni);
		sni->spi.flag |= SPI_FLAG_QPI_MODE;
		p_spinor_api->transfer(sni, XSPI_NOR_CMD_SETPARA_QPI, 2<<4, 1, NULL, 0, 0, SPIMEM_TFLAG_MIO_CMD_ADDR_DATA); // set 6 dummy clk
		sni->spi.flag &= ~SPI_FLAG_QPI_MODE;

		#ifdef CONFIG_SPI0_NOR_DTR_MODE
		spi->ctrl |= 1<<18; // spi 0  enable dtr qpi
		#else
		spi->ctrl |= 1<<17; // spi 0  enable qpi
		#endif
	}	
}
#endif

static volatile unsigned int xip_lock_cnt = 0;
void spi0_nor_xip_lock(void)
{
	uint32_t key;
	key= irq_lock();
	xip_lock_cnt++;
	irq_unlock(key);
	if (xip_lock_cnt > 20){
		printk("spi0_nor_xip_lock err=%d\n", xip_lock_cnt);
		k_panic();
	}
}

void spi0_nor_xip_unlock(void)
{
	uint32_t key;
	key= irq_lock();
	if (xip_lock_cnt) {
		xip_lock_cnt--;
	} else {
		printk("spi0_nor_xip_unlock err\n");
		k_panic();
	}
	irq_unlock(key);

}

#define SPINOR_FUN_READ		0
#define SPINOR_FUN_WRITE	1
#define SPINOR_FUN_ERASE	2
#define SPINOR_FUN_SUSPEND	3

__ramfunc static unsigned int spinor_xip_lock_check(int fun)
{
	unsigned int key, tcnt = 0;
	while (1) {
		key = irq_lock();
		if (xip_lock_cnt == 0)
			break;
		irq_unlock(key);
		if (!k_is_in_isr()) {
			k_msleep(2);
		} else {
			printk("nor w/e in irq\n");
			soc_udelay(5000);// wait master transfer finished
			break;
		}
		tcnt += 2;
		if (tcnt > 1000) {
			printk("err: nor xip check=%d over 1S\n", fun);
			tcnt = 0;
			if (k_is_in_isr())// if panic, over 1s,break to save ramdump
				xip_lock_cnt = 0;
		}
	}
	return key;
}

#if HAS_PROP(xip_read)
static void spinor_xip_init(void)
{
	int err = soc_memctrl_mapping(PROP(xip_vaddr), 0 , 0, 0);
	if (err) {
		LOG_ERR("spinor xip map fail %d\n", err);
	} else {
		LOG_INF("spinor xip map ok v=0x%x\n", PROP(xip_vaddr));
	}
}

__ramfunc static int spinor_acts_read(const struct device *dev, off_t offset, void *data, size_t len)
{
	unsigned int xip_start;
	xip_start = PROP(xip_vaddr) + offset;
	memcpy(data, (void *)xip_start, len);
	return 0;
}
#else
__ramfunc int spinor_acts_read(const struct device *dev, off_t offset, void *data, size_t len)
{
    struct spinor_info *sni = DEV_DATA(dev);
    int ret = 0;
    size_t tmplen;

    tmplen = len;
    while (tmplen > 0) {
        if (tmplen <  0x8000)
            len = tmplen;
        else
            len = 0x8000;
        uint32_t key = spinor_xip_lock_check(SPINOR_FUN_READ);
		#ifdef CONFIG_SPI0_NOR_QPI_MODE
		xspi_nor_disable_qpi(sni);
		#endif
        ret = p_spinor_api->read(sni, offset, data, len);
		#ifdef CONFIG_SPI0_NOR_QPI_MODE
		xspi_nor_enable_qpi(sni);
		#endif
        irq_unlock(key);
        offset += len;
        data  = (void *)((unsigned int )data + len);
        tmplen -= len;
    }
    return ret;
}
#endif

#ifdef CONFIG_SPINOR_SUSPEND_RESUME
/*
XT25F64F: suspend&resume 会导致0x0 地址翻转，需要fix ic bug，发resume 命令之前要读一下erase 地址，
然后再发resume 命令(resume 命令不能发退出continue 模式指令(2 个ff))。
*/
#define XT25F64F_CHIPID 0x17400b
__ramfunc static void spinor_suspend(struct spinor_info *sni)
{
	int i, j;
	// program/erase suspend
	for (j = 0; j < 3; j++) {
		p_spinor_api->write_cmd(sni, SPINOR_CMD_PROGRAM_ERASE_SUSPEND);
		soc_udelay(30);
		for (i = 0; i < 100; i++) { //max 500us, tSUS must 30us
			soc_udelay(5);
			if (0 == (p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS) & 0x1)) {
				break;
			}
		}
		if (i != 100) {
			break;
		}
	}	
}

__ramfunc static bool spinor_resume_and_check_idle(struct spinor_info *sni, unsigned int addr)
{
	bool ret;
	uint32_t key, i;
	char tmp[8];
	key = spinor_xip_lock_check(SPINOR_FUN_SUSPEND);
	// program/erase resum
	if (sni->chipid == XT25F64F_CHIPID) { /*fix XT25F64F nor bug*/
		p_spinor_api->read(sni, addr, tmp, 4);
		sni->spi.flag |= SPI_FLAG_NO_NEED_EXIT_CONTINUOUS_READ;
		p_spinor_api->write_cmd(sni, SPINOR_CMD_PROGRAM_ERASE_RESUME);	
		sni->spi.flag &= ~SPI_FLAG_NO_NEED_EXIT_CONTINUOUS_READ;
	} else {		
		p_spinor_api->write_cmd(sni, SPINOR_CMD_PROGRAM_ERASE_RESUME);
	}
	soc_udelay(30);
	for (i = 0; i < 100; i++) { // wait to exit suspend
		soc_udelay(5);
		if (0 == (p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS2) & 0x80)) {
			break;
		}
	}

	if (0 == (p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS) & 0x1)) {
		ret = true;
	} else {
		for (i = 0; i < 20; i++) { // handle 1000 us
			soc_udelay(50);
			if (0 == (p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS) & 0x1)) {
				break;
			}
		}
		if (i != 20) {
			 ret = true;
		} else {		
			spinor_suspend(sni);
			ret = false;
		}
	}
	irq_unlock(key);
	return ret;
}

__ramfunc static void spinor_wait_finished(struct spinor_info *sni, unsigned int addr)
{
	int i;
	uint32_t key;  
	for (i = 0; i < 20000; i++) { //2000*500us= 10000ms overtimer
		if (spinor_resume_and_check_idle(sni, addr))
			break;
		if (!k_is_in_isr()) {
			if ((i & 0x1) == 0)
				k_msleep(1);
		}
	}
	if (i == 20000) {
		LOG_INF("nor resume error\n");
		key =  spinor_xip_lock_check(SPINOR_FUN_SUSPEND);
		while (p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS) & 0x1); // wait nor ready
		irq_unlock(key);
	}
}

void spinor_resume_finished(struct spinor_info *sni);
__ramfunc static void spinor_suspend_finished(struct spinor_info *sni)
{
	if (!k_is_in_isr()) {
		return;
    }

    if (ahb_status_callback) {
        ahb_status_callback(1);
    }
	if (sni->flag & SPINOR_FLAG_NO_WAIT_READY) {
		spinor_resume_finished(sni);
		sni->flag &= ~SPINOR_FLAG_NO_WAIT_READY;
	}
    if (ahb_status_callback)
        ahb_status_callback(0);
}
K_MUTEX_DEFINE(spinor_w_mutex);
__ramfunc static void spinor_w_lock(void)
{
	if (!k_is_in_isr()) {
		k_mutex_lock(&spinor_w_mutex, K_FOREVER);
	}
}
__ramfunc static void spinor_w_unlock(void)
{
	if (!k_is_in_isr()) {
		k_mutex_unlock(&spinor_w_mutex);
	}
}

__ramfunc void spinor_resume_finished(struct spinor_info *sni)
{
	LOG_INF("nor is suspend, wait resume finished\n");
	p_spinor_api->write_cmd(sni, SPINOR_CMD_PROGRAM_ERASE_RESUME);
	soc_udelay(5);
	while (p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS) & 0x1); // wait nor ready
}
#endif  // endif #ifdef CONFIG_SPINOR_SUSPEND_RESUME


__ramfunc static int spinor_not_wr(struct spinor_info *sni)
{
	if (k_is_in_isr() && !(sni->flag & SPINOR_FLAG_SYS_PANIC)) {
		printk("spinor not allow write in irq\n");
		k_panic();
		return 1;
	}
	return 0;
}

__ramfunc int spinor_acts_write(const struct device *dev, off_t offset, const void *data, size_t len)
{
	struct spinor_info *sni = DEV_DATA(dev);
	int ret = 0;
	int wlen;
	uint32_t key;

	if (spinor_not_wr(sni)) {
		return -1;
    }

#ifdef CONFIG_SPINOR_SUSPEND_RESUME
	spinor_w_lock();
	spinor_suspend_finished(sni);
#endif

    if (ahb_status_callback) {
        ahb_status_callback(1);
    }

	while (len > 0) {
		if (len > SPINOR_WRITE_PAGE_SIZE)
			wlen = SPINOR_WRITE_PAGE_SIZE;
		else
			wlen = len;

		key = spinor_xip_lock_check(SPINOR_FUN_WRITE);

#ifdef CONFIG_SPI0_NOR_QPI_MODE
		xspi_nor_disable_qpi(sni);
#endif
		ret = p_spinor_api->write(sni, offset, data, wlen);
#ifdef CONFIG_SPI0_NOR_QPI_MODE
		xspi_nor_enable_qpi(sni);
#endif
		irq_unlock(key);

		offset += wlen;
		data = (void *)((unsigned int )data + wlen);
		len -= wlen;
	}

    if (ahb_status_callback)
        ahb_status_callback(0);

#if HAS_PROP(xip_read)
	soc_memctrl_cache_invalid();
#endif
#ifdef CONFIG_SPINOR_SUSPEND_RESUME
	spinor_w_unlock();
#endif
	return ret ;
}

__ramfunc int spinor_acts_erase(const struct device *dev, off_t offset, size_t size)
{
	struct spinor_info *sni = DEV_DATA(dev);
	int ret = 0;
	uint32_t key;
	size_t erase_size = SPINOR_ERASE_SECTOR_SIZE;
	uint32_t t0,t1, t2;
	int use_block = 0;

	if (spinor_not_wr(sni)) {
		return -1;
    }

#ifndef CONFIG_SPINOR_TEST_DELAYCHAIN
	LOG_INF("nor_e:offset=0x%x,len=0x%x\n", (uint32_t)offset, size);
#endif

#ifdef CONFIG_SPINOR_SUSPEND_RESUME
	bool b_suspend = true;
	use_block = 1;
	if ((size >= SPINOR_ERASE_BLOCK_SIZE*4) || (k_is_in_isr())) // erase 256kb or panic, not suspend &resume
		b_suspend = false;
	spinor_w_lock();
	spinor_suspend_finished(sni);
	if (b_suspend)
		sni->flag |= SPINOR_FLAG_NO_WAIT_READY;
#endif

    if (ahb_status_callback) {
        ahb_status_callback(1);
    }

	while (size > 0) {
		if (use_block) {
			if (size < SPINOR_ERASE_BLOCK_SIZE) {
				erase_size = SPINOR_ERASE_SECTOR_SIZE;
	        } else if (offset & SPINOR_ERASE_BLOCK_MASK) {
				erase_size = SPINOR_ERASE_SECTOR_SIZE;
			} else {
				erase_size = SPINOR_ERASE_BLOCK_SIZE;
			}
		}

		key = spinor_xip_lock_check(SPINOR_FUN_ERASE);
		t0 = k_cycle_get_32();

#ifdef CONFIG_SPI0_NOR_QPI_MODE
		xspi_nor_disable_qpi(sni);
#endif
		ret = p_spinor_api->erase(sni, offset, erase_size);
#ifdef CONFIG_SPI0_NOR_QPI_MODE
		xspi_nor_enable_qpi(sni);
#endif
#ifdef CONFIG_SPINOR_SUSPEND_RESUME
		if (b_suspend)
			spinor_suspend(sni);
#endif

#ifdef CONFIG_SPINOR_TEST_DELAYCHAIN
		soc_udelay(100000); // try fail, nor status may not finished, delay erase finished
#endif
		t1 = k_cycle_get_32();
		irq_unlock(key);

#ifdef CONFIG_SPINOR_SUSPEND_RESUME
		if (b_suspend)
			spinor_wait_finished(sni, offset);
#endif
		t2 = k_cycle_get_32();
		#ifndef CONFIG_SPINOR_TEST_DELAYCHAIN
		LOG_INF("nor_e:off=0x%x,len=0x%x, tran=%d us, wait=%d\n", (uint32_t)offset, erase_size,
				k_cyc_to_us_ceil32(t1-t0), k_cyc_to_us_ceil32(t2-t1));
		#endif
		size -= erase_size;
		offset += erase_size;
	}

    if (ahb_status_callback)
        ahb_status_callback(0);

#if HAS_PROP(xip_read)
	soc_memctrl_cache_invalid();
#endif

#ifdef CONFIG_SPINOR_SUSPEND_RESUME
	sni->flag &= ~SPINOR_FLAG_NO_WAIT_READY;
	spinor_w_unlock();
#endif
	return ret;
}

static __ramfunc void xspi_delay(void)
{
	volatile int i = 100000;

	while (i--)
		;
}

__ramfunc void xspi_nor_enable_status_qe(struct spinor_info *sni)
{
	uint16_t status;

	/* MACRONIX's spinor has different QE bit */
	if (XSPI_NOR_MANU_ID_MACRONIX == (sni->chipid & 0xff)) {
		status = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS);
		if (!(status & 0x40)) {
			/* set QE bit to disable HOLD/WP pin function */
			status |= 0x40;
			p_spinor_api->write_status(sni, XSPI_NOR_CMD_WRITE_STATUS,
						(u8_t *)&status, 1);
		}

		return;
	}

	/* check QE bit */
	status = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS2);

	if (!(status & 0x2)) {
		/* set QE bit to disable HOLD/WP pin function, for WinBond */
		status |= 0x2;
		p_spinor_api->write_status(sni, XSPI_NOR_CMD_WRITE_STATUS2,
					(u8_t *)&status, 1);

		/* check QE bit again */
		status = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS2);

		if (!(status & 0x2)) {
			/* oh, let's try old write status cmd, for GigaDevice/Berg */
			status = ((status | 0x2) << 8) |
				 p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS);
			p_spinor_api->write_status(sni, XSPI_NOR_CMD_WRITE_STATUS,
						(u8_t *)&status, 2);
		}
	}

	xspi_delay();
}

__ramfunc void xspi_setup_bus_width(struct spinor_info *sni, u8_t bus_width)
{
	struct acts_spi_reg *spi= (struct acts_spi_reg *)sni->spi.base;

	spi->ctrl = (spi->ctrl & ~(0x3 << 10)) | (((bus_width & 0x7) / 2 + 1) << 10);

	xspi_delay();
}

__sleepfunc void xspi_setup_delaychain(struct spinor_info *sni, u8_t delay)
{
	struct acts_spi_reg *spi= (struct acts_spi_reg *)sni->spi.base;
	spi->delaychain = (spi->delaychain & ~(0x3F << 0)) | (delay << 0);
	xspi_delay();
}

#if IS_ENABLED(CONFIG_SPINOR_TEST_DELAYCHAIN)
extern int spinor_test_delaychain(const struct device *dev);
#endif

#if IS_ENABLED(CONFIG_SPINOR_DQ_MODE)
extern void spinor_dual_quad_read_mode_try(struct spinor_info *sni);
#endif

#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
struct spinor_delaychain_tbl {
	uint16_t vdd_volt;
	uint8_t delay;
};

const struct spinor_delaychain_tbl spinor_delaychains[] = {
	{950, PROP(delay_chain)},
	{1000, PROP(delay_chain)},
	{1050, PROP(delay_chain)},
	{1100, PROP(delay_chain)},
	{1150, PROP(delay_chain)},
	{1200, PROP(delay_chain)},
	{1250, PROP(delay_chain)},
};

inline void spinor_set_delaychain_by_vdd(struct spinor_info *sni, uint16_t vdd)
{
	uint8_t i;

	for (i = 0; i < ARRAY_SIZE(spinor_delaychains); i++) {
		if (spinor_delaychains[i].vdd_volt == vdd) {
			xspi_setup_delaychain(sni, spinor_delaychains[i].delay);
			break;
		}
	}
}

#if 0
static __ramfunc void spi0_set_clk_by_vdd(uint16_t vdd_volt)
{
	if (vdd_volt < 1000) {
		clk_set_rate(CLOCK_ID_SPI0, MHZ(64));
	} else {
		clk_set_rate(CLOCK_ID_SPI0, PROP(clock_frequency));
	}
}

__dvfs_notifier_func void spinor_dvfs_notify(void *user_data, struct dvfs_freqs *dvfs_freq)
{
	struct spinor_info *sni = (struct spinor_info *)user_data;
	struct dvfs_level *old_dvfs_level, *new_dvfs_level;
	uint32_t key;

	if (!dvfs_freq) {
		printk("dvfs notify invalid param");
		return ;
	}

	if (dvfs_freq->old_level == dvfs_freq->new_level)
		return ;

	old_dvfs_level = dvfs_get_info_by_level_id(dvfs_freq->old_level);
	new_dvfs_level = dvfs_get_info_by_level_id(dvfs_freq->new_level);

	if (old_dvfs_level->vdd_volt == new_dvfs_level->vdd_volt) {
		return;
	}

	key = irq_lock();

	if (old_dvfs_level->vdd_volt > new_dvfs_level->vdd_volt) {
		/* vdd voltage decrease */
		if (dvfs_freq->state == DVFS_EVENT_PRE_CHANGE) {
			spi0_set_clk_by_vdd(new_dvfs_level->vdd_volt);
			spinor_set_delaychain_by_vdd(sni, new_dvfs_level->vdd_volt);

			printk("spinor delaychain update by vdd:%d => %d\n",
					old_dvfs_level->vdd_volt, new_dvfs_level->vdd_volt);
		}
	} else {
		/* vdd voltage increase */
		if (dvfs_freq->state == DVFS_EVENT_POST_CHANGE) {
			spinor_set_delaychain_by_vdd(sni, new_dvfs_level->vdd_volt);
			spi0_set_clk_by_vdd(new_dvfs_level->vdd_volt);
			printk("spinor delaychain update by vdd:%d => %d\n",
					old_dvfs_level->vdd_volt, new_dvfs_level->vdd_volt);
		}
	}

	irq_unlock(key);
}
#else
__dvfs_notifier_func void spinor_dvfs_notify(void *user_data, struct dvfs_freqs *dvfs_freq)
{
	struct spinor_info *sni = (struct spinor_info *)user_data;
	uint32_t key;

	if (!dvfs_freq) {
		printk("dvfs notify invalid param");
		return ;
	}

	if (dvfs_freq->old_volt == dvfs_freq->new_volt)
		return ;

	key = irq_lock();

	if (dvfs_freq->old_volt > dvfs_freq->new_volt) {
		/* vdd voltage decrease */
		if (dvfs_freq->state == DVFS_EVENT_PRE_CHANGE) {
			//spi0_set_clk_by_vdd(dvfs_freq->new_volt);
			spinor_set_delaychain_by_vdd(sni, dvfs_freq->new_volt);

			printk("spinor delaychain update by vdd:%d => %d\n",
					dvfs_freq->old_volt, dvfs_freq->new_volt);
		}
	} else {
		/* vdd voltage increase */
		if (dvfs_freq->state == DVFS_EVENT_POST_CHANGE) {
			spinor_set_delaychain_by_vdd(sni, dvfs_freq->new_volt);
			//spi0_set_clk_by_vdd(dvfs_freq->new_volt);
			printk("spinor delaychain update by vdd:%d => %d\n",
					dvfs_freq->old_volt, dvfs_freq->new_volt);
		}
	}

	irq_unlock(key);
}
#endif

static struct spinor_info spinor_acts_data;
static struct dvfs_notifier __dvfs_notifier_data spinor_dvsf_notifier = {
	.dvfs_notify_func_t = spinor_dvfs_notify,
	.user_data = &spinor_acts_data,
};
#endif /* CONFIG_ACTS_DVFS_DYNAMIC_LEVEL */

#ifdef CONFIG_SPI0_NOR_DTR_MODE
__ramfunc static unsigned int spi0_cache_enter_dtr_mode(struct spinor_info *sni)
{
	struct acts_spi_reg *spi= (struct acts_spi_reg *)sni->spi.base;
	sys_clear_bit(CMU_DEVCLKEN0, CLOCK_ID_SPI0);
	//spi->delaychain = 0x3b;
	spi->ctrl |= 1<<19;
	sys_set_bit(CMU_SPI0CLK, 12); // CLKD DDR MODE
	sys_set_bit(CMU_DEVCLKEN0, CLOCK_ID_SPI0);
	return  p_spinor_api->read_chipid(sni)& 0xffffff;// read chipid for exit contimue mode
}
#endif 

void spinor_register_status_notify(spinor_callback_t cb)
{
    int key;

    LOG_DBG("callback %p", cb);

    key = irq_lock();
    if ((ahb_status_callback == NULL) && cb) {
        ahb_status_callback = cb;
    } else {
        LOG_ERR("notify func already exist!\n");
    }
    irq_unlock(key);
}

__ramfunc int spinor_acts_init(const struct device *dev)
{
	struct spinor_info *sni = DEV_DATA(dev);
	uint32_t key;
	uint8_t status, status2, status3;
	unsigned char cid;

	sni->spi.prepare_hook = spinor_acts_prepare;

	key = irq_lock();
	sni->chipid = p_spinor_api->read_chipid(sni);
	cid = (sni->chipid & 0xff0000)>>16;
	printk("read spinor chipid:0x%x, cid=%d\n", sni->chipid, cid);

	status = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS);
	status2 = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS2);
	status3 = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS3);

	printk("spinor status: {0x%02x 0x%02x 0x%02x}\n", status, status2, status3);

#ifdef CONFIG_SPINOR_SUSPEND_RESUME
		if (status2 & (SPINOR_STATUS2_SUS1|SPINOR_STATUS2_SUS2))
			spinor_resume_finished(sni);
#endif

	if (cid > 24) { //capacity = 2^cid (byte)
		p_spinor_api->set_addr_mode(sni, 4); // set 4byte mode
		sys_set_bit(sni->spi.base , 16); //spi clt bit16 4byte mode
	}

#if IS_ENABLED(CONFIG_NOR_DQ_MODE)
	spinor_dual_quad_read_mode_try(sni);
	printk("bus width : %d, and cache read use ", sni->spi.bus_width);
#else
	if (sni->spi.bus_width == 4) {
		printk("spinor is 4 line mode\n");
		sni->spi.flag |= SPI_FLAG_SPI_4XIO;
		xspi_nor_enable_status_qe(sni);
		/* enable 4x mode */
		xspi_setup_bus_width(sni, 4);
	} else if(sni->spi.bus_width == 2) {
		printk("spinor is 2 line mode\n");
		/* enable 2x mode */
		xspi_setup_bus_width(sni, 2);
	} else {
		sni->spi.bus_width = 1;
		printk("spinor is 1 line mode\n");
		/* enable 1x mode */
		xspi_setup_bus_width(sni, 1);
	}
#endif
	/* configure delay chain */
	xspi_setup_delaychain(sni, sni->spi.delay_chain);
	/* setup SPI clock rate */
	clk_set_rate(CLOCK_ID_SPI0, PROP(clock_frequency));

	/* check delay chain workable */
	sni->chipid = p_spinor_api->read_chipid(sni) & 0xffffff;

	printk("read again spi nor chipid:0x%x\n", sni->chipid);

	status = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS);
	status2 = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS2);
	status3 = p_spinor_api->read_status(sni, XSPI_NOR_CMD_READ_STATUS3);

	printk("spinor status: {0x%02x 0x%02x 0x%02x}\n", status, status2, status3);
#ifdef CONFIG_SPI0_NOR_DTR_MODE
	//volatile unsigned loop = 1;
	if (sni->spi.bus_width == 4) {
		//while(loop);
		sni->chipid = spi0_cache_enter_dtr_mode(sni);
		printk("spinor dtr mode , chipid:0x%x\n", sni->chipid);
		//while(loop);
	}
#endif

#ifdef CONFIG_SPI0_NOR_QPI_MODE
	printk("qpi enable\n");
	xspi_nor_qpi_init(sni);
	printk("qpi enable ok\n");
#endif
	//printk("nor power down\n");
	//p_spinor_api->transfer(sni, 0xB9, 0, 0, NULL, 0, 0, 0); // power down
	//printk("nor power down end\n");

#if IS_ENABLED(CONFIG_SPINOR_TEST_DELAYCHAIN)
	spinor_test_delaychain(dev);
#endif

#ifdef CONFIG_ACTS_DVFS_DYNAMIC_LEVEL
	dvfs_register_notifier(&spinor_dvsf_notifier);
#endif

#if HAS_PROP(xip_read)
	spinor_xip_init();
#endif

	irq_unlock(key);

	//flash_write_protection_set(dev, true);

	return 0;
}

#if IS_ENABLED(CONFIG_FLASH_PAGE_LAYOUT)
static void spinor_acts_pages_layout(
				const struct device *dev,
				const struct flash_pages_layout **layout,
				size_t *layout_size)
{
	*layout = &(DEV_CFG(dev)->pages_layout);
	*layout_size = 1;
}
#endif /* IS_ENABLED(CONFIG_FLASH_PAGE_LAYOUT) */

#if IS_ENABLED(CONFIG_SPINOR_DATA_PROTECTION)
extern int spinor_write_protection(const struct device *dev, bool enable);
#endif

__ramfunc int spinor_acts_write_protection(const struct device *dev, bool enable)
{
#if IS_ENABLED(CONFIG_SPINOR_DATA_PROTECTION)
	spinor_write_protection(dev, enable);
#endif
	return 0;
}

#ifdef CONFIG_FLASH_EX_OP_ENABLED
#include <drivers/flash/acts_flash_api_extensions.h>
static int spinor_acts_ex_op(const struct device *dev, uint16_t code,
			     const uintptr_t in, void *out)
{
	int rv = -ENOTSUP;
	int in_para = (int)in;
	struct spinor_info *sni = DEV_DATA(dev);
	switch (code) {
	case FLASH_ACTS_EX_OP_WP:
		rv = spinor_acts_write_protection(dev, in_para);
		break;
	case FLASH_ACTS_EX_OP_FLUSH:
		rv = 0;
		break;
	case FLASH_ACTS_EX_OP_OS_PANIC:
		sni->flag |= SPINOR_FLAG_SYS_PANIC;
		rv = 0;
		break;
	}
	return rv;
}
#endif


static const struct flash_parameters flash_acts_parameters = {
	.write_block_size = 0x1000,
	.erase_value = 0xff,
};

static const struct flash_parameters *
spinor_get_parameters(const struct device *dev)
{
	ARG_UNUSED(dev);

	return &flash_acts_parameters;
}

#ifdef CONFIG_PM_DEVICE
int spinor_pm_control(const struct device *device, enum pm_device_action action)
{
	if (action == PM_DEVICE_ACTION_RESUME) {
		sys_write32((sys_read32(SPICACHE_CTL) & ~(0x3 << 5)) | (0x1 << 5) , SPICACHE_CTL);
		//printk("late reusme = 0x%x\n",  sys_read32(SPICACHE_CTL));
	} else if(action == PM_DEVICE_ACTION_SUSPEND) {
		sys_write32((sys_read32(SPICACHE_CTL) & ~(0x3 << 5)) | (0x2 << 5) , SPICACHE_CTL);
		//printk("nor early suspend = 0x%x\n",  sys_read32(SPICACHE_CTL));
    }
    return 0;
}
#else
#define spinor_pm_control 	NULL
#endif

static struct flash_driver_api spinor_api = {
	.read = spinor_acts_read,
	.write = spinor_acts_write,
	.erase = spinor_acts_erase,
	.get_parameters = spinor_get_parameters,
#if IS_ENABLED(CONFIG_FLASH_PAGE_LAYOUT)
	.page_layout = spinor_acts_pages_layout,
#endif
#ifdef CONFIG_FLASH_EX_OP_ENABLED
	.ex_op = spinor_acts_ex_op,
#endif

};

/* system XIP spinor */
static struct spinor_info  spinor_acts_data = {
	.spi = {
		.base = SPI0_REG_BASE,
		.bus_width = PROP(bus_width),
		.delay_chain = PROP(delay_chain),
#if (PROP(dma_chan) < CONFIG_DMA_0_PCHAN_NUM)
		.dma_base= (DMA_REG_BASE + 0x100 + (PROP(dma_chan) * 0x100)),
#endif
		.flag = 0,
	},
	.flag = 0,
};

__sleepfunc void  sys_spinor_power_ctrl(uint32_t is_powerdown)
{
	struct spinor_info *sni = &spinor_acts_data;
	if (is_powerdown) {
		p_spinor_api->write_cmd(sni, 0xB9); // enter deep power down
		soc_udelay(5); // max 3us
	} else {
		//sni->spi.flag |= SPI_FLAG_NO_NEED_EXIT_CONTINUOUS_READ;
		p_spinor_api->write_cmd(sni, 0xAB);
		//sni->spi.flag &= ~SPI_FLAG_NO_NEED_EXIT_CONTINUOUS_READ;
		soc_udelay(40); // max 30us
	}
}

#if 0
void spinor_set(int bus_width, int use_dma, int nxio)
{
	spinor_acts_data.spi.bus_width = bus_width;

	if (use_dma)
		spinor_acts_data.spi.dma_base = (DMA_REG_BASE + 0x100 + (CONFIG_DMA_SPINOR_RESEVER_CHAN * 0x100));
	else
		spinor_acts_data.spi.dma_base = 0;
	if (nxio) {
		spinor_acts_data.spi.flag |= SPI_FLAG_SPI_NXIO | SPI_FLAG_WR_4IO;
	} else {
		spinor_acts_data.spi.flag &= ~(SPI_FLAG_SPI_NXIO | SPI_FLAG_WR_4IO);		
	}	
}
#endif

static const struct spinor_acts_config spi_acts_config = {
#if IS_ENABLED(CONFIG_FLASH_PAGE_LAYOUT)
	.pages_layout = {
			.pages_count = PROP(chip_size)/0x1000,
			.pages_size  = 0x1000,
		},
#endif
	.chip_size	 = PROP(chip_size),
	.page_size	 = 0x1000,
};

#if IS_ENABLED(DT_NODE_HAS_STATUS(SPINOR, okay))

PM_DEVICE_DT_DEFINE(SPINOR, spinor_pm_control);
DEVICE_DT_DEFINE(SPINOR, &spinor_acts_init, PM_DEVICE_DT_GET(SPINOR),
		    &spinor_acts_data, &spi_acts_config, PRE_KERNEL_1,
		    CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &spinor_api);
#endif

