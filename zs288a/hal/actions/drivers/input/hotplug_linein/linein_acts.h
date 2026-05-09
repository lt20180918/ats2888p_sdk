#ifndef LINEIN_ACTS_H
#define LINEIN_ACTS_H

/*****************************************************************************
 * Included header files
 *****************************************************************************/
#include <errno.h>
#include <soc_pmu.h>
#include <soc.h>
#include <zephyr/drivers/pinctrl.h>
#include <drivers/adc.h>
#include <drivers/dev_acts.h>

#include <string.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/irq.h>
#include <zephyr/drivers/gpio.h>
#include <drivers/input/input_dev.h>
#include <zephyr/logging/log.h>



#define PMUADCNODE				DT_NODELABEL(pmuadc)				
#define PROP(prop) 				DT_PROP(LINEINDET_NODE, prop)
#define POLL_INTERVAL_MS 		PROP(poll_interval)
#define FILTER_DEP           	PROP(filter_dep)
//#define KEYMAPSIZE            PROP(keymapsize)
#define DET_STATUS_SWITCH 		PROP(det_switch)
#define LRADC_CHAN 				PROP(lradc_chan)
#define LRADC_NUM 				PROP(lradc_num)

// #define LINEIN_DET_GPIO_POLL
// #define LINEIN_DET_GPIO_IRQ

// #define LINEIN_DET_LRADC_POLL_TIMER
#define LINEIN_DET_LRADC_POLL_WORK

#define LRADC_BUF_SIZE 4 /*in byte*/
#define GPIO_VALUE -1
#define CONFIG_ADCKEY_POLL_TOTAL_MS		(1000)

#define AUX_EAR_DET  	PROP(aux_ear_det)
#define AUX_DET     	PROP(aux_det)
#define EAR_DET         PROP(ear_det)

#define MIC_GUITAR_DET  PROP(mic_guitar_det)
#define MIC_DET         PROP(mic_det)
#define GUITAR_DET      PROP(guitar_det)

typedef enum
{
	AUXIN,
	EARPHONEIN,
	AUXEARIN,
	AUXEAROUT,

	GUITARIN,
	MICIN,
	GUIMICIN,
	GUIMICOUT,
} linein_code_e;

typedef enum
{
	AUX_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_AUX_MASK,
	AUX_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_AUX_MASK,

	EARPHONE_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_EARPHONE_MASK,
	EARPHONE_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_EARPHONE_MASK,

	GUITAR_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_GUITAR_MASK,
	GUITAR_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_GUITAR_MASK,

	MIC_PLUGIN = LINEIN_DET_STATE_IN & LINEIN_DET_MIC_MASK,
	MIC_PLUGOUT = LINEIN_DET_STATE_OUT & LINEIN_DET_MIC_MASK,
} linein_state_e;

struct linein_det_data
{
	const struct device *linein_dev;

/*for lradc detection*/
#ifdef LINEIN_DET_LRADC_POLL_TIMER
	struct k_timer timer;
#else
	struct k_work_delayable timer;
#endif
	const struct device *adc_dev;
	struct adc_sequence sequence[LRADC_NUM];
	uint8_t adc_buf[LRADC_BUF_SIZE * LRADC_NUM];
	int scan_count;
	uint16_t prev_keycode;
	uint16_t prev_stable_keycode;
	uint32_t timestamp;
	uint8_t state; /* if 1 indicates the polling delay worker is runing */

	/*for gpio detection*/

	input_notify_t notify;
	struct gpio_callback gpio_det_irq_cb;
	uint32_t poll_interval_ms;

	linein_state_e aux_state;
	linein_state_e earphone_state;
	linein_state_e guitar_state;
	linein_state_e mic_state;

	input_notify_t aux_notify;
	input_notify_t earphone_notify;
	input_notify_t guitar_notify;
	input_notify_t mic_notify;
};

struct linein_det_config
{
	/*for lradc detection*/
	char *adc_name;

	uint16_t poll_interval_ms;
	uint16_t sample_filter_dep;
	uint32_t poll_total_ms;
	const struct pinctrl_dev_config *pinctrl;

	/*per device config*/
	//uint16_t adc_chan[LRADC_NUM];
	uint32_t *adc_chan;

	uint32_t key_cnt;
	/*multiple device state map*/
	const uint32_t *dev_state_maps;
	/**/
	const uint32_t *adc_value_maps;

	/*for gpio detection*/
	struct gpio_dt_spec guitar_gpio_int;
	struct gpio_dt_spec mic_gpio_int;
	struct gpio_dt_spec aux_gpio_int;
	struct gpio_dt_spec earphone_gpio_int;
};

void linein_det_notify(const struct device *dev);

/****************** AUX *********************/
int linein_det_aux_enable(void);
int linein_det_aux_disable(void);
int linein_det_aux_init(void);
int linein_det_aux_state_check(struct adc_sequence *sequence, uint16_t adcval);

/*************** EARPHONE ******************/
int linein_det_earphone_enable(void);
int linein_det_earphone_disable(void);
int linein_det_earphone_init(void);
int linein_det_earphone_state_check(struct adc_sequence *sequence, uint16_t adcval);

/**************** GUITAR *******************/
int linein_det_guitar_enable(void);
int linein_det_guitar_disable(void);
int linein_det_guitar_init(void);
int linein_det_guitar_state_check(struct adc_sequence *sequence, uint16_t adcval);

/****************** MIC ********************/
int linein_det_mic_enable(void);
int linein_det_mic_disable(void);
int linein_det_mic_init(void);
int linein_det_mic_state_check(struct adc_sequence *sequence, uint16_t adcval);


#endif
