/*
 * Copyright (c) 2017 Actions Semiconductor Co., Ltd
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief infrared ir-key driver for Actions SoC
 */

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/sys/util.h>
#include <zephyr/sys/byteorder.h>
#include <drivers/input/input_dev.h>
#include <drivers/dev_acts.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/drivers/gpio.h>

#include <soc_pmu.h>
#include <soc.h>

#include <zephyr/logging/log.h>
LOG_MODULE_REGISTER(irkey_acts, LOG_LEVEL_INF);

#define DT_DRV_COMPAT actions_acts_irkey

#define IRKEY_POLL_RELEASE_MS  200
#define IRKEY_POLL_USERCODE_MS 100

/* IR register bits define */
#define IRC_CTL_IIE  (0x1 << 2)
#define IRC_CTL_IRCE (0x1 << 3)

#define IRC_DBEN (0x1 << 8)
#define IRC_DBC  (0x14 << 0)

#define IRC_STA_UCMP (0x1 << 6)
#define IRC_STA_KDCM (0x1 << 5)
#define IRC_STA_RCD  (0x1 << 4)
#define IRC_STA_IIP  (0x1 << 2)
#define IRC_STA_IREP (0x1 << 0)

/* IR status register hardware status bit define */
#define IREP       0
#define IIP        2
#define WUP        3
#define RCD        4
#define IWKCDMP    5
#define IWKCDM     6
#define CCMP       8
#define CCM        9
#define LDCM       11
#define PROTOCOL   13
#define DET_PRO_PD 15

/* ir controller data struct define */
struct ir_acts_controller {
    volatile uint32_t rx_ctl;
    volatile uint32_t rx_stat;
    volatile uint32_t rx_icc0;
    volatile uint32_t rx_icc1;
    volatile uint32_t rx_icc2;
    volatile uint32_t rx_icc3;
    volatile uint32_t rx_rcc;
    volatile uint32_t rx_iwkdc0;
    volatile uint32_t rx_iwkdc1;
    volatile uint32_t rx_iwkdc2;
    volatile uint32_t rx_iwkdc3;
    volatile uint32_t rx_kdc;
    volatile uint32_t reserved[52];
    volatile uint32_t irc_ctl;
    volatile uint32_t irc_stat;
    volatile uint32_t irc_dat;
    volatile uint32_t irc_sct;
    volatile uint32_t irc_tc;
    volatile uint32_t irc_db;
    volatile uint32_t irc_dbg;
};

struct acts_irkey_data {
    input_notify_t notify;
    struct k_timer timer;
    struct k_timer usercode_timer;
    int last_key_code;
};

struct irkey_map {
    u16_t key_code;
    u16_t key_val;
};

struct acts_irkey_config {
    struct ir_acts_controller *base;
    int ir_mode;
    int user_code;
    void (*irq_config_func)(struct device *dev);

    int key_cnt;
    const struct irkey_map *key_maps;
    const struct pinctrl_dev_config *pincfg; /*config mfp*/
};

/* key_data -> key_code */
static u16_t irkey_acts_get_keycode(const struct acts_irkey_config *cfg, int key_data)
{
    const struct irkey_map *map = cfg->key_maps;
    int i;
    for (i = 0; i < cfg->key_cnt; i++) {
        if ((key_data & 0xff) == map->key_val) {
            return map->key_code;
        }

        map++;
    }

    return KEY_RESERVED;
}

static void irkey_acts_report_key(struct acts_irkey_data *irkey, int key_code, int value)
{
    struct input_value val;

    if (irkey->notify) {
        val.ir.protocol.mode = BOARD_IRKEY_PROTOCOL;
        val.ir.protocol.data = key_code;
        val.ir.data.onoff = value;

        LOG_INF("report key_code %d value %d", key_code, value);
        irkey->notify(NULL, &val);
    }
}

static void irkey_acts_isr(struct device *dev)
{
    const struct acts_irkey_config *cfg = dev->config;
    struct acts_irkey_data *irkey = dev->data;
    struct ir_acts_controller *irc = cfg->base;
    int key_data, key_code = 0;
    uint32_t tmp, rpc = 0;

    /* not irc irq */
    tmp = (irc->rx_stat >> IIP) & 0x1;
    if (tmp != 0x01) {
        LOG_ERR("Illegal interrupt");
        irc->rx_stat = tmp;
        return;
    }

    /* receive ok */
    tmp = (irc->rx_stat >> IREP) & 0x1;
    if (tmp != 0x0) {
        LOG_ERR("receive error");
        irc->rx_stat = tmp;
        return;
    }

    /* if leader code match */
    tmp = (irc->rx_stat >> LDCM) & 0x1;
    if (tmp != 0x0) {
        LOG_ERR("leader code not match");
        irc->rx_stat = tmp;
        return;
    }

    /* if user code match */
    tmp = (irc->rx_stat >> CCMP) & 0x1;
    if (tmp != 0x0) {
        LOG_ERR("user code not match\r\n");
        irc->rx_stat = tmp;
        return;
    } else {
        key_data = irc->rx_kdc & 0xffff;
        LOG_INF("user code:0x%04x, keycode:0x%04x", irc->rx_icc0, key_data);
        key_code = irkey_acts_get_keycode(cfg, key_data);
    }

    if (key_code == KEY_RESERVED) {
        LOG_ERR("key map fail, check your key-map table");
        /* clear irq */
        tmp = irc->rx_stat;
        irc->rx_stat = tmp;
        return;
    }

    /* previous key is released? */
    if (irkey->last_key_code != KEY_RESERVED && irkey->last_key_code != key_code) {
        irkey_acts_report_key(irkey, irkey->last_key_code, 0);
    }

    irkey_acts_report_key(irkey, key_code, 1);

    irkey->last_key_code = key_code;

    /* poll key is released */
    k_timer_start(&irkey->timer, K_MSEC(IRKEY_POLL_RELEASE_MS), K_MSEC(0));

    /* receive repeat code */
    tmp = (irc->rx_stat >> RCD) & 0x1;
    if (tmp != 0x0) {
        rpc++;
    }

    /* clear irq */
    tmp = irc->rx_stat;
    irc->rx_stat = tmp;

    if (rpc >= 1) {
        LOG_DBG("rpc:%d", rpc);
        rpc = 0;
    }
}

static void irkey_acts_poll_release(struct k_timer *timer)
{
    struct device *dev = k_timer_user_data_get(timer);
    struct acts_irkey_data *irkey = dev->data;

    /* previous key is released? */
    if (irkey->last_key_code != KEY_RESERVED) {
        irkey_acts_report_key(irkey, irkey->last_key_code, 0);
    }

    irkey->last_key_code = KEY_RESERVED;
}

#ifdef CONFIG_INPUT_DEV_ACTS_IRKEY_POLL_USERCODE
static void irkey_acts_poll_usercode(struct k_timer *timer)
{
    struct device *dev = k_timer_user_data_get(timer);
    const struct acts_irkey_config *cfg = dev->config->config_info;
    struct ir_acts_controller *irc = cfg->base;
    u32_t incorrect_irc_cc;

    if (irc->rx_stat & IRC_STA_UCMP) {
        incorrect_irc_cc = (irc->rx_icc0 >> 16);
        LOG_INF("incorrect usercode: 0x%x", incorrect_irc_cc);
#ifdef CONFIG_INPUT_DEV_ACTS_IRKEY_CORRECT_USERCODE
        irc->rx_icc0 = incorrect_irc_cc;
#endif
        irc->rx_stat = IRC_STA_UCMP;
    }
}
#endif

static void irkey_acts_enable(struct device *dev)
{
    const struct acts_irkey_config *cfg = dev->config;
    struct ir_acts_controller *irc = cfg->base;

    irc->rx_ctl |= IRC_CTL_IIE | IRC_CTL_IRCE;
}

static void irkey_acts_disable(struct device *dev)
{
    const struct acts_irkey_config *cfg = dev->config;
    struct acts_irkey_data *irkey = dev->data;
    struct ir_acts_controller *irc = cfg->base;

    irc->rx_ctl &= ~(IRC_CTL_IIE | IRC_CTL_IRCE);
    k_timer_stop(&irkey->timer);
    irkey->last_key_code = KEY_RESERVED;
}

static void irkey_acts_register_notify(struct device *dev, input_notify_t notify)
{
    struct acts_irkey_data *irkey = dev->data;
    irkey->notify = notify;
}

static void irkey_acts_unregister_notify(struct device *dev, input_notify_t notify)
{
    struct acts_irkey_data *irkey = dev->data;
    irkey->notify = NULL;
}

static const struct input_dev_driver_api irkey_acts_driver_api = {
    .enable = irkey_acts_enable,
    .disable = irkey_acts_disable,
    .register_notify = irkey_acts_register_notify,
    .unregister_notify = irkey_acts_unregister_notify,
};

static int irkey_acts_init(struct device *dev)
{
    const struct acts_irkey_config *cfg = dev->config;
    struct acts_irkey_data *irkey = dev->data;
    struct ir_acts_controller *irc = cfg->base;

    /* enable ir controller clock */
    acts_clock_peripheral_enable(CLOCK_ID_IRC);

    /* reset ir controller */
    acts_reset_peripheral(RESET_ID_IRC);

    /* clear old pendings */
    irc->rx_stat |= 0x0;

    /* init user code */
    irc->rx_icc0 = cfg->user_code;

    irc->rx_ctl = IRC_CTL_IRCE | IRC_CTL_IIE | cfg->ir_mode;
    irc->irc_db = IRC_DBEN | IRC_DBC;

    int ret = pinctrl_apply_state(cfg->pincfg, PINCTRL_STATE_DEFAULT);
    if (ret < 0) {
        LOG_ERR("pinctrl_apply_state() => %d", ret);
        return ret;
    }

    k_timer_init(&irkey->timer, irkey_acts_poll_release, NULL);
    k_timer_user_data_set(&irkey->timer, dev);

#ifdef CONFIG_INPUT_DEV_ACTS_IRKEY_POLL_USERCODE
    k_timer_init(&irkey->usercode_timer, irkey_acts_poll_usercode, NULL);
    k_timer_user_data_set(&irkey->usercode_timer, dev);
    k_timer_start(&irkey->usercode_timer, IRKEY_POLL_USERCODE_MS, IRKEY_POLL_USERCODE_MS);
#endif

    irkey->last_key_code = KEY_RESERVED;
    cfg->irq_config_func(dev);
#if 0
	LOG_DBG("GPIO48_CTL: 0x%04x",	*((volatile unsigned int *)(GPIO48_CTL)));
	LOG_DBG("AVDDLDO_CTL: 0x%04x",	*((volatile unsigned int *)(AVDDLDO_CTL)));
	LOG_DBG("COREPLL_CTL: 0x%04x",	*((volatile unsigned int *)(COREPLL_CTL)));
	LOG_DBG("CMU_SYSCLK: 0x%04x",	*((volatile unsigned int *)(CMU_SYSCLK)));
	LOG_DBG("CMU_IRCLK: 0x%04x", 	*((volatile unsigned int *)(CMU_IRCLK)));
	LOG_DBG("CMU_DEVCLKEN1: 0x%04x", *((volatile unsigned int *)(CMU_DEVCLKEN1)));
	LOG_DBG("MRCR1: 0x%04xn", 		*((volatile unsigned int *)(MRCR1)));
#endif

    LOG_INF("IRC_RX_CTL: 0x%04x", irc->rx_ctl);
    LOG_INF("IRC_RX_STAT: 0x%04x", irc->rx_stat);
    LOG_INF("IRC_RX_ICC0: 0x%04x", irc->rx_icc0);
    LOG_INF("IRC_DB: 0x%04x", irc->irc_db);

    return 0;
}

static const struct irkey_map irkey_acts_keymaps[] = {BOARD_IRKEY_KEY_MAPPINGS};

static void irkey_acts_irq_config(struct device *dev)
{
    IRQ_CONNECT(IRQ_ID_IRC, DT_IRQ(IRKEYNODE, priority), irkey_acts_isr, DEVICE_DT_GET(IRKEYNODE),
                0);
    irq_enable(IRQ_ID_IRC);
}

#if DT_NODE_HAS_STATUS(IRKEYNODE, okay)
PINCTRL_DT_DEFINE(IRKEYNODE);
static const struct acts_irkey_config irkey_acts_cdata = {
    .base = (struct ir_acts_controller *)DT_REG_ADDR(IRKEYNODE),
    .ir_mode = BOARD_IRKEY_PROTOCOL,
    .user_code = BOARD_IRKEY_USER_CODE,
    .irq_config_func = irkey_acts_irq_config,
    .key_cnt = ARRAY_SIZE(irkey_acts_keymaps),
    .key_maps = &irkey_acts_keymaps[0],
    .pincfg = PINCTRL_DT_DEV_CONFIG_GET(IRKEYNODE)};
static struct acts_irkey_data irkey_acts_ddata = {0};
DEVICE_DT_DEFINE(IRKEYNODE, &irkey_acts_init, NULL, &irkey_acts_ddata, &irkey_acts_cdata,
                 POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE, &irkey_acts_driver_api);
#endif
