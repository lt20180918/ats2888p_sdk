/*
 * Copyright (c) 2018 Justin Watson
 *
 * SPDX-License-Identifier: Apache-2.0
 */


#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <soc.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_utils.h>


#define DT_DRV_COMPAT	actions_acts_gpio_v1

#define GPIONODE(idx)	DT_NODELABEL(gpio##idx)

#define PROP(idx, prop)	DT_PROP(GPIONODE(idx), prop)
#define HAS_PROP(idx, prop)	DT_NODE_HAS_PROP(GPIONODE(idx), prop)

#define REG_BASE(idx) DT_REG_ADDR(GPIONODE(idx))
#define GPIO_GROUP(idx) PROP(idx, group)

#define IRQN(idx) DT_IRQN(GPIONODE(idx))
#define IRQ_PRIO(idx) DT_IRQ(GPIONODE(idx), priority)


#define GPIO_MAX_GRP	(4)
#define WIO_GROUP (GPIO_MAX_GRP)
#define WIO_PIN_NUM (3)
#define WIO_DELAY_TIME (200)


/** Enable GPIO pin debounce.
 *
 * @note Drivers that do not support a debounce feature should ignore
 * this flag rather than rejecting the configuration with -ENOTSUP.
 */
#define GPIO_INT_DEBOUNCE              (1U << 28)

static struct device *g_gpio_dev[GPIO_MAX_GRP + 1];

struct gpio_acts_config {
	/* gpio_driver_config needs to be first */
	struct gpio_driver_config common;
	uint32_t base;
	uint8_t grp;
};

struct gpio_acts_runtime {
	/* gpio_data needs to be first */
	struct gpio_driver_data common;
	sys_slist_t cb;
};

#define DEV_CFG(dev) \
	((const struct gpio_acts_config * const)(dev)->config)
#define DEV_DATA(dev) \
	((struct gpio_acts_runtime * const)(dev)->data)


static int gpio_acts_port_get_raw(const struct device *dev, uint32_t *value)
{
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num = cfg->grp*32;
	unsigned int key;
	
	key = irq_lock();
	
#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		//gpio
		*value = sys_read32(GPIO_REG_IDAT(cfg->base, pin_num));
	}else{
		//wio
		*value = 0;
		for(pin_num = 0; pin_num < WIO_PIN_NUM; pin_num++){
			*value |= ((sys_read32(REG_BASE(4) + pin_num * 4) >> 16) & 0x01) << pin_num;
		}
	}
#else
	*value = sys_read32(GPIO_REG_IDAT(cfg->base, pin_num));
#endif

	irq_unlock(key);

	return 0;
}

static int gpio_acts_port_set_masked_raw(const struct device *dev, uint32_t mask,
					uint32_t value)
{
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num = cfg->grp*32;
	unsigned int val, key;
	
	key = irq_lock();
	
#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		//gpio
		val = sys_read32(GPIO_REG_ODAT(cfg->base, pin_num));
		val = (val&~mask) | (mask & value);
		sys_write32(val, GPIO_REG_ODAT(cfg->base, pin_num));
	}else{
		//wio
		val = 0;
		for(pin_num = 0; pin_num < WIO_PIN_NUM; pin_num++){
			val |= ((sys_read32(REG_BASE(4) + pin_num * 4) >> 16) & 0x01) << pin_num;
		}

		val = (val&~mask) | (mask & value);

		for(pin_num = 0; pin_num < WIO_PIN_NUM; pin_num++){
			if(val & (1 << pin_num)){
				sys_write32(sys_read32(REG_BASE(4) + pin_num * 4) | (1 << 16), REG_BASE(4) + pin_num * 4);
			}else{
				sys_write32(sys_read32(REG_BASE(4) + pin_num * 4) & (~(1 << 16)), REG_BASE(4) + pin_num * 4);
			}
		}
	}
#else
	val = sys_read32(GPIO_REG_ODAT(cfg->base, pin_num));
	val = (val&~mask) | (mask & value);
	sys_write32(val, GPIO_REG_ODAT(cfg->base, pin_num));
#endif

	irq_unlock(key);

	if(cfg->grp == WIO_GROUP){
        k_busy_wait(WIO_DELAY_TIME);
	}
	
	return 0;
}

static int gpio_acts_port_set_bits_raw(const struct device *dev, uint32_t mask)
{

	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num = cfg->grp*32;
	unsigned int key;
	
	key = irq_lock();
	
#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		//gpio
		sys_write32(mask, GPIO_REG_BSR(cfg->base, pin_num));
	}else{
		//wio
		for(pin_num = 0; pin_num < WIO_PIN_NUM; pin_num++){
			if(mask & (1 << pin_num)){
				sys_write32(sys_read32(REG_BASE(4) + pin_num * 4) | (1 << 16), REG_BASE(4) + pin_num * 4);
			}
		}
	}
#else
	sys_write32(mask, GPIO_REG_BSR(cfg->base, pin_num));
#endif

	irq_unlock(key);

	if(cfg->grp == WIO_GROUP){
        k_busy_wait(WIO_DELAY_TIME);
	}
	
	return 0;
}

static int gpio_acts_port_clear_bits_raw(const struct device *dev, uint32_t mask)
{
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num = cfg->grp*32;
	unsigned int key;
	key = irq_lock();
	
#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		sys_write32(mask, GPIO_REG_BRR(cfg->base, pin_num));
	}else{
		for(pin_num = 0; pin_num < WIO_PIN_NUM; pin_num++){
			if(mask & (1 << pin_num)){
				sys_write32(sys_read32(REG_BASE(4) + pin_num * 4) & (~(1 << 16)), REG_BASE(4) + pin_num * 4);
			}
		}
	}
#else
	sys_write32(mask, GPIO_REG_BRR(cfg->base, pin_num));
#endif

	irq_unlock(key);

	if(cfg->grp == WIO_GROUP){
        k_busy_wait(WIO_DELAY_TIME);
	}
	
	return 0;
}

static int gpio_acts_config(const struct device *dev, gpio_pin_t pin,
			   gpio_flags_t flags)
{
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num = cfg->grp*32 + pin;
	unsigned int val, key, set_val, set_mask;
	int reg_addr;

	set_val = 0;
	set_mask = 0xfff;
	if (flags & GPIO_OUTPUT){
		if (flags & GPIO_OUTPUT_INIT_HIGH) {
			/* Set the pin. */
			gpio_acts_port_set_bits_raw(dev, BIT(pin));
		}
		if (flags & GPIO_OUTPUT_INIT_LOW) {
			/* Clear the pin. */
			gpio_acts_port_clear_bits_raw(dev, BIT(pin));
		}
		set_val  = GPIO_CTL_GPIO_OUTEN;
		set_val &= ~GPIO_CTL_SMIT;
	}else if (flags & GPIO_INPUT){
		set_val  = GPIO_CTL_GPIO_INEN;
		set_val |= GPIO_CTL_SMIT;
	}

	if (flags & GPIO_PULL_UP)
		set_val |= GPIO_CTL_PULLUP;
	if (flags & GPIO_PULL_DOWN)
		set_val |= GPIO_CTL_PULLDOWN;
	if (flags & GPIO_INT_DEBOUNCE)
		set_val |= GPIO_CTL_SMIT;

	key = irq_lock();
	
#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		reg_addr = GPIO_REG_CTL(cfg->base, pin_num);
	}else{
		reg_addr = REG_BASE(4) + pin * 4;
	}
#else
	reg_addr = GPIO_REG_CTL(cfg->base, pin_num);
#endif

	val = sys_read32(reg_addr);
	val &= ~set_mask;
	val |= set_val;
	sys_write32(val, reg_addr);
	irq_unlock(key);

	if(cfg->grp == WIO_GROUP){
        k_busy_wait(WIO_DELAY_TIME);
	}
	
	return 0;;
}


static int gpio_acts_port_toggle_bits(const struct device *dev, uint32_t mask)
{
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num = cfg->grp*32;
	unsigned int val, key;
	
	key = irq_lock();
	
#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		val = sys_read32(GPIO_REG_ODAT(cfg->base, pin_num));
		val ^= mask;
		sys_write32(val, GPIO_REG_ODAT(cfg->base, pin_num));
	}else{
		for(pin_num = 0; pin_num < WIO_PIN_NUM; pin_num++){
			if(mask & (1 << pin_num)){
				sys_write32(sys_read32(REG_BASE(4) + pin_num * 4) ^ (1 << 16), REG_BASE(4) + pin_num * 4);
			}
		}
	}
#else
	val = sys_read32(GPIO_REG_ODAT(cfg->base, pin_num));
	val ^= mask;
	sys_write32(val, GPIO_REG_ODAT(cfg->base, pin_num));
#endif

	irq_unlock(key);

	if(cfg->grp == WIO_GROUP){
        k_busy_wait(WIO_DELAY_TIME);
	}
	
	return 0;
}


static int gpio_acts_pin_interrupt_configure(const struct device *dev,
		gpio_pin_t pin, enum gpio_int_mode mode,
		enum gpio_int_trig trig)
{
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	int pin_num, reg_addr;
	unsigned int val, key, set_val, set_mask;

#if IS_ENABLED(CONFIG_WIO)
	if(cfg->grp != WIO_GROUP){
		pin_num = cfg->grp*32 + pin;
		reg_addr = GPIO_REG_CTL(cfg->base, pin_num);
	}else{
		pin_num = pin;
		reg_addr = REG_BASE(4) + pin_num * 4;
	}
#else
	pin_num = cfg->grp*32 + pin;
	reg_addr = GPIO_REG_CTL(cfg->base, pin_num);
#endif

	//must clear mfp mask to GPIO function
	set_mask = GPIO_CTL_INTC_MASK | GPIO_CTL_INTC_EN | GPIO_CTL_INC_TRIGGER_MASK | GPIO_CTL_MFP_MASK;
	set_val = GPIO_CTL_INTC_MASK | GPIO_CTL_INTC_EN;

	if(cfg->grp == WIO_GROUP){
		if(mode != GPIO_INT_MODE_DISABLED){
			//wio must set input enable
			set_val |= 	GPIO_CTL_GPIO_INEN | GPIO_CTL_PULLUP;
		}
	}

	if(mode == GPIO_INT_MODE_DISABLED){
		set_val = 0;
	}else if(mode == GPIO_INT_MODE_LEVEL){
		if(trig == GPIO_INT_TRIG_LOW)
			set_val |= GPIO_CTL_INC_TRIGGER_LOW_LEVEL;
		else
			set_val |= GPIO_CTL_INC_TRIGGER_HIGH_LEVEL;
	}else{ //GPIO_INT_MODE_EDGE
		if(trig == GPIO_INT_TRIG_LOW)
			set_val |= GPIO_CTL_INC_TRIGGER_FALLING_EDGE;
		else  if(trig == GPIO_INT_TRIG_HIGH)
			set_val |= GPIO_CTL_INC_TRIGGER_RISING_EDGE;
		else
			set_val |= GPIO_CTL_INC_TRIGGER_DUAL_EDGE;
	}

	key = irq_lock();
	val = sys_read32(reg_addr);
	val &= ~set_mask;
	val |= set_val;
	sys_write32(val, reg_addr);

	irq_unlock(key);

	if(cfg->grp == WIO_GROUP){
        k_busy_wait(WIO_DELAY_TIME);
	}
	
	return 0;
}

static void gpio_acts_isr(void *arg)
{
	struct device *dev = (struct device *)arg;
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);
	struct gpio_acts_runtime *context;
	uint32_t int_stat, i;
	
	for(i = 0; i < GPIO_MAX_IRQ_GRP; i++ ){
		int_stat = sys_read32(GPIO_REG_IRQ_PD(cfg->base, i*32));
		if(int_stat){
			if(g_gpio_dev[i] != NULL){
				context = g_gpio_dev[i]->data;
				gpio_fire_callbacks(&context->cb, dev, int_stat);
			}else{
				printk("gpio-irq:err,grp=%d,stat=0x%x\n", i, int_stat);
			}
			sys_write32(int_stat, GPIO_REG_IRQ_PD(cfg->base, i*32));
		}
	}

#if IS_ENABLED(CONFIG_WIO)
	for(i = 0; i < GPIO_WIO_MAX_PIN_NUM; i++ ){
		int_stat = sys_read32(REG_BASE(4) + i * 4) & WIO_CTL_INT_PD_MASK;
		if(int_stat){
			if(g_gpio_dev[WIO_GROUP] != NULL){
				context = g_gpio_dev[WIO_GROUP]->data;
				gpio_fire_callbacks(&context->cb, dev, (1 << i));
			}else{
				printk("WIO-irq:err,pin=%d,stat=0x%x\n", i, int_stat);
			}
			sys_write32(sys_read32(REG_BASE(4) + i * 4), REG_BASE(4) + i * 4);
		}
	}
#endif
}

static int gpio_acts_manage_callback(const struct device *port,
				    struct gpio_callback *callback,
				    bool set)
{
	struct gpio_acts_runtime *context = port->data;

	return gpio_manage_callback(&context->cb, callback, set);
}

static const struct gpio_driver_api gpio_acts_api = {
	.pin_configure = gpio_acts_config,
	.port_get_raw = gpio_acts_port_get_raw,
	.port_set_masked_raw = gpio_acts_port_set_masked_raw,
	.port_set_bits_raw = gpio_acts_port_set_bits_raw,
	.port_clear_bits_raw = gpio_acts_port_clear_bits_raw,
	.port_toggle_bits = gpio_acts_port_toggle_bits,
	.pin_interrupt_configure = gpio_acts_pin_interrupt_configure,
	.manage_callback = gpio_acts_manage_callback,
};

static void port_acts_config_func(const struct device *dev);


/* acts gpio init */
int gpio_acts_init(const struct device *dev)
{
	static uint8_t b_init=0;
	const struct gpio_acts_config * const cfg = DEV_CFG(dev);

	if(cfg->grp <= GPIO_MAX_GRP) {
		if(NULL == g_gpio_dev[cfg->grp]) {
			g_gpio_dev[cfg->grp] = (struct device *)dev; /*save for irq func*/
		}
	} else {
		return 0;
	}

	if(b_init == 0){
		port_acts_config_func(dev);
		b_init = 1;
		sys_write32(sys_read32(CMU_DEVCLKEN1) | (1<<29), CMU_DEVCLKEN1); //enable exintclk
		printk("gpio irq init\n");
	}
	return 0;
}


#define GPIO_ACTS_INIT(n)						\
 	static const struct gpio_acts_config port_##n##_acts_config = {	\
		.common = {						\
			.port_pin_mask = 0xffffffff,\
		},							\
		.base = REG_BASE(n),			\
		.grp = GPIO_GROUP(n),		\
	};								\
									\
	static struct gpio_acts_runtime port_##n##_acts_runtime;		\
									\
	DEVICE_DT_DEFINE(GPIONODE(n), &gpio_acts_init, NULL, &port_##n##_acts_runtime,    \
			  	&port_##n##_acts_config, PRE_KERNEL_1,		   \
			  	CONFIG_KERNEL_INIT_PRIORITY_OBJECTS, \
			  	&gpio_acts_api);


#if IS_ENABLED(CONFIG_GPIO_A)
	GPIO_ACTS_INIT(0)
#endif

#if IS_ENABLED(CONFIG_GPIO_B)
	GPIO_ACTS_INIT(1)
#endif

#if IS_ENABLED(CONFIG_GPIO_C)
	GPIO_ACTS_INIT(2)
#endif

#if IS_ENABLED(CONFIG_GPIO_D)
	GPIO_ACTS_INIT(3)
#endif

#if IS_ENABLED(CONFIG_WIO)
	GPIO_ACTS_INIT(4)
#endif


static void port_acts_config_func(const struct device *dev)
{
	IRQ_CONNECT(IRQN(0), IRQ_PRIO(0),
			gpio_acts_isr,
			DEVICE_DT_GET(GPIONODE(0)), 0);
	irq_enable(IRQN(0));
}

