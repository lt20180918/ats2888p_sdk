/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/drivers/watchdog.h>
#include <soc.h>

#define DT_DRV_COMPAT actions_acts_wdt

#define WDTNODE	DT_NODELABEL(wdt0)

#define IRQN DT_INST_IRQN(0)
#define IRQ_PRIO DT_INST_IRQ(0, priority)

#define WD_CTL_EN				(1 << 4)
#define WD_CTL_CLKSEL_MASK		(0x7 << 1)
#define WD_CTL_CLKSEL_SHIFT		(1)
#define WD_CTL_CLKSEL(n)		((n) << WD_CTL_CLKSEL_SHIFT)
#define WD_CTL_CLR				(1 << 0)
#define WD_CTL_IRQ_PD			(1 << 6)
#define WD_CTL_IRQ_EN			(1 << 5)

#if defined (CONFIG_SOC_SERIES_EAGLE)
#define WD_CTL_WTC_IRQ_EN				(1 << 7)
#define WD_CTL_WTC_SHIFT		(8)
#define WD_CTL_WTC_MASK		(0x1ff << WD_CTL_WTC_SHIFT)
#define WD_CTL_WTCSET(n)		((n) << WD_CTL_WTC_SHIFT)
#define WD_CTL_WRC_SHIFT		(17)
#define WD_CTL_WRC_MASK		(0x1ff << WD_CTL_WRC_SHIFT)
#define WD_CTL_WRCSET(n)		((n) << WD_CTL_WRC_SHIFT)
#define WD_CTL_WTC_IRQ_PD			(1 << 28)
#endif

#ifndef CONFIG_SOC_SERIES_EAGLE
/* timeout: 176ms * 2^n */
#define WD_TIMEOUT_CLKSEL_TO_MS(n)	(176 << (n))
#define WD_TIMEOUT_MS_TO_CLKSEL(ms)	(find_msb_set(((ms) + 1) / 176))
#else
#define WD_TIMEOUT_MS_TO_CLKSEL(ms)	(find_msb_set(((ms) + 1) / CONFIG_WDT_ACTS_WD_TIMER_COUNTER))
#define WD_RESET_MS_TO_CLKSEL(ms)	(find_msb_set(((ms) + 1) / (CONFIG_WDT_ACTS_WD_TIMER_COUNTER + CONFIG_WDT_ACTS_WD_RESET_COUNTER)))
#endif

/* Device data struct */
struct acts_watchdog_data {
	uint32_t base;
	wdt_callback_t g_irq_handler_wdg;
};

/* Watchdog registers struct */
typedef struct acts_watchdog_controller {
	volatile uint32_t ctrl;
} watchdog_register_t;

#define WDG_DATA(dev) \
	((struct acts_watchdog_data * const)(dev)->data)
#define WDG_STRUCT(dev) \
	((struct acts_watchdog_controller *)(WDG_DATA(dev))->base)


static void wdg_acts_enable(const struct device *dev)
{
	struct acts_watchdog_controller *wdg = WDG_STRUCT(dev);
	uint32_t value;

	value = wdg->ctrl;
    value |= WD_CTL_EN;
	
	wdg->ctrl = value;

	printk("wdt enable: 0x%x\n", wdg->ctrl);
}

static int wdg_acts_disable(const struct device *dev)
{
	struct acts_watchdog_controller *wdg = WDG_STRUCT(dev);
	uint32_t value;

	value = wdg->ctrl;
    value &= (~WD_CTL_EN);
	
	wdg->ctrl = value;	

	printk("wdt disable: 0x%x\n", wdg->ctrl);

	return 0;
}

static void wdg_acts_clear_irq_pd(void *arg)
{
	struct device *dev = arg;
	struct acts_watchdog_controller *wdg = WDG_STRUCT(dev);
	uint32_t value;

	value = wdg->ctrl;

	wdg->ctrl = value;
}

static void wdg_irq_handler(void *arg)
{
	struct device *dev = arg;

	wdg_acts_clear_irq_pd(arg);

	if (WDG_DATA(dev)->g_irq_handler_wdg) {
		WDG_DATA(dev)->g_irq_handler_wdg(arg, 0);
	}
}

static int wdg_acts_feed(const struct device *dev, int channel_id)
{
	struct acts_watchdog_controller *wdg = WDG_STRUCT(dev);
	uint32_t value;

	ARG_UNUSED(channel_id);

	value = wdg->ctrl;
	value |= WD_CTL_CLR;
	wdg->ctrl = value;
	
	return 0;
}

static int wdg_acts_setup(const struct device *dev, uint8_t options)
{
	ARG_UNUSED(options);

	wdg_acts_enable(dev);

	return 0;
}

static int wdg_acts_install_timeout(const struct device *dev,
				     const struct wdt_timeout_cfg *cfg)
{
	struct acts_watchdog_controller *wdg = WDG_STRUCT(dev);
	uint32_t value;	
	int clksel;	

	if (cfg->flags != WDT_FLAG_RESET_SOC) {
		return -ENOTSUP;
	}

	if (cfg->window.max == 0U) {
		return -EINVAL;
	}

#ifndef CONFIG_SOC_SERIES_EAGLE
	clksel = WD_TIMEOUT_MS_TO_CLKSEL(cfg->window.max);
	value = wdg->ctrl;

	if (cfg->callback == NULL) {
		WDG_DATA(dev)->g_irq_handler_wdg = NULL;
		irq_disable(IRQN);

		value &= (~WD_CTL_CLKSEL_MASK);
		value |= WD_CTL_CLKSEL(clksel);

		value &= (~WD_CTL_IRQ_EN);
		wdg->ctrl = value;
	} else {
		WDG_DATA(dev)->g_irq_handler_wdg = cfg->callback;
		IRQ_CONNECT(IRQN, IRQ_PRIO, wdg_irq_handler, DEVICE_DT_INST_GET(0), 0);
		irq_enable(IRQN);

		value &= (~WD_CTL_CLKSEL_MASK);
		value |= WD_CTL_CLKSEL(clksel);

		value |= WD_CTL_IRQ_EN;
		wdg->ctrl = value;		
	}
#else //eagle
	value = wdg->ctrl;

	if (cfg->callback == NULL) {
		if(CONFIG_WDT_MODE_SELECT == 1) {
			//only irq
			printk("wdt mode error: %d\n", CONFIG_WDT_MODE_SELECT);
			return -EINVAL;
		} else if (CONFIG_WDT_MODE_SELECT == 0) {
			//only reset
			WDG_DATA(dev)->g_irq_handler_wdg = NULL;
			irq_disable(IRQN);
		} else {
			; //empty
		}

		clksel = WD_RESET_MS_TO_CLKSEL(cfg->window.max);
		if(clksel >= 7) {
			printk("param error!");
			printk("wdg ms: %d, cnt: %d, clksel: %d\n", cfg->window.max, \
				CONFIG_WDT_ACTS_WD_TIMER_COUNTER + CONFIG_WDT_ACTS_WD_RESET_COUNTER, clksel);
			return -EINVAL;
		} else {
			printk("wdg ms: %d, cnt: %d, clksel: %d\n", cfg->window.max, \
				CONFIG_WDT_ACTS_WD_TIMER_COUNTER + CONFIG_WDT_ACTS_WD_RESET_COUNTER, clksel);			
		}

		value &= (~WD_CTL_WRC_MASK);
		value |= WD_CTL_WRCSET(CONFIG_WDT_ACTS_WD_RESET_COUNTER);

		value &= (~WD_CTL_WTC_MASK);
		value |= WD_CTL_WTCSET(CONFIG_WDT_ACTS_WD_TIMER_COUNTER);		

		value &= (~WD_CTL_CLKSEL_MASK);
		value |= WD_CTL_CLKSEL(clksel);

		value &= (~WD_CTL_IRQ_EN);
		if (CONFIG_WDT_MODE_SELECT == 0) {
			value &= (~WD_CTL_WTC_IRQ_EN);
		}
		wdg->ctrl = value;
	} else {
		if(CONFIG_WDT_MODE_SELECT == 0) {
			//only reset
			printk("wdt mode error: %d\n", CONFIG_WDT_MODE_SELECT);
			return -EINVAL;
		} 

		WDG_DATA(dev)->g_irq_handler_wdg = cfg->callback;
		IRQ_CONNECT(IRQN, IRQ_PRIO, wdg_irq_handler, DEVICE_DT_INST_GET(0), 0);
		irq_enable(IRQN);

		clksel = WD_TIMEOUT_MS_TO_CLKSEL(cfg->window.max);
		if(clksel >= 7) {
			printk("param error!");
			printk("wdg ms: %d, cnt: %d, clksel: %d\n", cfg->window.max, \
				CONFIG_WDT_ACTS_WD_TIMER_COUNTER, clksel);
			return -EINVAL;
		} else {
			printk("wdg ms: %d, cnt: %d, clksel: %d\n", cfg->window.max, \
				CONFIG_WDT_ACTS_WD_TIMER_COUNTER, clksel);			
		}

		value &= (~WD_CTL_WTC_MASK);
		value |= WD_CTL_WTCSET(CONFIG_WDT_ACTS_WD_TIMER_COUNTER);

		value &= (~WD_CTL_CLKSEL_MASK);
		value |= WD_CTL_CLKSEL(clksel);

		value |= WD_CTL_IRQ_EN;
		value |= WD_CTL_WTC_IRQ_EN;
		wdg->ctrl = value;		
	}

#endif

	return 0;
}

static const struct wdt_driver_api wdg_acts_driver_api = {
	.setup = wdg_acts_setup,
	.disable = wdg_acts_disable,
	.install_timeout = wdg_acts_install_timeout,
	.feed = wdg_acts_feed,
};

static int wdg_acts_init(const struct device *dev)
{
	struct acts_watchdog_controller *wdg = WDG_STRUCT(dev);

	wdg->ctrl = 0;

	wd_clear_wdreset_cnt();
#ifdef CONFIG_WDT_ACTS_START_AT_BOOT
	wdg_acts_enable(dev);
#endif

	printk("wdt init: 0x%x\n", wdg->ctrl);

	return 0;
}

static struct acts_watchdog_data acts_wdg_dev_data = {
	.base = DT_INST_REG_ADDR(0)
};


#if DT_NODE_HAS_STATUS(WDTNODE, okay)
DEVICE_DT_INST_DEFINE(0, wdg_acts_init, NULL,
		    &acts_wdg_dev_data, NULL,
		    POST_KERNEL, 91,
		    &wdg_acts_driver_api);
#endif

