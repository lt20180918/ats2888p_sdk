#ifndef ROTARY_ANA_ACTS_H
#define ROTARY_ANA_ACTS_H
#include <errno.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>
#include <zephyr/logging/log.h>
#include <soc_pmu.h>
#include <soc.h>
#include <drivers/input/input_dev.h>
#include <drivers/adc.h>
#include <drivers/dev_acts.h>
#include <drivers/adc.h>
#include <zephyr/drivers/pinctrl.h>

LOG_MODULE_REGISTER(rotary_ana, LOG_LEVEL_INF);

#define PMUADCNODE		DT_NODELABEL(pmuadc)
#define PROP(prop)		DT_PROP(ANAROTARYNODE, prop)
#define HAS_PROP(prop)	DT_NODE_HAS_PROP(ANAROTARYNODE, prop)

#define ROTARY_NUM				PROP(rotary_num)
#define LRADC_CHAN_ARRAY 		PROP(lradc_chan_array)
#define PIN_NUM_ARRAY 			PROP(pin_num_array)
#define PIN_MFP_ARRAY 			PROP(pin_mfp_array)
#define ANAROTARY_CODE_ARRAY	PROP(rotary_code_array)

/* The time interval in millisecond to polling read the PMU ADC key. */
#define POLL_INTERVAL_MS      PROP(poll_interval)

/* The stable counter of sample filter. */
#define FILTER_DEP            PROP(filter_dep)

/* The total time in millisecond to polling read the PMU ADC key. */
#define CONFIG_ADCKEY_POLL_TOTAL_MS				(1000)
#define INVALID_ROTARY_VAL						-1

#define ADC_MAP_SIZE 16

#if DT_NODE_HAS_STATUS(ANAROTARYNODE, okay)
PINCTRL_DT_DEFINE(ANAROTARYNODE);
#endif

//最大0x38e0
#define INTERESTED_ADC0_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC1_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC2_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC3_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC4_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC5_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC6_MAP \
{ 									\
	{0x38C, 0}, 	{0x718, 1}, 	{0xAA4, 2}, 	{0xE30, 3}, \
	{0x11BC, 4}, 	{0x1548, 5}, 	{0x18D4, 6},	{0x1C60, 7}, \
	{0x1FEC, 8},	{0x2378, 9},	{0x2704, 10},	{0x2A90, 11}, \
	{0x2E1C, 12}, 	{0x31A8, 13}, 	{0x3534, 14}, 	{0x4000, 15}, \
}

#define INTERESTED_ADC0_CONFIG \
{									\
}

struct adc_map{
	uint32_t adc_val;
	uint32_t rotary_val;
};

/*data*/
struct interested_adc_config{
	int pin_num;
	int pin_mfp;
	uint16_t lradc_chan;
	
	uint16_t keyval_prev;		/* last keyval(raw val before debounce) */		/*rotary_val_prev*/
	uint16_t keyval_stable;		/*keyval after debounce*/		/*rotary_val_stable*/
	uint32_t scan_count;		/*debounce*/

	uint32_t map_size;
	struct adc_map *map;
};

struct acts_anarotary_data{
	const struct device *adc_dev;
	const struct device *this_dev;
	
#ifdef CONFIG_ADCKEY_POLL_TIMER
	struct k_timer timer;
#else
	struct k_work_delayable timer;
#endif

	struct adc_sequence sequence;
	uint8_t   adc_buf[4];

	input_notify_t  notify;

	uint8_t state;

	struct input_value report_rotary_val[ROTARY_NUM];
	struct interested_adc_config adc_config[ROTARY_NUM];
};

struct acts_anarotary_config{
	char *adc_name;
	uint32_t rotary_num;

	uint16_t poll_interval_ms;
	uint16_t sample_filter_dep;

	uint32_t *lradc_chan_array;
	uint32_t *pin_num_array;
	uint32_t *pin_mfp_array;
	const struct pinctrl_dev_config *pinctrl;
};



#endif