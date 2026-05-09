/*
 * Copyright (c) 1997-2015, Actions Semi Co., Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#include <zephyr/device.h>
#include <soc.h>
#include <soc_dsp.h>
#include <dsp.h>
#include "dsp_inner.h"
#include <soc_regs.h>
#include <drivers/dvfs.h>
#include "partition/partition.h"
#include <acts_ringbuf.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(dsp_dev, CONFIG_LOG_DEFAULT_LEVEL);

#define CONFIG_DSP_NAME                  "DSP"
#define CONFIG_DSP_IRQ_PRI                0


static struct dsp_acts_data dsp_data __in_section_unique(DSP_SHARE_RAM);
static struct acts_ringbuf debug_buff  __in_section_unique(DSP_SHARE_RAM);
static u8_t debug_data_buff[0x400] __in_section_unique(DSP_SHARE_RAM);
static struct dsp_imageinfo images;

static void dsp_acts_irq_enable(void);
static void dsp_print_work(struct k_work *work);

K_WORK_DELAYABLE_DEFINE(print_work, dsp_print_work);

static int dsp_print_all_buff(void)
{
	struct acts_ringbuf *debug_buf = &debug_buff;
	char *hex_buf;
	int length;
	int i;

	hex_buf = acts_ringbuf_head_ptr(debug_buf, &length);
	if(length) {
		for(i = 0; i < length/2; i++) {
			hex_buf[i] = hex_buf[2 * i];
		}
		hex_buf[i] = 0;

#ifdef CONFIG_DSP_DEBUG_PRINT
		printk("%s", hex_buf);
#endif
        acts_ringbuf_drop(debug_buf, length);
		return acts_ringbuf_length(debug_buf);
	}
	return 0;
}

static void dsp_print_work(struct k_work *work)
{
	while(dsp_print_all_buff() > 0) {
		;
	}

	if (dsp_data.pm_status != DSP_STATUS_POWEROFF){
		k_work_reschedule(&print_work, K_MSEC(2));
	} else {
	    LOG_ERR("dspwork status: %d\n", dsp_data.pm_status);
	}
}

static void dsp_acts_isr(void *arg)
{
	/* clear irq pending bits */
	clear_dsp_irq_pending(IRQ_ID_DSP);

	dsp_acts_recv_message(arg);
}


static void dsp_acts_isr1(void *arg)
{
	struct device *dev = (struct device *)arg;
	struct dsp_acts_data *dsp_data = dev->data;

	/* clear irq pending bits */
	clear_dsp_irq1_pending(IRQ_ID_DSP1);

	if (dsp_data->cb) {
		dsp_data->cb(dsp_data->cb_data);
	}
}

static void dsp_acts_irq_disable(void)
{
	irq_disable(IRQ_ID_DSP);
    irq_disable(IRQ_ID_DSP1);
}

static void dsp_acts_register_irq1_callback(struct device *dev, dsp_irq_callback cb, void *usr_data)
{
	struct dsp_acts_data *dsp_data = dev->data;

	if (dsp_data) {
		dsp_data->cb = cb;
		dsp_data->cb_data = usr_data;
	}
}

static int wait_hw_idle_timeout(int usec_to_wait)
{
	do {
		if (dsp_check_hw_idle())
			return 0;
		if (usec_to_wait-- <= 0)
			break;
		k_busy_wait(1);
	} while (1);

	return -EAGAIN;
}

static int dsp_acts_suspend(struct device *dev)
{
	struct dsp_acts_data *dsp_data = dev->data;

	if (dsp_data->pm_status != DSP_STATUS_POWERON)
		return 0;

	/* already idle ? */
	if (!get_hw_idle()) {
		struct dsp_message message = { .id = DSP_MSG_SUSPEND, };

		k_sem_reset(&dsp_data->msg_sem);

		if (dsp_acts_send_message(dev, &message))
			return -EBUSY;

		/* wait message DSP_MSG_BOOTUP */
		if (k_sem_take(&dsp_data->msg_sem, SYS_TIMEOUT_MS(20))) {
			LOG_ERR("dsp image <%s> busy\n", dsp_data->images->name);
			return -EBUSY;
		}

		/* make sure hardware is really idle */
		if (wait_hw_idle_timeout(10))
			LOG_ERR("DSP wait idle signal timeout\n");
	}

	dsp_do_wait();
    acts_clock_peripheral_disable(CLOCK_ID_DSP);
    acts_clock_peripheral_disable(CLOCK_ID_DSP_DMA);
	acts_clock_peripheral_disable(CLOCK_ID_DSP_TIMER6);
    acts_clock_peripheral_disable(CLOCK_ID_DSP_TIMER7);

	dsp_data->pm_status = DSP_STATUS_SUSPENDED;
	LOG_ERR("DSP suspended\n");
	return 0;
}

static int dsp_acts_resume(struct device *dev)
{
	struct dsp_acts_data *dsp_data = dev->data;
	struct dsp_message message = { .id = DSP_MSG_RESUME, };

	if (dsp_data->pm_status != DSP_STATUS_SUSPENDED)
		return 0;

    acts_clock_peripheral_enable(CLOCK_ID_DSP);
    acts_clock_peripheral_enable(CLOCK_ID_DSP_DMA);
	acts_clock_peripheral_enable(CLOCK_ID_DSP_TIMER6);
    acts_clock_peripheral_enable(CLOCK_ID_DSP_TIMER7);

	dsp_undo_wait();

	if (dsp_acts_send_message(dev, &message)) {
		LOG_ERR("DSP resume failed\n");
		return -EFAULT;
	}

	dsp_data->pm_status = DSP_STATUS_POWERON;
	LOG_ERR("DSP resumed\n");
	return 0;
}

static int dsp_acts_kick(struct device *dev, uint32_t owner, uint32_t event, uint32_t params)
{
	struct dsp_acts_data *dsp_data = dev->data;

	if (dsp_data->pm_status != DSP_STATUS_POWERON)
		return -EACCES;

#if 0
	const struct dsp_acts_config *dsp_cfg = dev->config;
	struct dsp_protocol_userinfo *dsp_userinfo = dsp_cfg->dsp_userinfo;
	if (dsp_userinfo->task_state != DSP_TASK_SUSPENDED)
		return -EINPROGRESS;

	struct dsp_message message = {
		.id = DSP_MSG_KICK,
		.owner = owner,
		.param1 = event,
		.param2 = params,
	};
	return dsp_acts_send_message(dev, &message);
#else
	/* trigger irq to dsp */
    mcu_trigger_irq_to_dsp();

    /* de-trigger irq to dsp */
    mcu_untrigger_irq_to_dsp();
    return 0;
#endif
}

/* synchronize cpu and dsp clocks, both base hw timer */
static int dsp_acts_synchronize_clock(void)
{
	volatile uint16_t *p_dsp_sync_clock_status = (volatile uint16_t *)(DSP_SYNC_CLOCK_STATUS_BASE);
	volatile uint32_t *p_dsp_sync_clock_cycles = (volatile uint32_t *)(DSP_SYNC_CLOCK_CYCLES_BASE);
	uint32_t flags;
	uint16_t sync_clock_status, sync_clock_status_last;
	uint32_t sync_clock_cycles_cpu, sync_clock_cycles_cpu_end;
	uint32_t sync_clock_cycles_cpu_diff, sync_clock_cycles_cpu_diff_last = 0xffff0000;
	uint32_t sync_clock_cycles_dsp;
	uint32_t sync_clock_cycles_offset;
	uint32_t try_count = 0, match_count = 0;
	uint32_t jitter_cycles_threshold = 16;

	uint32_t log_cpu;
	uint32_t log_dsp;

	printk("synchronize cpu and dsp clocks start\n");

	flags = irq_lock();

	sync_clock_cycles_cpu = k_cycle_get_32();
	*p_dsp_sync_clock_cycles = sync_clock_cycles_cpu;
	*p_dsp_sync_clock_status = DSP_SYNC_CLOCK_START;
	sync_clock_status_last = DSP_SYNC_CLOCK_START;

	while (1) {
		sync_clock_status = *p_dsp_sync_clock_status;
		if (sync_clock_status_last == DSP_SYNC_CLOCK_START) {
			if (sync_clock_status == DSP_SYNC_CLOCK_REPLY) {
				sync_clock_cycles_dsp = *p_dsp_sync_clock_cycles;
				sync_clock_cycles_cpu_end = k_cycle_get_32();
				sync_clock_cycles_cpu_diff = sync_clock_cycles_cpu_end - sync_clock_cycles_cpu;
				
				if ((sync_clock_cycles_cpu_diff >= sync_clock_cycles_cpu_diff_last && 
				sync_clock_cycles_cpu_diff <= sync_clock_cycles_cpu_diff_last + jitter_cycles_threshold) ||
					(sync_clock_cycles_cpu_diff <= sync_clock_cycles_cpu_diff_last && 
				sync_clock_cycles_cpu_diff + jitter_cycles_threshold >= sync_clock_cycles_cpu_diff_last)) {
					match_count++;
				} else {
					match_count = 0;
				}
				try_count++;
				
				sync_clock_cycles_cpu_diff_last = sync_clock_cycles_cpu_diff;
				
				if (match_count >= 5) {
					sync_clock_cycles_offset = sync_clock_cycles_cpu - sync_clock_cycles_dsp;
					log_cpu = sync_clock_cycles_cpu;
					log_dsp = sync_clock_cycles_dsp;
					*p_dsp_sync_clock_cycles = sync_clock_cycles_offset;
					*p_dsp_sync_clock_status = DSP_SYNC_CLOCK_OFFSET;
					sync_clock_status_last = DSP_SYNC_CLOCK_OFFSET;
				} else {
					sync_clock_cycles_cpu = k_cycle_get_32();
					*p_dsp_sync_clock_cycles = sync_clock_cycles_cpu;
					*p_dsp_sync_clock_status = DSP_SYNC_CLOCK_START;
				}

				if (try_count > 20) {
					try_count = 0;
					match_count = 0;
					jitter_cycles_threshold += 16;
				}
			}
		} else {
			if (sync_clock_status == DSP_SYNC_CLOCK_CAL) {
				sync_clock_cycles_dsp = *p_dsp_sync_clock_cycles;
				sync_clock_cycles_cpu = k_cycle_get_32();
				*p_dsp_sync_clock_status = DSP_SYNC_CLOCK_NULL;
				break;
			}
		}
	}

	irq_unlock(flags);

	k_busy_wait(10); /* wait dsp recv dsp_sync_clock_null */

	printk("sync clock : 0x%x, 0x%x, %d, %d\n", sync_clock_cycles_cpu, sync_clock_cycles_dsp, \
		sync_clock_cycles_cpu_diff_last, jitter_cycles_threshold);

	return 0;
}

static int dsp_acts_power_on(struct device *dev, void *cmdbuf)
{
	struct dsp_acts_data *dsp_data = dev->data;
	const struct dsp_acts_config *dsp_cfg = dev->config;
	struct dsp_protocol_userinfo *dsp_userinfo = dsp_cfg->dsp_userinfo;

	if (dsp_data->pm_status != DSP_STATUS_POWEROFF)
		return 0;

	if (dsp_data->images->size == 0) {
		LOG_ERR("%s: no image loaded\n", __func__);
		return -EFAULT;
	}

	if (cmdbuf == NULL) {
		LOG_ERR("%s: must assign a command buffer\n", __func__);
		return -EINVAL;
	}

	memset((void *)DSP_MAILBOX_REG_BASE, 0, 0x80);

    dsp_init_clk();
	//clk_set_rate(MEMORY_ID_SHARERAM, MHZ(120)); /*SHARE RAM CLOCK*/

    dsp_data->pm_status = DSP_STATUS_POWERON;

#ifdef CONFIG_DSP_DEBUG_PRINT
	acts_ringbuf_init(&debug_buff, debug_data_buff, sizeof(debug_data_buff));
	debug_buff.dsp_ptr = mcu_to_dsp_address(debug_buff.cpu_ptr, 0);
	k_work_reschedule(&print_work, K_MSEC(2));
#endif

	/* enable dsp clock*/
	acts_clock_peripheral_enable(CLOCK_ID_DSP);
    acts_clock_peripheral_enable(CLOCK_ID_DSP_DMA);
	acts_clock_peripheral_enable(CLOCK_ID_DSP_TIMER6);
    acts_clock_peripheral_enable(CLOCK_ID_DSP_TIMER7);

	/* assert reset */
	acts_reset_peripheral_assert(RESET_ID_DSP_ALL);
	acts_reset_peripheral_assert(RESET_ID_DSP_PART);

	/* set bootargs */
	dsp_data->bootargs.command_buffer = mcu_to_dsp_address((uint32_t)cmdbuf, DATA_ADDR);
    printk("sssssss line=%d, func=%s, %p, 0x%x, 0x%x, AVDDLDO: 0x%x\n",
        __LINE__, __func__, cmdbuf, dsp_data->bootargs.command_buffer, dsp_data->bootargs.debug_buf, sys_read32(AVDDLDO_CTL));

	/* assert dsp wait signal */
	dsp_do_wait();

    //dsp_dump_info();
	dsp_soc_request_mem(0);

	/* intialize shared registers */
	dsp_cfg->dsp_mailbox->msg = MAILBOX_MSG(DSP_MSG_NULL, MSG_FLAG_ACK) ;
	dsp_cfg->dsp_mailbox->owner = 0;
	dsp_cfg->cpu_mailbox->msg = MAILBOX_MSG(DSP_MSG_NULL, MSG_FLAG_ACK) ;
	dsp_cfg->cpu_mailbox->owner = 0;

	dsp_userinfo->task_state = DSP_TASK_PRESTART;
	dsp_userinfo->error_code = DSP_NO_ERROR;

	/* set dsp vector_address */
	//set_dsp_vector_addr((unsigned int)DSP_ADDR);

	/* clear all pending */
	clear_dsp_all_irq_pending();

	/* enable dsp irq */
	dsp_acts_irq_enable();

	/* deassert dsp wait signal */
	dsp_undo_wait();

	k_sem_reset(&dsp_data->msg_sem);
	/* deassert reset */
	acts_reset_peripheral_deassert(RESET_ID_DSP_ALL);
	acts_reset_peripheral_deassert(RESET_ID_DSP_PART);

	/* wait message DSP_MSG_STATE_CHANGED.DSP_TASK_STARTED */
	if (k_sem_take(&dsp_data->msg_sem, SYS_TIMEOUT_MS(3000))) {
		LOG_ERR("dsp image <%s> cannot boot up\n", dsp_data->images->name);
		dsp_dump_info();
        while(1) k_usleep(5000);
		goto cleanup;
	}

	if (dsp_data->need_sync_clock == 'C') {
		dsp_acts_synchronize_clock();
	}

	//LOG_ERR("DSP power on %d %p\n", dsp_userinfo->func_size, dsp_userinfo->func_table);
	return 0;
cleanup:
	dsp_acts_irq_disable();
	acts_clock_peripheral_disable(CLOCK_ID_DSP);
    acts_clock_peripheral_disable(CLOCK_ID_DSP_DMA);
	acts_clock_peripheral_disable(CLOCK_ID_DSP_TIMER6);
    acts_clock_peripheral_disable(CLOCK_ID_DSP_TIMER7);
	acts_reset_peripheral_assert(RESET_ID_DSP_ALL);
	acts_reset_peripheral_assert(RESET_ID_DSP_PART);

	return -ETIMEDOUT;
}

static int dsp_acts_power_off(struct device *dev)
{
	const struct dsp_acts_config *dsp_cfg = dev->config;
	struct dsp_acts_data *dsp_data = dev->data;

	if (dsp_data->pm_status == DSP_STATUS_POWEROFF)
		return 0;

	/* assert dsp wait signal */
	dsp_do_wait();

	/* disable dsp irq */
	dsp_acts_irq_disable();

	/* assert reset dsp module */
	acts_reset_peripheral_assert(RESET_ID_DSP_ALL);
	acts_reset_peripheral_assert(RESET_ID_DSP_PART);

	/* disable dsp clock*/
	acts_clock_peripheral_disable(CLOCK_ID_DSP);
    acts_clock_peripheral_disable(CLOCK_ID_DSP_DMA);
	acts_clock_peripheral_disable(CLOCK_ID_DSP_TIMER6);
    acts_clock_peripheral_disable(CLOCK_ID_DSP_TIMER7);

	//clk_set_rate(MEMORY_ID_SHARERAM, MHZ(32));

	dsp_deinit_clk();

	/* deassert dsp wait signal */
	dsp_undo_wait();

	/* clear page mapping */
	clear_dsp_pageaddr();

	dsp_cfg->dsp_userinfo->task_state = DSP_TASK_DEAD;
	dsp_data->pm_status = DSP_STATUS_POWEROFF;

	dsp_print_all_buff();
	acts_ringbuf_drop_all(&debug_buff);
    dsp_soc_release_mem(0);

#ifdef CONFIG_DSP_DEBUG_PRINT
	k_work_cancel_delayable(&print_work);
#endif

	LOG_INF("DSP power off\n");
	return 0;
}

static int acts_request_userinfo(struct device *dev, int request, void *info)
{
	const struct dsp_acts_config *dsp_cfg = dev->config;
	struct dsp_protocol_userinfo *dsp_userinfo = dsp_cfg->dsp_userinfo;

	switch (request) {
	case DSP_REQUEST_TASK_STATE:
		*(int *)info = dsp_userinfo->task_state;
		break;
	case DSP_REQUEST_ERROR_CODE:
		*(int *)info = dsp_userinfo->error_code;
		break;
	case DSP_REQUEST_DEBUG_INFO:
        *(uint32_t*)info = DSP_DEBUG_REGION_REGISTER_BASE;
        break;
	case DSP_REQUEST_APP_INFO:
        *(uint32_t*)info = DSP_APP_INFO_BASE;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

static void dsp_nor_code_mapping(uint8_t file_id, uint32_t map_addr)
{
    const struct partition_entry *part = partition_get_part(file_id);
    if(part) {
        for (int i = CACHE_MAPPING_ITEM_NUM - 1; i >= 0; i--) {
    		if (soc_memctrl_item_is_free(i)) {
    			printk("slot=%d  to map nor phy addr 0x%x, map=0x%x\n", i, part->file_offset, map_addr);
    			/* mapping size: 1MB */
                soc_memctrl_set_mapping_size(i, map_addr, part->file_offset, CACHE_MAPPING_PAGE_1MB);
                soc_memctrl_cache_invalid();
    			break;
    		}
    	}
    }
}

static int dsp_acts_init(const struct device *dev)
{
	const struct dsp_acts_config *dsp_cfg = dev->config;
	struct dsp_acts_data *dsp_data = dev->data;

    memset(dsp_data, 0, sizeof(struct dsp_acts_data));
	acts_ringbuf_init(&debug_buff, debug_data_buff, sizeof(debug_data_buff));
	debug_buff.dsp_ptr = mcu_to_dsp_address(debug_buff.cpu_ptr, 0);
	dsp_data->bootargs.debug_buf = mcu_to_dsp_address(POINTER_TO_UINT(&debug_buff), DATA_ADDR);
	dsp_data->images = &images;

	dsp_cfg->dsp_userinfo->task_state = DSP_TASK_DEAD;
	k_sem_init(&dsp_data->msg_sem, 0, 1);
	k_mutex_init(&dsp_data->msg_mutex);

	dsp_data->pm_status = DSP_STATUS_POWEROFF;
	memset(dsp_cfg->dsp_mailbox, 0, sizeof(struct dsp_protocol_mailbox));
	memset(dsp_cfg->cpu_mailbox, 0, sizeof(struct dsp_protocol_mailbox));
	memset(dsp_cfg->dsp_userinfo, 0, sizeof(struct dsp_protocol_userinfo));

#if 0
    volatile uint32_t *spi0 = (volatile uint32_t *)SPI0_CTL;
    *spi0 &= ~(1 << 4);
    for(volatile int i=0; i<100; i++);
    *spi0 |= (1 << 4);
#endif

    // map dsp_xip partition to virtual addr: 0x10800000, dsp addr: 0x42400000
    dsp_nor_code_mapping(21, 0x10800000);
    // map dsp_xip partition to virtual addr: 0x10900000, dsp addr: 0x42480000
    dsp_nor_code_mapping(22, 0x10900000);

    int *p = (int*)0x10800000;
    printk("dsp xip data no reset: 0x%08x 0x%08x 0x%08x 0x%08x\n",
        *(p + 0), *(p + 1), *(p + 16530 - 2), *(p + 16530 - 1));
	return 0;
}

static const struct dsp_acts_config dsp_acts_config = {
	.dsp_mailbox = (struct dsp_protocol_mailbox *)DSP_M2D_MAILBOX_REGISTER_BASE,
	.cpu_mailbox = (struct dsp_protocol_mailbox *)DSP_D2M_MAILBOX_REGISTER_BASE,
	.dsp_userinfo = (struct dsp_protocol_userinfo *)DSP_USER_REGION_REGISTER_BASE,
};

const struct dsp_driver_api dsp_drv_api = {
	.poweron = dsp_acts_power_on,
	.poweroff = dsp_acts_power_off,
	.suspend = dsp_acts_suspend,
	.resume = dsp_acts_resume,
	.kick = dsp_acts_kick,
	.register_message_handler = dsp_acts_register_message_handler,
	.request_image = dsp_acts_request_image,
	.release_image = dsp_acts_release_image,
	.send_message = dsp_acts_send_message,
	.request_userinfo = acts_request_userinfo,
	.register_irq1_callback = dsp_acts_register_irq1_callback,
};

DEVICE_DEFINE(dsp_acts, CONFIG_DSP_NAME,
		dsp_acts_init, NULL, &dsp_data, &dsp_acts_config,
		POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &dsp_drv_api);


static void dsp_acts_irq_enable(void)
{
	IRQ_CONNECT(IRQ_ID_DSP, CONFIG_DSP_IRQ_PRI, dsp_acts_isr, DEVICE_GET(dsp_acts), 0);
	irq_enable(IRQ_ID_DSP);

	IRQ_CONNECT(IRQ_ID_DSP1, CONFIG_DSP_IRQ_PRI, dsp_acts_isr1, DEVICE_GET(dsp_acts), 0);
	irq_enable(IRQ_ID_DSP1);
}

