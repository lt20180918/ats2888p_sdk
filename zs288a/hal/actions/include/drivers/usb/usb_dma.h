#ifndef __USB_DMA__
#define __USB_DMA__

/************************************ DMA ************************************/
#define DMA_SINGLE_MODE     0x00
#define DMA_BURST8_MODE     0x01

/* IN Endpoint DMA */
#define IN1_DMACTL			0x430

#define IN1_DMALEN1L		0x434
#define IN1_DMALEN1M		0x435
#define IN1_DMALEN1H		0x436
#define IN1_DMALEN2L		0x438
#define IN1_DMALEN2M		0x439
#define IN1_DMALEN2H		0x43A

#define IN1_DMAREMAIN1L		0x43C
#define IN1_DMAREMAIN1M		0x43D
#define IN1_DMAREMAIN1H		0x43E
#define IN1_DMAREMAIN2L		0x440
#define IN1_DMAREMAIN2M		0x441
#define IN1_DMAREMAIN2H		0x442

#define HCOUT1_DMACTL		0x430

#define HCOUT1_DMALEN1L		0x434
#define HCOUT1_DMALEN1M		0x435
#define HCOUT1_DMALEN1H		0x436
#define HCOUT1_DMALEN2L		0x438
#define HCOUT1_DMALEN2M		0x439
#define HCOUT1_DMALEN2H		0x43A

#define HCOUT1_DMAREMAIN1L	0x43C
#define HCOUT1_DMAREMAIN1M	0x43D
#define HCOUT1_DMAREMAIN1H	0x43E
#define HCOUT1_DMAREMAIN2L	0x440
#define HCOUT1_DMAREMAIN2M	0x441
#define HCOUT1_DMAREMAIN2H	0x442

/* OUT Endpoint DMA */
#define OUT2_DMACTL			0x444

#define OUT2_DMALENL		0x448
#define OUT2_DMALENM		0x449
#define OUT2_DMALENH		0x44A

#define OUT2_DMAREMAINL		0x44C
#define OUT2_DMAREMAINM		0x44D
#define OUT2_DMAREMAINH		0x44E

#define HCIN2_DMACTL		0x444

#define HCIN2_DMALENL		0x448
#define HCIN2_DMALENM		0x449
#define HCIN2_DMALENH		0x44A

#define HCIN2_DMAREMAINL	0x44C
#define HCIN2_DMAREMAINM	0x44D
#define HCIN2_DMAREMAINH	0x44E

/* 0: normal; 1: reset */
#define DMACTL_FIFORST	7
/* 0: burst8; 1: single */
#define DMACTL_MODE	4
/* 0: disabled; 1: enabled */
#define DMACTL_AUTOLOAD	3
/* 0: disabled; 1: enabled */
#define DMACTL_START	0

#define	DMA_ID_USB0			30
#define	DMA_ID_USB1			31
#define DMA_IRQ_TC			(0) /* DMA completion flag */
#define DMA_IRQ_HF			(1) /* DMA half-full flag */

#define USB_AOTG_DMA_BURST8_LEN		32
#define USB_AOTG_DMA_MAX_SIZE		(127 * 1024)
#define USB_AOTG_DMA_MAX_LEN		(64 * 1024)

#define USB_AOTG_DMA_SINGLE_MAX_LEN (127 * 64)

#ifdef CONFIG_PDMA_ACTS
#define DMANODE	DT_NODELABEL(pdma0)
#else
#define DMANODE	DT_NODELABEL(vdma0)
#endif

//#define CONFIG_USB_AOTG_HC_DMA 1
//#define CONFIG_USB_AOTG_DC_DMA 1

#endif /* __USB_DMA__*/
