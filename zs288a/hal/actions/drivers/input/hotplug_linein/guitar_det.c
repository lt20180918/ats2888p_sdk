#include "linein_acts.h"

static uint32_t dev_state_array[] = DT_PROP_OR(LINEINDET_NODE, dev_state_array2, {0});
static uint32_t lradc_value_array[] = DT_PROP_OR(LINEINDET_NODE, lradc_value_array2, {0});


//#define GPIO_DET
#define LRADC_DET

struct guitar_config
{
	struct device *linein_dev;
    int hotplug_state;

	int lradc_chan;
	int array_length;
	uint32_t *dev_state_array;
	uint32_t *lradc_value_array;
	
    struct gpio_callback gpio_irq_cb;
    struct gpio_dt_spec gpio_int;
};

static struct guitar_config guitar_cfg = {0};

int linein_det_guitar_state_check(struct adc_sequence *sequence, uint16_t adcval)
{
#ifdef CONFIG_INPUT_DEV_ACTS_GUITAR

	/*GPIO*/
	if(NULL == sequence) {
		if(guitar_cfg.gpio_int.port)
			return guitar_cfg.hotplug_state;
		else
			return -1;
	}
	/*LRADC*/
	else 
	{
		if((BIT(guitar_cfg.lradc_chan) & sequence->channels) && adcval >= 0) 
		{
	        int dev_state = -1;
			for(int i = 0; i < guitar_cfg.array_length; i++) {
				if(adcval < lradc_value_array[i]) {
					dev_state = dev_state_array[i];
					break;
				}
			}
	        if (MIC_GUITAR_DET == dev_state || GUITAR_DET == dev_state)
	            guitar_cfg.hotplug_state = 1;
	        else
	            guitar_cfg.hotplug_state = 0;
	    }
		else {
			return -1;
		}
	}

    return guitar_cfg.hotplug_state;
#else
	return -1;
#endif
}


/*****************************************************************************
* interrupt callback
*****************************************************************************/
__unused static void _guitar_gpio_irq_callback(const struct device *dev, struct gpio_callback *cb, uint32_t pins)
{
	if (pins != BIT(guitar_cfg.gpio_int.pin))
		return;
	
    int state = 0;

    if (0 == DET_STATUS_SWITCH) /*no inversion*/
    {
        state = gpio_pin_get_dt(&guitar_cfg.gpio_int); /*get GPIO logic level*/
        // printk("guitar logic level: %d\n", state);
        if (state == 0)
            guitar_cfg.hotplug_state = false;
        else
            guitar_cfg.hotplug_state = true;
    }
    else /*inversion*/
    {
        state = gpio_pin_get_dt(&guitar_cfg.gpio_int);
        if (state == 0)
            guitar_cfg.hotplug_state = true;
        else
           guitar_cfg.hotplug_state = false;
    }

    linein_det_notify(guitar_cfg.linein_dev);

#ifdef LINEIN_DET_GPIO_POLL
    struct device *dev = guitar_cfg.linein_dev;
	struct linein_det_data *linein_data = dev->data;
    k_work_reschedule(&linein_data->timer, K_MSEC(linein_data->poll_interval_ms));
#endif
    return;
}

__unused static void _guitar_gpio_irq_control(bool enabled)
{
	if (!guitar_cfg.gpio_int.port)
		return;

    unsigned key = irq_lock();

    if (enabled)
    {
        /*trigger interrupt when gpio change from logic 0 to logic 1*/
        /*may not be rising edge*/
        gpio_pin_interrupt_configure(guitar_cfg.gpio_int.port, guitar_cfg.gpio_int.pin, GPIO_INT_EDGE_BOTH);
    }
    else
    {
        gpio_pin_interrupt_configure(guitar_cfg.gpio_int.port, guitar_cfg.gpio_int.pin, GPIO_INT_DISABLE);
    }
    irq_unlock(key);
    return;
}


int linein_det_guitar_enable(void)
{
#ifdef CONFIG_INPUT_DEV_ACTS_GUITAR

    _guitar_gpio_irq_control(true);
#endif
	return 0;
}

int linein_det_guitar_disable(void)
{
#ifdef CONFIG_INPUT_DEV_ACTS_GUITAR

    _guitar_gpio_irq_control(false);
#endif
	return 0;
}

int linein_det_guitar_init(void)
{
#ifdef CONFIG_INPUT_DEV_ACTS_GUITAR
	guitar_cfg.linein_dev = (struct device *)DEVICE_DT_GET_OR_NULL(LINEINDET_NODE);
	
	struct gpio_dt_spec gpio_int = GPIO_DT_SPEC_GET_OR(LINEINDET_NODE, guitar_dev_gpios, {0});
    guitar_cfg.gpio_int = gpio_int;
	printk("%s, port: %p, pin: %d, flag: %d\n", __func__, gpio_int.port, gpio_int.pin, gpio_int.dt_flags);
	
    if (guitar_cfg.gpio_int.port)
    {
    	int err = 0;
        if (!gpio_is_ready_dt(&guitar_cfg.gpio_int)) {
	        printk("can not access gpio port %s\n", guitar_cfg.gpio_int.port->name);
	        return -ENODEV;
	    }
	    err = gpio_pin_configure_dt(&guitar_cfg.gpio_int, GPIO_INPUT);
	    if (err != 0) {
	        printk("int_cfg pin configure failed; (%d)", err);
	        return err;
	    }

	    gpio_init_callback(&guitar_cfg.gpio_irq_cb, _guitar_gpio_irq_callback, BIT(guitar_cfg.gpio_int.pin));

	    err = gpio_add_callback(guitar_cfg.gpio_int.port, &guitar_cfg.gpio_irq_cb);
	    if(err != 0) {
			printk("gpio add callback failed\n");
			return err;
		}
		printk("%s, GPIO_DT configured \n", __func__);
		return err;
    }
	else {
		printk("%s: gpio not configured, try lradc\n", __func__);
	
		guitar_cfg.lradc_chan = DT_PROP_OR(LINEINDET_NODE, lradc_chan_guitar, 0);
		if(0 != guitar_cfg.lradc_chan) {
			guitar_cfg.array_length = DT_PROP_OR(LINEINDET_NODE, length_array2, 0);
			
			printk("%s, LRADC channel%d configured \n", __func__, guitar_cfg.lradc_chan);
			return 0;
		}
	}
	printk("%s: both lradc and gpio are not configured\n", __func__);
#endif
	return 0;
}
