/* usb_dc.h - USB device controller driver interface */

/*
 * Copyright (c) 2016 Intel Corporation.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief USB device controller APIs
 *
 * This file contains the USB device controller APIs. All device controller
 * drivers should implement the APIs described in this file.
 */

#ifndef __USB_AOTG_DC_H__
#define __USB_AOTG_DC_H__
#include <soc_regs.h>
#include <soc_irq.h>
#include <soc_clock.h>
#include <soc_reset.h>
#include "usb_common.h"
#include "usbd_core.h"
#include "drivers/clock_control.h"

typedef enum {
	USB_EP0_STATE_SETUP = 0x0,		/**< SETUP DATA */
	USB_EP0_STATE_IN_DATA = 0x1,	/**< IN DATA */
	USB_EP0_STATE_OUT_DATA = 0x3,	/**< OUT DATA */
	USB_EP0_STATE_IN_STATUS = 0x4,	/**< IN status */
	USB_EP0_STATE_OUT_STATUS = 0x5, /**< OUT status */
	USB_EP0_STATE_IN_ZLP = 0x6, 	/**< OUT status */
	USB_EP0_STATE_STALL = 0x7,		/**< STALL status */
} ep0_state_t;

/* Endpoint state */
struct usb_dc_ep_state {
	uint16_t ep_mps;	/* Endpoint max packet size */
	uint8_t ep_type;	/* Endpoint type */
	uint8_t ep_stalled; /* Endpoint stall flag */
	uint8_t ep_enable;	/* Endpoint enable */
	uint8_t *xfer_buf;
	uint32_t xfer_len;
	uint32_t actual_xfer_len;
};

/*********************************** Common **********************************/
/* FIFO Clock */
#define USBD_MEM_CLK_SRC	CMU_MEMCLKSRC1
#define USBD_MEM_CLK_EN		CMU_MEMCLKEN1

/* USB AOTG IRQ line */
#define USBD_AOTG_IRQ	DT_IRQN(DT_NODELABEL(usb))

/*********************************** Global **********************************/
/* Debug */
#define DC_USBDEBUG	0x427
#define DC_USBDEBUG_EN	4
#define DC_USBDEBUG_MODE_MASK	0x1F

/* Back door register */
#define DC_BKDOOR	0x40D
#define DC_HS_DISABLE	7

/* Line Status */
#define DC_LINESTATUS	0x422
#define DC_LINE_DM	4
#define DC_LINE_DP	3
#define DC_LINESTATE_MASK	(0x3 << 3)
#define DC_LINESTATE_DM	(1 << DC_LINE_DM)
#define DC_LINESTATE_DP	(1 << DC_LINE_DP)
#define DC_OTGRESET	0

/* DPDM */
#define DC_DPDMCTRL	0x421
/* plug-in (connect/disconnect) */
#define DC_PLUGIN	6
/* Line status detect enable (default: enable) */
#define DC_LSDETEN	4
/* 500K pull-up enable */
#define DC_DM_PULL_UP	3
#define DC_DP_PULL_UP	2
/* 15K pull-down disable */
#define DC_DM_PULL_DOWN	1
#define DC_DP_PULL_DOWN	0
#define DC_DPDM_DEVICE	(0x1F)
#define DC_DPDM_HOST	(0x10)

/** Idpin & Vbus */
#define DC_IDVBUSCTRL	0x420
#define DC_SOFT_IDPIN	3
#define DC_SOFT_IDEN	2
#define DC_IDVBUS_DEVICE	(0x0C)
#define DC_IDVBUS_HOST	(0x04)

/** USB Control and Status */
#define DC_USBCS	0x1A3
/* Soft disconnect */
#define DC_USBCS_DISCONN	6
/* Remote wakeup */
#define DC_USBCS_WAKEUP	5
#define DC_USBCS_SPEED	1
#define DC_USBCS_LS	0

/** Device Address */
#define DC_FNADDR	0x1A6

/** USB OTG FSM State */
#define DC_USBSTATE	0x1BD
/* Alias */
#define DC_OTGSTATE	DC_USBSTATE
#define DC_OTG_A_IDLE	0x0
#define DC_OTG_A_WAIT_BCON	0x2
#define DC_OTG_A_HOST	0x3
#define DC_OTG_A_SUSPEND	0x4
#define DC_OTG_B_IDLE	0x8
#define DC_OTG_B_PERIPHERAL	0x9

/** USB OTG FSM Control */
#define DC_USBCTRL	0x1BE
/* Alias */
#define DC_OTGCTRL	DC_USBCTRL
#define DC_OTGCTRL_FORCE	7
#define DC_OTGCTRL_BUSREQ	0

/** USB Status */
#define DC_USBSTATUS	0x1BF
/* 0: mini-A; 1: mini-B */
#define DC_USBSTATUS_ID	6
#define DC_USBSTATUS_CONN	1

/************************************ RMU ************************************/
#define	DC_RMU_BASE	DT_REG_ADDR(DT_NODELABEL(rmu))
#define	DC_MRCR0	(DC_RMU_BASE+0x0000)

/************************************ IRQ ************************************/
/** USB Core */
#define DC_USBIEN	0x198
#define DC_USBIEN_NTR	6
#define DC_USBIEN_HS	5
#define DC_USBIEN_RESET	4
#define DC_USBIEN_SUSPEND	3
#define DC_USBIEN_TOKEN	2
#define DC_USBIEN_SOF	1
#define DC_USBIEN_SETUP	0

#define DC_USBIRQ	0x18C
#define DC_USBIRQ_NTR	6
/* High-speed */
#define DC_USBIRQ_HS	5
/* USB Bus Reset */
#define DC_USBIRQ_RESET	4
/* Suspend Signal */
#define DC_USBIRQ_SUSPEND	3
/* SETUP Token */
#define DC_USBIRQ_TOKEN	2
/* SOF Packet */
#define DC_USBIRQ_SOF	1
/* SETUP Data */
#define DC_USBIRQ_SETUP	0

/** OTGIEN */
#define DC_OTGIEN	0x1C0
#define DC_OTGIEN_PERIPHERAL	4
#define DC_OTGIEN_LOCSOF	2
#define DC_OTGIEN_IDLE	0

#define DC_OTGIRQ	0x1BC
#define DC_OTGIRQ_PERIPHERAL	4
#define DC_OTGIRQ_LOCSOF	2
#define DC_OTGIRQ_IDLE	0

/** Specific OTG FSM IRQ */
#define DC_OTGSTATE_IEN	0x405
#define DC_OTGSTATE_IRQ	0x404
#define DC_OTGSTATE_B_WAIT_ACON	2
#define DC_OTGSTATE_A_WAIT_BCON	1
#define DC_OTGSTATE_A_SUSPEND	0

/** USB External Interrupt request */
#define DC_USBEIRQ	0x400
/* Alias: same register */
#define DC_USBEIEN	DC_USBEIRQ
/* External */
#define DC_USBEIRQ_EXTERN	7
/* Wakeup */
#define DC_USBEIRQ_WAKEUP	6
/* Resume */
#define DC_USBEIRQ_RESUME	5
/* Connnect/disconnect */
#define DC_USBEIRQ_CONDISC	4
/* External */
#define DC_USBEIEN_EXTERN	3
/* Wakeup */
#define DC_USBEIEN_WAKEUP	2
/* Resume */
#define DC_USBEIEN_RESUME	1
/* Connnect/disconnect */
#define DC_USBEIEN_CONDISC	0
#define DC_USBEIEN_MASK	(0x0f)
#define DC_USBEIRQ_MASK	(0xf0)

#define DC_USBFRMCNTL   0x1A4
#define DC_USBFRMCNTH   0x1A5

/** Interrupt Vector */
#define DC_IVECT	0x1A0
/* Device */
/* Setup Data */
#define DC_UIV_SUDAV	0x00
#define DC_UIV_SOF	0x04
/* Setup Token */
#define DC_UIV_SUTOK	0x08
#define DC_UIV_SUSPEND	0x0c
#define DC_UIV_USBRST	0x10
/* leopard not sppuort high-speed transfer. */
#define DC_UIV_HSPEED	0x14

/* Endpoint */
#define DC_UIV_HCOUT0ERR	0x16
#define DC_UIV_EP0IN	0x18
#define DC_UIV_HCIN0ERR	0x1a
#define DC_UIV_EP0OUT	0x1c
#define DC_UIV_EP0PING	0x20
#define DC_UIV_HCOUT1ERR	0x22
#define DC_UIV_EP1IN	0x24
#define DC_UIV_HCIN1ERR	0x26
#define DC_UIV_EP1OUT	0x28
#define DC_UIV_EP1PING	0x2c
#define DC_UIV_HCOUT2ERR	0x2e
#define DC_UIV_EP2IN	0x30
#define DC_UIV_HCIN2ERR	0x32
#define DC_UIV_EP2OUT	0x34
#define DC_UIV_EP2PING	0x38
#define DC_UIV_HCOUT3ERR	0x3a
#define DC_UIV_EP3IN	0x3c
#define DC_UIV_HCIN3ERR	0x3e
#define DC_UIV_EP3OUT	0x40
#define DC_UIV_EP3PING	0x44
#define DC_UIV_HCOUT4ERR	0x46
#define DC_UIV_EP4IN	0x48
#define DC_UIV_HCIN4ERR	0x4A
#define DC_UIV_EP4OUT	0x4C
#define DC_UIV_EP4PING	0x50
#define DC_UIV_HCOUT5ERR	0x52
#define DC_UIV_EP5IN	0x54
#define DC_UIV_HCIN5ERR	0x56
#define DC_UIV_EP5OUT	0x58
#define DC_UIV_EP5PING	0x5C
#define DC_UIV_HCOUT6ERR	0x5E
#define DC_UIV_EP6IN	0x60
#define DC_UIV_HCIN6ERR	0x62
#define DC_UIV_EP6OUT	0x64
#define DC_UIV_EP6PING	0x68

/* IN Token */
#define DC_UIV_INTOKEN	0xe0
/* OUT Token */
#define DC_UIV_OUTTOKEN	0xe4
#define DC_UIV_OTGIRQ	0xd8

/* Controller */
#define DC_UIV_RESUME	0xe6
#define DC_UIV_CONDISC	0xe8
/* OTG */
#define DC_UIV_OTGSTATE	0xea
/* EP OUT Short Packet */
#define DC_UIV_EPOUTSHTPKT	0xec
#define DC_UIV_HCINEND	0xee
#define DC_UIV_HCOUTEMPTY	0xf0
#define DC_UIV_NTR	0xf2

#define DC_UIV_EPIN_VEC2ADDR(vector)	((vector - DC_UIV_EP0IN) / 12)
#define DC_UIV_EPOUT_VEC2ADDR(vector)	((vector - DC_UIV_EP0OUT) / 12)
#define DC_UIV_HCINERR_VEC2ADDR(vector)	((vector - DC_UIV_HCIN0ERR) / 12)
#define DC_UIV_HCOUTERR_VEC2ADDR(vector)	((vector - DC_UIV_HCOUT0ERR) / 12)

/** Endpoint Interrupt request */

/* OUT IRQ */
#define DC_OUT06IEN	0x196
#define DC_OUTIEN	DC_OUT06IEN
#define DC_OUT06IRQ	0x18A
#define DC_OUTIRQ	DC_OUT06IRQ
#define DC_IRQ_EP0OUT	0
#define DC_IRQ_EP1OUT	1
#define DC_IRQ_EP2OUT	2
#define DC_IRQ_EP3OUT	3
#define DC_IRQ_EPxOUT(ep)	(ep)

/** OUT Endpoints Short Packet Control */
#define DC_OUT_SHTPKT	0x401
#define DC_IRQ_EP6OUT_SHTPKT	6
#define DC_IRQ_EP5OUT_SHTPKT	5
#define DC_IRQ_EP4OUT_SHTPKT	4
#define DC_IRQ_EP3OUT_SHTPKT	3
#define DC_IRQ_EP2OUT_SHTPKT	2
#define DC_IRQ_EP1OUT_SHTPKT	1

/* IN IRQ */
#define DC_IN06IEN	0x194
#define DC_INIEN	DC_IN06IEN
#define DC_IN06IRQ	0x188
#define DC_INIRQ	DC_IN06IRQ
#define DC_IRQ_EP0IN	0
#define DC_IRQ_EP1IN	1
#define DC_IRQ_EP2IN	2
#define DC_IRQ_EP3IN	3
#define DC_IRQ_EP4IN	4
#define DC_IRQ_EPxIN(ep)	(ep)

#define DC_INEMPTY_IRQ	0x402
#define DC_IRQ_IN6EMPTY	6
#define DC_IRQ_IN5EMPTY	5
#define DC_IRQ_IN4EMPTY	4
#define DC_IRQ_IN3EMPTY	3
#define DC_IRQ_IN2EMPTY	2
#define DC_IRQ_IN1EMPTY	1

#define DC_INEMPTY_IEN	0x403
#define DC_IEN_IN6EMPTY	6
#define DC_IEN_IN5EMPTY	5
#define DC_IEN_IN4EMPTY	4
#define DC_IEN_IN3EMPTY	3
#define DC_IEN_IN2EMPTY	2
#define DC_IEN_IN1EMPTY	1

#define DC_IRQ_INxEMPTY(ep)	(ep)
#define DC_IEN_INxEMPTY(ep)	(ep)
#define DC_INEMPTY_IRQ_MASK	(0x1e)
#define DC_INEMPTY_IEN_MASK	(0x1e)
#define DC_INEMPTY_IRQ_SHIFT	1
#define DC_INEMPTY_IEN_SHIFT	1
/* shift to base 0 */
#define DC_INEMPTY_IRQ2ADDR(bit)	(bit + 1)
#define DC_INEMPTY_IEN2ADDR(bit)	(bit + 1)

/** IN Token IRQ */
#define DC_IN06TOKIEN	0x19C
#define DC_IN_TOKIEN	DC_IN06TOKIEN
#define DC_IN06TOKIRQ	0x190
#define DC_IN_TOKIRQ	DC_IN06TOKIRQ
#define DC_EP0IN_TOKEN	0
#define DC_EP1IN_TOKEN	1
#define DC_EP2IN_TOKEN	2
#define DC_EP3IN_TOKEN	3
#define DC_EP4IN_TOKEN	4
#define DC_EPIN_TOKEN_NUM	5
#define DC_EPIN_TOKEN_MASK	0x1F

/** OUT Token IRQ */
#define DC_OUT06TOKIEN	0x19D
#define DC_OUT_TOKIEN	DC_OUT06TOKIEN
#define DC_OUT06TOKIRQ	0x191
#define DC_OUT_TOKIRQ	DC_OUT06TOKIRQ
#define DC_EP0OUT_TOKEN	0
#define DC_EP1OUT_TOKEN	1
#define DC_EP2OUT_TOKEN	2
#define DC_EP3OUT_TOKEN	3
#define DC_EP4OUT_TOKEN	4
#define DC_EPOUT_TOKEN_NUM	5
#define DC_EPOUT_TOKEN_MASK	0x1F


/************************************ FIFO ***********************************/
/*
 * AOTG USB Controller FIFO layout (add by order...)
 * Luckily, we don't need to take care of ep0 FIFO.
 *
 * URAM0 FIFO (only for ep1-in dma): 2KB [0x0, 0x800)
 * URAM1 FIFO (only for ep2-out dma): 2KB [0x800, 0x1000)
 * URAM2 FIFO (for ep1-out, ep2-in, ep3-in/out, ep4-in/out, ep5-in/out, ep6-in/out cpu): 4KB [0x1000, 0x1FFF)
 * URAM3 FIFO (only for ep0): 128-byte
 */
/* FIFO start address */
#define DC_URAM0_FIFO_START	0x0
#define DC_URAM1_FIFO_START	0x800
#define DC_URAM2_FIFO_START	0x1000
#define DC_NORMAL_FIFO_START	DC_URAM2_FIFO_START
/* Arbitrary single independent FIFO block size */
#define DC_NORMAL_FIFO_BLOCK	256

/*
 * Arbitrary allocaction for NORMAL_FIFO_START, can be config flexible.
 */
#define DC_EP1IN_FIFO_START	DC_URAM0_FIFO_START
#define DC_EP2OUT_FIFO_START	DC_URAM1_FIFO_START
#define DC_EP1OUT_FIFO_START	DC_NORMAL_FIFO_START
#define DC_EP2IN_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 4)
#define DC_EP3OUT_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 8)
#define DC_EP3IN_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 9)
#define DC_EP4OUT_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 10)
#define DC_EP4IN_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 11)

#define DC_EP5OUT_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 12)
#define DC_EP5IN_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 13)
#define DC_EP6OUT_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 14)
#define DC_EP6IN_FIFO_START	(DC_NORMAL_FIFO_START + DC_NORMAL_FIFO_BLOCK * 15)

/** FIFO Control */
#define DC_FIFOCTRL	0x1A8
/* FIFO Auto */
#define DC_FIFOCTRL_AUTO	5
/* FIFO Direction */
#define DC_FIFOCTRL_IO_IN	4
/* Endpoint address */
#define DC_FIFOCTRL_NUM_MASK	0x0F

/** FIFO Data */
#define DC_FIFO1DAT	0x084
#define DC_FIFO2DAT	0x088
#define DC_FIFO3DAT	0x08C
#define DC_FIFO4DAT	0x090
#define DC_FIFO5DAT	0x094
#define DC_FIFO6DAT	0x098
#define DC_FIFOxDAT(ep)	(DC_FIFO1DAT + (ep - 1) * 4)

/** FIFO OUT Address */
#define DC_EP1OUT_STADDR	0x304
#define DC_EP2OUT_STADDR	0x308
#define DC_EP3OUT_STADDR	0x30C
#define DC_EP4OUT_STADDR	0x310
#define DC_EP5OUT_STADDR	0x314
#define DC_EP6OUT_STADDR	0x318
#define DC_EPxOUT_STADDR(ep)	(DC_EP1OUT_STADDR + (ep - 1) * 4)

/** FIFO IN Address */
#define DC_EP1IN_STADDR	0x344
#define DC_EP2IN_STADDR	0x348
#define DC_EP3IN_STADDR	0x34C
#define DC_EP4IN_STADDR	0x350
#define DC_EP5IN_STADDR	0x354
#define DC_EP6IN_STADDR	0x358
#define DC_EPxIN_STADDR(ep)	(DC_EP1IN_STADDR + (ep - 1) * 4)

/** Ep0 In Data */
#define DC_EP0INDATA	0x100
#define DC_EP0IN_FIFO	DC_EP0INDATA
/** Ep0 Out Data */
#define DC_EP0OUTDATA	0x140
#define DC_EP0OUT_FIFO	DC_EP0OUTDATA
/** Setup Data */
#define DC_SETUPDAT0	0x180
#define DC_SETUPDAT1	0x181
#define DC_SETUPDAT2	0x182
#define DC_SETUPDAT3	0x183
#define DC_SETUPDAT4	0x184
#define DC_SETUPDAT5	0x185
#define DC_SETUPDAT6	0x186
#define DC_SETUPDAT7	0x187
#define DC_SETUP_FIFO	DC_SETUPDAT0

/** Byte Counter */
#define DC_OUT0BC	0x000
#define DC_IN0BC	0x001

/* Out Endpoint */
#define DC_OUT1BCL	0x008
#define DC_OUT1BCH	0x009
#define DC_OUT1BC	DC_OUT1BCL
#define DC_OUT2BCL	0x010
#define DC_OUT2BCH	0x011
#define DC_OUT2BC	DC_OUT2BCL
#define DC_OUT3BCL	0x018
#define DC_OUT3BCH	0x019
#define DC_OUT3BC	DC_OUT3BCL
#define DC_OUT4BCL	0x020
#define DC_OUT4BCH	0x021
#define DC_OUT4BC	DC_OUT4BCL
#define DC_OUT5BCL	0x028
#define DC_OUT5BCH	0x029
#define DC_OUT5BC	DC_OUT5BCL
#define DC_OUT6BCL	0x030
#define DC_OUT6BCH	0x031
#define DC_OUT6BC	DC_OUT6BCL
#define DC_OUTxBC(ep)	(DC_OUT1BC + (ep - 1) * 8)

/* In Endpoint */
#define DC_IN1BCL	0x00C
#define DC_IN1BCH	0x00D
#define DC_IN1BC	DC_IN1BCL
#define DC_IN2BCL	0x014
#define DC_IN2BCH	0x015
#define DC_IN2BC	DC_IN2BCL
#define DC_IN3BCL	0x01C
#define DC_IN3BCH	0x01D
#define DC_IN3BC	DC_IN3BCL
#define DC_IN4BCL	0x024
#define DC_IN4BCH	0x025
#define DC_IN4BC	DC_IN4BCL
#define DC_IN5BCL	0x02C
#define DC_IN5BCH	0x02D
#define DC_IN5BC	DC_IN5BCL
#define DC_IN6BCL	0x034
#define DC_IN6BCH	0x035
#define DC_IN6BC	DC_IN6BCL
#define DC_INxBC(ep)	(DC_IN1BC + (ep - 1) * 8)
#define DC_INxBCL(ep)	(DC_IN1BCL + (ep - 1) * 8)
#define DC_INxBCH(ep)	(DC_IN1BCH + (ep - 1) * 8)
#define DC_INXBC(ep)   (DC_IN1BC + (ep - 1) * 8)

/************************************ Endp ***********************************/
/** Endpoint 0 Control and Status */
#define DC_EP0CS	0x002
#define DC_EP0CS_SETTOGGLE	6
#define DC_EP0CS_CLRTOGGLE	5
#define DC_EP0CS_HCSET	4
#define DC_EP0CS_OUTBUSY	3
#define DC_EP0CS_INBUSY	2
/* Endpoint 0 NAK */
#define DC_EP0CS_NAK	1
/* Endpoint 0 STALL */
#define DC_EP0CS_STALL	0

/** Endpoint Control and Status */
#define DC_OUT1CS	0x00B
#define DC_OUT2CS	0x013
#define DC_OUT3CS	0x01B
#define DC_OUT4CS	0x023
#define DC_OUT5CS	0x02B
#define DC_OUT6CS	0x033
#define DC_OUTxCS(ep)	(DC_OUT1CS + (ep - 1) * 8)

#define DC_IN1CS	0x00F
#define DC_IN2CS	0x017
#define DC_IN3CS	0x01F
#define DC_IN4CS	0x027
#define DC_IN5CS	0x02F
#define DC_IN6CS	0x037
#define DC_INxCS(ep)	(DC_IN1CS + (ep - 1) * 8)

/* Endpoint Control */
#define DC_OUT1CTRL          0x00A
#define DC_OUT2CTRL          0x012
#define DC_OUT3CTRL          0x01A
#define DC_OUT4CTRL          0x022
#define DC_OUTXCTRL(ep)      (DC_OUT1CTRL + (ep - 1) * 8)

#define DC_IN1CTRL           0x00E
#define DC_IN2CTRL           0x016
#define DC_IN3CTRL           0x01E
#define DC_IN4CTRL           0x026
#define DC_INXCTRL(ep)       (DC_IN1CTRL + (ep - 1) * 8)

/* Endpoint Control and Status */
#define DC_OUT1CS            0x00B
#define DC_OUT2CS            0x013
#define DC_OUT3CS            0x01B
#define DC_OUT4CS            0x023
#define DC_OUTXCS(ep)        (DC_OUT1CS + (ep - 1) * 8)

#define DC_IN1CS             0x00F
#define DC_IN2CS             0x017
#define DC_IN3CS             0x01F
#define DC_IN4CS             0x027
#define DC_INXCS(ep)         (DC_IN1CS + (ep - 1) * 8)

#define DC_EPCS_AUTO	4
#define DC_EPCS_NPAK_MASK	0x0C
#define DC_EPCS_NPAK_00	(0x0 < 2)
#define DC_EPCS_NPAK_01	(0x1 < 2)
#define DC_EPCS_NPAK_10	(0x2 < 2)
#define DC_EPCS_NPAK_11	(0x3 < 2)
#define DC_EPCS_NPAK	2
#define DC_EPCS_BUSY	1
#define DC_EPCS_ERR	0

/** Endpoint Control */
#define DC_OUT1CTRL	0x00A
#define DC_OUT2CTRL	0x012
#define DC_OUT3CTRL	0x01A
#define DC_OUT4CTRL	0x022
#define DC_OUT5CTRL	0x02A
#define DC_OUT6CTRL	0x032
#define DC_OUTxCTRL(ep)	(DC_OUT1CTRL + (ep - 1) * 8)

#define DC_IN1CTRL	0x00E
#define DC_IN2CTRL	0x016
#define DC_IN3CTRL	0x01E
#define DC_IN4CTRL	0x026
#define DC_IN5CTRL	0x02E
#define DC_IN6CTRL	0x036
#define DC_INxCTRL(ep)	(DC_IN1CTRL + (ep - 1) * 8)

#define DC_EPCTRL_VALID	7
#define DC_EPCTRL_STALL	6
#define DC_EPCTRL_TYPE	0x0C
#define DC_EPCTRL_BUF	0x03
/* 3 ISO packets per microframe */
#define DC_EPCTRL_ISOC_3	5
/* 2 ISO packets per microframe */
#define DC_EPCTRL_ISOC_2	4

/** NAK Control for OUT Endpoints */
#define DC_NAKOUTCTRL	0x40C
#define DC_EP6_NAK	6
#define DC_EP5_NAK	5
#define DC_EP4_NAK	4
#define DC_EP3_NAK	3
#define DC_EP2_NAK	2
#define DC_EP1_NAK	1

/** Endpoint Reset */
#define DC_EPRST	0x1A2
/* Endpoint FIFO Reset */
#define DC_EPRST_FIFORST	6
/* Endpoint Toggle Reset */
#define DC_EPRST_TOGRST	5
/* Endpoint Direction */
#define DC_EPRST_IO_IN	4
/* Endpoint address */
#define DC_EPRST_NUM_MASK	0x0F

/** Ep max packet size */
/* Ep0 max packet size: not configure */
#define DC_OUT0MAXPKT	0x1E0
#define DC_EP0MAXPKT	DC_OUT0MAXPKT

/* Ep-out max packet size */
#define DC_OUT1MAXPKTL	0x1E2
#define DC_OUT1MAXPKTH	0x1E3
#define DC_OUT1MAXPKT	DC_OUT1MAXPKTL
#define DC_OUT2MAXPKTL	0x1E4
#define DC_OUT2MAXPKTH	0x1E5
#define DC_OUT2MAXPKT	DC_OUT2MAXPKTL
#define DC_OUT3MAXPKTL	0x1E6
#define DC_OUT3MAXPKTH	0x1E7
#define DC_OUT3MAXPKT	DC_OUT3MAXPKTL
#define DC_OUT4MAXPKTL	0x1E8
#define DC_OUT4MAXPKTH	0x1E9
#define DC_OUT4MAXPKT	DC_OUT4MAXPKTL
#define DC_OUT5MAXPKTL	0x1EA
#define DC_OUT5MAXPKTH	0x1EB
#define DC_OUT5MAXPKT	DC_OUT5MAXPKTL
#define DC_OUT6MAXPKTL	0x1EC
#define DC_OUT6MAXPKTH	0x1ED
#define DC_OUT6MAXPKT	DC_OUT6MAXPKTL
#define DC_OUTxMAXPKT(ep)	(DC_OUT1MAXPKT + (ep - 1) * 2)
#define DC_OUTxMAXPKTL(ep)	(DC_OUT1MAXPKTL + (ep - 1) * 2)
#define DC_OUTxMAXPKTH(ep)	(DC_OUT1MAXPKTH + (ep - 1) * 2)

/* Ep-in max packet size */
#define DC_IN1MAXPKTL	0x3E2
#define DC_IN1MAXPKTH	0x3E3
#define DC_IN1MAXPKT	DC_IN1MAXPKTL
#define DC_IN2MAXPKTL	0x3E4
#define DC_IN2MAXPKTH	0x3E5
#define DC_IN2MAXPKT	DC_IN2MAXPKTL
#define DC_IN3MAXPKTL	0x3E6
#define DC_IN3MAXPKTH	0x3E7
#define DC_IN3MAXPKT	DC_IN3MAXPKTL
#define DC_IN4MAXPKTL	0x3E8
#define DC_IN4MAXPKTH	0x3E9
#define DC_IN4MAXPKT	DC_IN4MAXPKTL
#define DC_IN5MAXPKTL	0x3EA
#define DC_IN5MAXPKTH	0x3EB
#define DC_IN5MAXPKT	DC_IN5MAXPKTL
#define DC_IN6MAXPKTL	0x3EC
#define DC_IN6MAXPKTH	0x3ED
#define DC_IN6MAXPKT	DC_IN6MAXPKTL
#define DC_INxMAXPKT(ep)	(DC_IN1MAXPKT + (ep - 1) * 2)

/************************************ PHY ************************************/

/************************************ HCD(some public reg) ***********************************/
/** Host Endpoint Control */
#define DC_HCEP0CTRL	0x0C0

#define DC_HCOUT0CTRL	DC_HCEP0CTRL
#define DC_HCOUT1CTRL	0x0C4
#define DC_HCOUT2CTRL	0x0C8
#define DC_HCOUT3CTRL	0x0CC
#define DC_HCOUT4CTRL	0x0D0
#define DC_HCOUTxCTRL(ep)	(DC_HCEP0CTRL + ep * 4)

#define DC_HCIN0CTRL	DC_HCEP0CTRL
#define DC_HCIN1CTRL	0x0C6
#define DC_HCIN2CTRL	0x0CA
#define DC_HCIN3CTRL	0x0CE
#define DC_HCIN4CTRL	0x0D2
#define DC_HCINxCTRL(ep)	((ep == 0) ? DC_HCIN0CTRL : (DC_HCIN1CTRL + (ep - 1) * 4))

/********************************* Functions *********************************/
void usbd_aotg_reg_dump(uint8_t busid);

void usbd_aotg_connect(uint8_t busid);
void usbd_aotg_disconnect(uint8_t busid);
int usbd_aotg_fifo_clk_enable(uint8_t busid);
int usbd_aotg_fifo_clk_disable(uint8_t busid);
void usbd_aotg_force_fs(uint8_t busid);

int usb_dc_reset(uint8_t busid);
void usbd_aotg_isr_dispatch(uint8_t busid, uint8_t vector);
int usbd_aotg_hardware_init(uint8_t busid);
int usbd_aotg_hardware_deinit(uint8_t busid);
int usbd_ep_flush(uint8_t busid, const u8_t ep);
int usbd_ep_set_stall(uint8_t busid, const uint8_t ep);
int usbd_ep_clear_stall(uint8_t busid, const uint8_t ep);
int usbd_ep_is_stalled(uint8_t busid, const uint8_t ep, uint8_t *stalled);

#endif /* __USB_AOTG_DC_H__ */

