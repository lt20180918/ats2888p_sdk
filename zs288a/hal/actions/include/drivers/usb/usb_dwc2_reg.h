#ifndef __USB_DWC2_REG__
#define __USB_DWC2_REG__

#define  USB_DWC2_IRQ       DT_IRQN(DT_NODELABEL(usb))
#define  RMU_BASE           DT_REG_ADDR(DT_NODELABEL(rmu))
#define  MRCR0              (RMU_BASE+0x0000)

#define  USBPHY_BASE        0x4008d000
#define  USBCTL             (USBPHY_BASE+0x0000)

#endif
