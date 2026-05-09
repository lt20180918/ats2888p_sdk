#include <types.h>
#include <soc.h>
#include "usbh_core.h"
#include <drivers/usb/usb_dwc2_reg.h>
#include <drivers/usb/usb_hotplug.h>

typedef volatile unsigned int *REG32;

static void dwc2_udc_power_on(void)
{
    uint32_t reg_val;

    /* VCC SET TO 3.3V */
    *((REG32)(VOUT_CTL0)) =
        ((*((REG32)(VOUT_CTL0)) & (~VOUT_CTL0_VCC_SET_MASK)) | (0x2 << VOUT_CTL0_VCC_SET_SHIFT));
    k_busy_wait(100);

    /* enable USBVDD_EN bit */
    reg_val = sys_read32(VOUT_CTL0);
    reg_val |= (1 << usb_get_config_value(0, USB_DEVICE, DWC2_VDD_EN));
    sys_write32(reg_val, VOUT_CTL0);
    k_busy_wait(30);

    /* disable USBVDD pull down resistor */
    reg_val = sys_read32(VOUT_CTL0);
    reg_val &= ~(1 << usb_get_config_value(0, USB_DEVICE, DWC2_VDD_PD));
    sys_write32(reg_val, VOUT_CTL0);
    k_busy_wait(10);
}

static void dwc2_udc_power_off(void)
{
    uint32_t reg_val;

    /* disable USBVDD_EN bit */
    reg_val = sys_read32(VOUT_CTL0);
    reg_val &= ~(1 << usb_get_config_value(0, USB_DEVICE, DWC2_VDD_EN));
    sys_write32(reg_val, VOUT_CTL0);
    k_busy_wait(10);

    /* set USBVDD pull down to default value */
    reg_val = sys_read32(VOUT_CTL0);
    reg_val |= (1 << usb_get_config_value(0, USB_DEVICE, DWC2_VDD_PD));
    sys_write32(reg_val, VOUT_CTL0);
    k_busy_wait(10);

    /* VCC SET TO 3.1V(default value) */
    *((REG32)(VOUT_CTL0)) =
        ((*((REG32)(VOUT_CTL0)) & (~VOUT_CTL0_VCC_SET_MASK)) | (0x1 << VOUT_CTL0_VCC_SET_SHIFT));
    k_busy_wait(100);
}

static void dwc2_udc_clock_enable(bool is_on)
{
    uint32_t reg_val;
    reg_val = sys_read32(CMU_DEVCLKEN0);
    if (is_on) {
        reg_val |= ((1 << usb_get_config_value(0, USB_DEVICE, DWC2_PHY_CLOCK_ID)) |
                    (1 << usb_get_config_value(0, USB_DEVICE, DWC2_DWC_HCLOCK_ID)) |
                    (1 << usb_get_config_value(0, USB_DEVICE, DWC2_PMU_HCLOCK_ID)));
    } else {
        reg_val &= (~(((1 << usb_get_config_value(0, USB_DEVICE, DWC2_PHY_CLOCK_ID)) |
                       (1 << usb_get_config_value(0, USB_DEVICE, DWC2_DWC_HCLOCK_ID)) |
                       (1 << usb_get_config_value(0, USB_DEVICE, DWC2_PMU_HCLOCK_ID)))));
    }
    sys_write32(reg_val, CMU_DEVCLKEN0);
}

static void dwc2_udc_reset(void)
{
#ifndef CONFIG_SOC_TESTCHIP
    *((REG32)(MRCR0)) &= ~(1 << usb_get_config_value(0, USB_DEVICE, DWC2_DPHY_RESET_ID));
    k_busy_wait(10);
    *((REG32)(MRCR0)) |=
        (1 << usb_get_config_value(0, USB_DEVICE, DWC2_DPHY_RESET_ID)); // USBDPHY_RESET
    k_busy_wait(10);
#endif

    *((REG32)(MRCR0)) &= ~(7 << 13);
    k_busy_wait(10);
    *((REG32)(MRCR0)) |=
        (1 << usb_get_config_value(0, USB_DEVICE, DWC2_PHY_RESET_ID)); // release reset PHY
    k_busy_wait(2000);
    *((REG32)(MRCR0)) |= (1 << usb_get_config_value(
                              0, USB_DEVICE, DWC2_DWC_RESET1_ID)); // release reset ponreset of dwc
    k_busy_wait(10);
    *((REG32)(MRCR0)) |= (1 << usb_get_config_value(
                              0, USB_DEVICE, DWC2_DWC_RESET0_ID)); // release reset Hreset of dwc
    k_busy_wait(20);
}

uint32_t SystemCoreClock = 192000000U;

#if (!USB_HOST_DTS_SELECT_HOTPLUG)
extern void USBD_IRQHandler(uint8_t busid);
#else
extern void usb_mode_set(uint8_t mode);
extern void usb_hotplug_irq_conntect(uint8_t busid);
#endif
void usb_dc_low_level_init(uint8_t busid)
{
    struct device * usb_dwc2_dev = usb_get_dev(busid, USB_DEVICE);
    const struct usb_config *config = usb_dwc2_dev->config;

    /* Clock enable and Hardware reset. */
    dwc2_udc_power_on();
    dwc2_udc_clock_enable(1);
    dwc2_udc_reset();

    USB_LOG_INFO("enable USB pwr & clk & phy.\n");

#if (!USB_HOST_DTS_SELECT_HOTPLUG)
    IRQ_CONNECT(USB_DWC2_IRQ, 0, USBD_IRQHandler, 0, 0);
#else
    usb_mode_set(USB_OTG_DEVICE);
    usb_hotplug_irq_conntect(busid);
#endif
    config->irq_enable_func();
}

void usb_dc_low_level_deinit(uint8_t busid)
{
    (void)busid;
    dwc2_udc_power_off();
}

void usbd_dwc2_delay_ms(uint8_t ms)
{
    usb_osal_msleep(ms);
}
