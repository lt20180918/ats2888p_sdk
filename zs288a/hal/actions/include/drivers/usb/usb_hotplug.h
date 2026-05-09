#ifndef __USB_HOTPLUG__
#define __USB_HOTPLUG__
#include <zephyr/sys/byteorder.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>
#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/irq.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/pinctrl.h>
#include <zephyr/pm/device.h>
#include "usb_common.h"
#include <usbd_core.h>

#define USB_ROLE_NUM 2
#define USB_CONTROLLER_NUM 2
#define MAX_USB_CONTROLLERS_INDEX USB_CONTROLLER_NUM * USB_ROLE_NUM

#define USB_HOST 	0
#define USB_DEVICE	1
#define USB_BOTH	2
#define ERR_INVALID	0xFF

#define DPDM_DETECT	0
#define VBUS_DETECT	1

#define USB0_NODE						DT_NODELABEL(usb)
#define USB0_CONTROLLER_ENABLE			DT_NODE_HAS_STATUS(USB0_NODE, okay)
#define USB0_SELECT_MODE 				DT_PROP(USB0_NODE, config_mode)
#define USB0_SELECT_HOST				(USB0_SELECT_MODE == USB_HOST && USB0_CONTROLLER_ENABLE)
#define USB0_SELECT_DEVICE_OR_BOTH		((USB0_SELECT_MODE == USB_DEVICE || USB0_SELECT_MODE == USB_BOTH) && USB0_CONTROLLER_ENABLE)
#define USB0_SELECT_HOST_OR_BOTH		((USB0_SELECT_MODE == USB_HOST || USB0_SELECT_MODE == USB_BOTH) && USB0_CONTROLLER_ENABLE)

#define HOTPLUG_DETECT_MODE				DT_PROP_OR(USB0_NODE, hotplug_detect_mode, 1)
#if (HOTPLUG_DETECT_MODE == DPDM_DETECT)
#define USB_HOTPLUG_POLLING_CTRL		1
#endif

#define USB1_NODE						DT_NODELABEL(usb1)
#define USB1_CONTROLLER_ENABLE			DT_NODE_HAS_STATUS(USB1_NODE, okay)
#define USB1_SELECT_MODE				DT_PROP(USB1_NODE, config_mode)
#define USB1_SELECT_HOST				(USB1_SELECT_MODE == USB_HOST && USB1_CONTROLLER_ENABLE)
#define USB1_SELECT_DEVICE_OR_BOTH		((USB1_SELECT_MODE == USB_DEVICE || USB1_SELECT_MODE == USB_BOTH) && USB1_CONTROLLER_ENABLE)
#define USB1_SELECT_HOST_OR_BOTH		((USB1_SELECT_MODE == USB_HOST || USB1_SELECT_MODE == USB_BOTH) && USB1_CONTROLLER_ENABLE)

#ifdef CONFIG_CHERRYUSB_DEVICE
#define USB_AOTG_DTS_ENABLE_DEVICE		(USB0_SELECT_DEVICE_OR_BOTH || USB1_SELECT_DEVICE_OR_BOTH)
#define USB_DWC2_ENABLE_DEVICE			USB0_SELECT_DEVICE_OR_BOTH
#else
#define USB_AOTG_DTS_ENABLE_DEVICE 		0
#define USB_DWC2_ENABLE_DEVICE			0
#endif

#ifdef CONFIG_CHERRYUSB_HOST
#define USB_AOTG_DTS_ENABLE_HOST		(USB0_SELECT_HOST_OR_BOTH || USB1_SELECT_HOST_OR_BOTH)
#define USB_DWC2_ENABLE_HOST			USB0_SELECT_HOST_OR_BOTH
#define USB_HOST_DTS_SELECT_HOTPLUG		(USB0_SELECT_HOST_OR_BOTH && USB0_SELECT_DEVICE_OR_BOTH && !USB1_SELECT_HOST)
#else
#define USB_AOTG_DTS_ENABLE_HOST 		0
#define USB_DWC2_ENABLE_HOST			0
#define USB_HOST_DTS_SELECT_HOTPLUG		0
#endif

/*             AOTG               */
#define AOTG_BASE               0       // AOTG controller base address
#define AOTG_CLOCK_ID           1       // AOTG clock enable ID
#define AOTG_RESET_ID           2       // AOTG reset control ID
#define AOTG_DMA_ID             3       // AOTG DMA controller ID
#define AOTG_RAM_CLK_EN         4       // AOTG RAM clock enable control
#define AOTG_RAM_CLK_SRC        5       // AOTG RAM clock source selection

/*             DWC2               */
#define DWC2_PHY_CLOCK_ID       6       // DWC2 PHY clock ID
#define DWC2_DWC_HCLOCK_ID      7       // DWC2 host clock ID
#define DWC2_PMU_HCLOCK_ID      8       // DWC2 PMU host clock ID
#define DWC2_DPHY_RESET_ID      9       // DWC2 DPHY reset control ID
#define DWC2_PHY_RESET_ID       10      // DWC2 PHY reset control ID
#define DWC2_DWC_RESET1_ID      11      // DWC2 module reset control ID 1
#define DWC2_DWC_RESET0_ID      12      // DWC2 module reset control ID 0
#define DWC2_VDD_EN             13      // DWC2 VDD power enable control
#define DWC2_VDD_PD             14      // DWC2 VDD power down control

/*             SHARED             */
#define SHARED_CONFIG_MODE      15      // Shared configuration mode selection
#define SHARED_HOTPLUG_MODE     16      // Shared hotplug detection mode control

/**
 * Callback function signature for the device
 */
typedef void (*usbd_status_callback)(uint8_t busid, enum usbd_event_type event_code, uint8_t *param);

struct usbd_cfg_data {
	/**
	 * USB device description, see
	 * http://www.beyondlogic.org/usbnutshell/usb5.shtml#DeviceDescriptors
	 */
	/** Callback to be notified on USB connection status change */
	usbd_status_callback cb_usb_status;
};

/* Define an enumeration type to represent the types of possible operations */
typedef enum {
	USB_HOTPLUG_STATUS_GET = 0, 	/* Get the current status */
	USB_HOTPLUG_STATUS_SET_PULL,	/* Set the status to monitor pulling out */
	USB_HOTPLUG_STATUS_EXIT 		/* Set the status to exit monitoring */
} usb_hotplug_action;

/* Otg Stage*/
enum {
	OTG_STAGE_NORMAL = 0,
	OTG_STAGE_HOTPLUG_DETECT,
	USB_OTG_DEVICE,
	USB_OTG_HOST,
};

typedef enum {
    USB_HOST_INDEX = 0,
    USB_DEVICE_INDEX,
}usb_array_index;

typedef struct {
	const struct device *dev;
} usb_controller_reg;

/**
 * @brief Usbh info
 */
struct usb_info {
	/** Internally usbh list node */
	sys_dnode_t node;
	/** Usbh name */
	const char *name;
	/** Usbh operations */
	const struct usb_operations *ops;
	/** Device associated to this usbh */
	const struct device *dev;
};

/**
 * @brief Usbh operations
 */
struct usb_operations {
	int (*vbus_on)(const struct device *dev);
	int (*vbus_off)(const struct device *dev);
	int (*dpdm_switch_host)(const struct device *dev);
	int (*dpdm_switch_device)(const struct device *dev);
	int (*pincfg_default)(const struct device *dev);
	int (*pincfg_sleep)(const struct device *dev);
    int (*uninit)(const struct device *dev);
};

struct usb_data {
    char *name;
};

struct usb_config {
/*             AOTG               */
    uintptr_t base;
    uint8_t clock_id;
    uint8_t reset_id;
    uint8_t dma_id;
    uint8_t ram_clk_en;
    uint8_t ram_clk_src;
/*             DWC2               */
    uint8_t phy_clock_id;
    uint8_t dwc_hclock_id;
    uint8_t pmu_hclock_id;
    uint8_t dphy_reset_id;
    uint8_t phy_reset_id;
    uint8_t dwc_reset1_id;
    uint8_t dwc_reset0_id;
    uint8_t vdd_en;
    uint8_t vdd_pd;
/*             SHARED             */
    uint8_t irq_priority;
    uint8_t config_mode;
    uint8_t hotplug_detect_mode;
    void (*irq_disable_func)(void);
    void (*irq_enable_func)(void);
    const struct pinctrl_dev_config *pincfg;
    struct gpio_dt_spec vbus_gpios;
    struct gpio_dt_spec dpdm_gpios;
};

__attribute__((unused)) static struct usb_data usb_cur_data = {
};

extern uint8_t usb_aotg_mode;

/*
 * usb hotplug detect
 */
uint8_t usbd_hotplug_get_vbus(void);
bool usbd_hotplug_phy_detached(void);
void usbd_hotplug_phy_disconnect(uint8_t busid);
int usbd_hotplug_phy_reset(uint8_t busid);
int usbd_hotplug_phy_enter_b_idle(uint8_t busid);
int usbd_hotplug_phy_exit_b_idle(uint8_t busid);
bool usbd_hotplug_phy_connected(void);
bool usbd_hotplug_phy_attached(uint8_t busid);
bool usbd_hotplug_phy_connect_polling(uint8_t busid);
int usbd_hotplug_detect_init(uint8_t busid, const struct usbd_cfg_data *config);
int usbd_hotplug_detect_deinit(uint8_t busid);
int usbd_hotplug_init(uint8_t busid);
int usbd_hotplug_deinit(uint8_t busid);

bool usbh_hotplug_phy_attached(uint8_t busid);
int usbh_hotplug_phy_exit_a_wait_bcon(uint8_t busid);
int usbh_hotplug_phy_exit_a_host(uint8_t busid);
bool usbh_hotplug_phy_connected(uint8_t busid);
bool usbh_hotplug_phy_disconnected(uint8_t busid);
bool usbh_hotplug_disable_irq(uint8_t busid);
bool usbh_hotplug_software_disconnect(uint8_t busid);
int usbh_hotplug_phy_enter_a_idle(uint8_t busid);
int usbh_hotplug_init(uint8_t busid);
int usbh_hotplug_deinit(uint8_t busid);

bool usb_hotplug_handle_status(uint8_t action);

int usb_aotg_dev_vbus_on(const struct device *dev);
int usb_aotg_dev_vbus_off(const struct device *dev);
int usb_aotg_dev_dpdm_switch_host(const struct device *dev);
int usb_aotg_dev_dpdm_switch_device(const struct device *dev);
int usb_aotg_dev_pincfg_default(const struct device *dev);
int usb_aotg_dev_pincfg_sleep(const struct device *dev);
int usb_aotg_dev_uninit(const struct device *dev);

int usb_dwc2_dev_vbus_on(const struct device *dev);
int usb_dwc2_dev_vbus_off(const struct device *dev);
int usb_dwc2_dev_dpdm_switch_host(const struct device *dev);
int usb_dwc2_dev_dpdm_switch_device(const struct device *dev);
int usb_dwc2_dev_uninit(const struct device *dev);

uintptr_t usb_get_base(uint8_t busid, uint8_t role);
uint8_t usb_get_config_value(uint8_t busid, uint8_t role, uint8_t content);
struct device * usb_get_dev(uint8_t busid, uint8_t role);

uint8_t usb_get_dev_busid_num(void);
uint8_t usb_get_host_busid_num(void);

#endif /* __USB_HOTPLUG__*/
