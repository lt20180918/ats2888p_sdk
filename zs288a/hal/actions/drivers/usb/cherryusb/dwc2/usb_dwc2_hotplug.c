/*
 * Copyright (c) 2024 Actions Corporation.
 * Author:  weiguopai<weiguopai@actions-semi.com>
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Actions USB OTG hoplug detect driver of USB0
 *
 * Actions USB OTG controller driver. The driver implements
 * the low level control routines to deal directly with the hardware.
 */

#include <drivers/usb/usb_hotplug.h>
#include <soc_pmu.h>

#define DT_DRV_COMPAT actions_dwc2_usb

struct usb_operations usb_operation = {
    .dpdm_switch_host = usb_dwc2_dev_dpdm_switch_host,
    .dpdm_switch_device = usb_dwc2_dev_dpdm_switch_device,
    .vbus_on = usb_dwc2_dev_vbus_on,
    .vbus_off = usb_dwc2_dev_vbus_off,
    .uninit = usb_dwc2_dev_uninit,
};

struct usb_info usb_mass = {
    .ops = &usb_operation,
};

usb_controller_reg usb_controller_msg[MAX_USB_CONTROLLERS_INDEX];
uint8_t dev_busid_num;
uint8_t host_busid_num;

uint8_t usb_dwc2_mode = OTG_STAGE_NORMAL;

int usb_dwc2_dev_vbus_on(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->vbus_gpios.port) {
        gpio_pin_set(config->vbus_gpios.port, config->vbus_gpios.pin, !config->vbus_gpios.dt_flags);
    }

    return 0;
}

int usb_dwc2_dev_vbus_off(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->vbus_gpios.port) {
        gpio_pin_set(config->vbus_gpios.port, config->vbus_gpios.pin, config->vbus_gpios.dt_flags);
    }

    return 0;
}

int usb_dwc2_dev_dpdm_switch_host(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->dpdm_gpios.port) {
        gpio_pin_set(config->dpdm_gpios.port, config->dpdm_gpios.pin, !config->dpdm_gpios.dt_flags);
    }

    return 0;
}

int usb_dwc2_dev_dpdm_switch_device(const struct device *dev)
{
    const struct usb_config *config = dev->config;

    if (config->dpdm_gpios.port) {
        gpio_pin_set(config->dpdm_gpios.port, config->dpdm_gpios.pin, config->dpdm_gpios.dt_flags);
    }

    return 0;
}

int usb_dwc2_dev_uninit(const struct device *dev)
{
    return 0;
}

int usbd_hotplug_deinit(uint8_t busid)
{
    return 0;
}

int usbh_hotplug_phy_exit_a_wait_bcon(uint8_t busid)
{
    return 0;
}

int usbd_hotplug_phy_enter_b_idle(uint8_t busid)
{
    return 0;
}

bool usbd_hotplug_phy_attached(uint8_t busid)
{
    return true;
}

int usbh_hotplug_phy_exit_a_host(uint8_t busid)
{
    return 0;
}

int usbd_hotplug_phy_exit_b_idle(uint8_t busid)
{
    return 0;
}

int usbd_hotplug_detect_deinit(uint8_t busid)
{
    usb_dwc2_mode = USB_OTG_DEVICE;
    return 0;
}

bool usbd_hotplug_phy_connected(void)
{
    return true;
}

bool usbd_hotplug_phy_detached(void)
{
    return true;
}

int usbd_hotplug_init(uint8_t busid)
{
    return 0;
}

bool usb_hotplug_handle_status(uint8_t action)
{
    return false;
}

bool usbh_hotplug_phy_attached(uint8_t busid)
{
    return false;
}

bool usbh_hotplug_software_disconnect(uint8_t busid)
{
    return true;
}

bool usbh_hotplug_phy_disconnected(uint8_t busid)
{
    return false;
}

int usbh_hotplug_deinit(uint8_t busid)
{
    return 0;
}

bool usbh_hotplug_phy_connected(uint8_t busid)
{
    return false;
}

int usbh_hotplug_init(uint8_t busid)
{
    return 0;
}

uint8_t usbd_hotplug_get_vbus(void)
{
    vbus_status_t status = VBUS_LOW;
    soc_get_vbus_status(&status);
    if (status == VBUS_HIGH) {
        return USB_VBUS_HIGH;
    }

    return USB_VBUS_LOW;
}

int usbh_hotplug_phy_enter_a_idle(uint8_t busid)
{
    return 0;
}

int usbd_hotplug_phy_reset(uint8_t busid)
{
    return 0;
}

int usbd_hotplug_detect_init(uint8_t busid, const struct usbd_cfg_data *config)
{
    return 0;
}

uintptr_t usb_get_base(uint8_t busid, uint8_t role)
{
    return DT_REG_ADDR(DT_NODELABEL(usb));
}

struct device *usb_get_dev(uint8_t busid, uint8_t role)
{
    if (role >= USB_ROLE_NUM) {
        return NULL;
    }

    uint8_t index = (role == USB_DEVICE) ? USB_DEVICE_INDEX : USB_HOST_INDEX;
    struct device *usb_dwc2_dev =
        (struct device *)usb_controller_msg[index + busid * USB_ROLE_NUM].dev;

    if (!usb_dwc2_dev) {
        USB_LOG_DBG("Cannot find Clock control Device!\n");
        return NULL;
    }

    return usb_dwc2_dev;
}

uint8_t usb_get_config_value(uint8_t busid, uint8_t role, uint8_t content)
{
    if (role >= USB_ROLE_NUM) {
        return ERR_INVALID;
    }

    uint8_t index = (role == USB_DEVICE) ? USB_DEVICE_INDEX : USB_HOST_INDEX;
    struct device *usb_dwc2_dev =
        (struct device *)usb_controller_msg[index + busid * USB_ROLE_NUM].dev;

    if (!usb_dwc2_dev) {
        USB_LOG_DBG("Cannot find Clock control Device!\n");
        return ERR_INVALID;
    }

    const struct usb_config *config = usb_dwc2_dev->config;
    if (!config) {
        USB_LOG_DBG("USB config is NULL!\n");
        return ERR_INVALID;
    }

    switch (content) {
    case DWC2_PHY_CLOCK_ID:
        return config->phy_clock_id;
    case DWC2_DWC_HCLOCK_ID:
        return config->dwc_hclock_id;
    case DWC2_PMU_HCLOCK_ID:
        return config->pmu_hclock_id;
    case DWC2_DPHY_RESET_ID:
        return config->dphy_reset_id;
    case DWC2_PHY_RESET_ID:
        return config->phy_reset_id;
    case DWC2_DWC_RESET1_ID:
        return config->dwc_reset1_id;
    case DWC2_DWC_RESET0_ID:
        return config->dwc_reset0_id;
    case DWC2_VDD_EN:
        return config->vdd_en;
    case DWC2_VDD_PD:
        return config->vdd_pd;
    default:
        USB_LOG_DBG("Invalid content type: %d\n", content);
        return ERR_INVALID;
    }
}

#if USB_HOST_DTS_SELECT_HOTPLUG
void usb_mode_set(uint8_t mode)
{
    usb_dwc2_mode = mode;
}

extern void USBD_IRQHandler(uint8_t busid);
extern void USBH_IRQHandler(uint8_t busid);
void USB_IRQHandler(uint8_t busid)
{
    if (usb_dwc2_mode == USB_OTG_DEVICE) {
#if USB_DWC2_ENABLE_DEVICE
        USBD_IRQHandler(busid);
#endif
    } else if (usb_dwc2_mode == USB_OTG_HOST) {
#if USB_DWC2_ENABLE_HOST
        USBH_IRQHandler(busid);
#endif
    }
}

void usb_hotplug_irq_conntect(uint8_t busid)
{
    IRQ_CONNECT(IRQ_ID_USB, 0, USB_IRQHandler, 0, 0);
}
#endif

__attribute__((used)) static int usb_dwc2_dev_init(const struct device *dev)
{
    const struct usb_config *config = dev->config;
    int ret = 0;

    if (usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev != NULL &&
        config->config_mode == USB_HOST) {
        host_busid_num++;
    } else if (usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev != NULL &&
               config->config_mode == USB_DEVICE) {
        dev_busid_num++;
    } else if ((usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev != NULL &&
                config->config_mode == USB_BOTH) ||
               (usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev != NULL &&
                config->config_mode == USB_BOTH)) {
        dev_busid_num = (host_busid_num > dev_busid_num) ? host_busid_num : dev_busid_num;
        dev_busid_num++;
        host_busid_num = dev_busid_num;
    }

    if (host_busid_num >= ((MAX_USB_CONTROLLERS_INDEX / USB_ROLE_NUM) - 1)) {
        host_busid_num = USB_CONTROLLER_NUM - 1;
        USB_LOG_ERR("The host busid is invalid. The value is greater than the maximum value.");
    } else if (dev_busid_num >= ((MAX_USB_CONTROLLERS_INDEX / USB_ROLE_NUM) - 1)) {
        dev_busid_num = USB_CONTROLLER_NUM - 1;
        USB_LOG_ERR("The device index is invalid. The value is greater than the maximum value.");
    }

    if (config->config_mode == USB_BOTH) {
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev = dev;
        usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev = dev;
    } else if (config->config_mode == USB_DEVICE) {
        usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev = dev;
    } else if (config->config_mode == USB_HOST) {
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev = dev;
    } else {
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev = NULL;
        usb_controller_msg[USB_DEVICE_INDEX + dev_busid_num * USB_ROLE_NUM].dev = NULL;
    }

    /* init vbus (if set) */
    if (config->vbus_gpios.port != NULL &&
        usb_controller_msg[USB_HOST_INDEX + host_busid_num * USB_ROLE_NUM].dev != NULL) {
        if (!gpio_is_ready_dt(&config->vbus_gpios)) {
            USB_LOG_ERR("GPIO port for vbus_gpios pin is not ready");
            return -ENODEV;
        }
        ret = gpio_pin_configure_dt(&config->vbus_gpios, GPIO_OUTPUT);
        if (ret < 0) {
            USB_LOG_ERR("Couldn't configure vbus_gpios pin; (%d)", ret);
            return ret;
        }

        if (!gpio_is_ready_dt(&config->dpdm_gpios)) {
            USB_LOG_ERR("GPIO port for dpdm_gpios pin is not ready");
            return -ENODEV;
        }
        ret = gpio_pin_configure_dt(&config->dpdm_gpios, GPIO_OUTPUT);
        if (ret < 0) {
            USB_LOG_ERR("Couldn't configure dpdm_gpios pin; (%d)", ret);
            return ret;
        }
    }

    return 0;
}

#define DISK_ACCESS_USB_INIT(N)                                                                    \
    static void usb_##N##_irq_disable(void)                                                        \
    {                                                                                              \
        irq_disable(DT_INST_IRQN(N));                                                              \
    }                                                                                              \
    static void usb_##N##_irq_enable(void)                                                         \
    {                                                                                              \
        irq_enable(DT_INST_IRQN(N));                                                               \
    }                                                                                              \
    static const struct usb_config usb_config_##N = {                                              \
        .base = DT_INST_REG_ADDR(N),                                                               \
        .irq_disable_func = usb_##N##_irq_disable,                                                 \
        .irq_enable_func = usb_##N##_irq_enable,                                                   \
        .phy_clock_id = DT_INST_PROP(N, phy_clock_id),                                             \
        .dwc_hclock_id = DT_INST_PROP(N, dwc_hclock_id),                                           \
        .pmu_hclock_id = DT_INST_PROP(N, pmu_hclock_id),                                           \
        .dphy_reset_id = DT_INST_PROP(N, dphy_reset_id),                                           \
        .phy_reset_id = DT_INST_PROP(N, phy_reset_id),                                             \
        .dwc_reset1_id = DT_INST_PROP(N, dwc_reset1_id),                                           \
        .dwc_reset0_id = DT_INST_PROP(N, dwc_reset0_id),                                           \
        .vdd_en = DT_INST_PROP(N, vdd_en),                                                         \
        .vdd_pd = DT_INST_PROP(N, vdd_pd),                                                         \
        .irq_priority = DT_INST_IRQ(N, priority),                                                  \
        .config_mode = DT_INST_PROP(N, config_mode),                                               \
        .hotplug_detect_mode = DT_INST_PROP_OR(N, hotplug_detect_mode, 1),                         \
        .vbus_gpios = GPIO_DT_SPEC_INST_GET_OR(N, usbh_vbus_gpios, {0}),                           \
        .dpdm_gpios = GPIO_DT_SPEC_INST_GET_OR(N, dpdm_switch_gpios, {0}),                         \
    };                                                                                             \
    DEVICE_DT_INST_DEFINE(N, &usb_dwc2_dev_init, NULL, &usb_cur_data, &usb_config_##N,             \
                          POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &usb_operation);

DT_INST_FOREACH_STATUS_OKAY(DISK_ACCESS_USB_INIT)
