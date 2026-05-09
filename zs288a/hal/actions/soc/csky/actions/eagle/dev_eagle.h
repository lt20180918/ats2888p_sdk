/*
 * Copyright (c) 2020 Linaro Limited
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DEV_EAGLE_H_
#define DEV_EAGLE_H_

/*
dma cfg
*/
#define  CONFIG_DMA_0_NAME                  "DMA_0"
#define  CONFIG_DMA_0_PCHAN_NUM              20
#define  CONFIG_DMA_0_VCHAN_NUM              20
#define  CONFIG_DMA_0_VCHAN_PCHAN_NUM        16
#define  CONFIG_DMA_0_VCHAN_PCHAN_START      4


/*
DSP cfg
*/
#define  CONFIG_DSP_NAME                  "DSP"


/*
BTC cfg
*/
#define  CONFIG_BTC_NAME                  "BTC"

/*
 * Audio cfg
 */
#ifndef CONFIG_AUDIO_OUT_ACTS_DEV_NAME
#define CONFIG_AUDIO_OUT_ACTS_DEV_NAME  "audio_out"
#endif
#ifndef CONFIG_AUDIO_IN_ACTS_DEV_NAME
#define CONFIG_AUDIO_IN_ACTS_DEV_NAME   "audio_in"
#endif

/*
 * DSP cfg
 */
#ifndef CONFIG_DSP_ACTS_DEV_NAME
#define CONFIG_DSP_ACTS_DEV_NAME  "dsp_acts"
#endif


/*
PMUADC cfg
*/
#define	PMUADC_ID_BATV		(0)
#define	PMUADC_ID_DC5V		(1)
#define PMUADC_ID_VCC		(2)
#define PMUADC_ID_SENSOR	(3)
#define PMUADC_ID_SVCC		(4)
#define	PMUADC_ID_LRADC1	(5)
#define	PMUADC_ID_LRADC2	(6)
#define	PMUADC_ID_LRADC3	(7)
#define	PMUADC_ID_LRADC4	(8)
#define	PMUADC_ID_LRADC5	(9)
#define	PMUADC_ID_LRADC6	(10)
#define	PMUADC_ID_LRADC7	(11)
#define	PMUADC_ID_LRADC8	(12)
#define	PMUADC_ID_LRADC9	(13)
#define	PMUADC_ID_LRADC10	(14)
#define	PMUADC_ID_LRADC11	(15)
#define	PMUADC_ID_LRADC12	(16)
#define	PMUADC_ID_LRADC13	(17)
#define	PMUADC_ID_LRADC14	(18)
#define	PMUADC_ID_LRADC15	(19)
#define	PMUADC_ID_LRADC_ALL (20)

#endif /* DEV_EAGLE_H_ */
