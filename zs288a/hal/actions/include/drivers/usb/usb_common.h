#ifndef __USB_COMMON_DEF_H__
#define __USB_COMMON_DEF_H__

/* AOTG EP reset type */
enum usb_aotg_ep_reset_type
{
  USB_AOTG_EP_FIFO_RESET = 0,
  USB_AOTG_EP_TOGGLE_RESET,
  USB_AOTG_EP_RESET
};

/* AOTG FIFO type */
enum usb_aotg_fifo_type {
  USB_AOTG_FIFO_SINGLE = 0,   /* default */
  USB_AOTG_FIFO_DOUBLE,
  USB_AOTG_FIFO_TRIPLE,
  USB_AOTG_FIFO_QUAD
};

/* Vbus */
enum {
  USB_VBUS_LOW = 0,
  USB_VBUS_HIGH,
  USB_VBUS_INVALID,
};

/* USB IN EP index */
enum usb_aotg_in_ep_idx {
  USB_AOTG_IN_EP_0 = 0,
  USB_AOTG_IN_EP_1,
  USB_AOTG_IN_EP_2,
  USB_AOTG_IN_EP_3,
  USB_AOTG_IN_EP_4,
  USB_AOTG_IN_EP_5,
  USB_AOTG_IN_EP_6,
  USB_AOTG_IN_EP_NUM
};

/* USB OUT EP index */
enum usb_aotg_out_ep_idx {
  USB_AOTG_OUT_EP_0 = 0,
  USB_AOTG_OUT_EP_1,
  USB_AOTG_OUT_EP_2,
  USB_AOTG_OUT_EP_3,
  USB_AOTG_OUT_EP_4,
  USB_AOTG_OUT_EP_5,
  USB_AOTG_OUT_EP_6,
  USB_AOTG_OUT_EP_NUM
};

#define	IO_OR_U32(reg,val)	*(volatile uint32_t*)(reg)	|= (val)
#define	IO_AND_U32(reg,val)	*(volatile uint32_t*)(reg)	&= (val)

#define	IO_OR(reg,val)	IO_OR_U32(reg,val)
#define	IO_AND(reg,val)	IO_AND_U32(reg,val)

static inline uint8_t usb_read8(uint32_t base, uint32_t offset)
{
	return *(volatile uint8_t *)(base + offset);
}

static inline void usb_write8(uint32_t base, uint32_t offset, uint8_t val)
{
	*(volatile uint8_t *)(base + offset) = val;
}

static inline uint16_t usb_read16(uint32_t base, uint32_t offset)
{
	return *(volatile uint16_t *)(base + offset);
}

static inline void usb_write16(uint32_t base, uint32_t offset, uint16_t val)
{
	*(volatile uint16_t *)(base + offset) = val;
}

static inline uint32_t usb_read32(uint32_t base, uint32_t offset)
{
	return sys_read32(base + offset);
}

static inline void usb_write32(uint32_t base, uint32_t offset, uint32_t val)
{
	sys_write32(val, (base + offset));
}

static inline void usb_set_bit8(uint32_t base, uint32_t offset, uint8_t val)
{
	uint8_t tmp = *(volatile uint8_t *)(base + offset);

	*(volatile uint8_t *)(base + offset) = tmp | (1 << val);
}

static inline void usb_clear_bit8(uint32_t base, uint32_t offset, uint8_t val)
{
	uint8_t tmp = *(volatile uint8_t *)(base + offset);

	*(volatile uint8_t *)(base + offset) = tmp & ~(1 << val);
}

static inline void usb_set_bit32(uint32_t addr, uint32_t val)
{
	sys_set_bit(addr, val);
}

static inline void usb_clear_bit32(uint32_t addr, uint32_t val)
{
	sys_clear_bit(addr, val);
}

#endif /* __USB_COMMON_DEF_H__ */
