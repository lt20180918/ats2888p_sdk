#include <zephyr/kernel.h>
#include <zephyr/init.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/device.h>
#include <zephyr/pm/device.h>

#include <zephyr/logging/log.h>
#include <drivers/led.h>
#include <zephyr/drivers/pinctrl.h>


//#define LOG_LEVEL 2
LOG_MODULE_REGISTER(led);

#define MAX_PWM_NUM     5
#define MAX_PWM_CHANNEL   4



#define LEDXNODE(N)                 DT_NODELABEL(led##N)
#define LEDNODE                     PWMXNODE(0)


#define CONFIG_GPIO_PIN2NAME(x)     ((x) < 32) ? DEVICE_DT_NAME(DT_NODELABEL(gpio0)) : \
                                    ((x) < 64) ? DEVICE_DT_NAME(DT_NODELABEL(gpio1)) :  \
                                    ((x) < 96) ? DEVICE_DT_NAME(DT_NODELABEL(gpio2)) : \
                                    DEVICE_DT_NAME(DT_NODELABEL(gpio3))

#define CONFIG_PWM_NAME(x)      ((x) == 0) ? DEVICE_DT_NAME(DT_NODELABEL(pwm0)) : \
                                ((x) == 1) ? DEVICE_DT_NAME(DT_NODELABEL(pwm1)) :  \
                                ((x) == 2) ? DEVICE_DT_NAME(DT_NODELABEL(pwm2)) : \
                                ((x) == 3) ? DEVICE_DT_NAME(DT_NODELABEL(pwm3)) : \
                                ((x) == 4) ? DEVICE_DT_NAME(DT_NODELABEL(pwm4)) : \
                                              DEVICE_DT_NAME(DT_NODELABEL(pwm5))


#define MAX_DUTY (32 * 255)

#if DT_NODE_HAS_STATUS(LEDXNODE(0), okay)
	PINCTRL_DT_DEFINE(LEDXNODE(0));
#endif
#if DT_NODE_HAS_STATUS(LEDXNODE(1), okay)
	PINCTRL_DT_DEFINE(LEDXNODE(1));
#endif


struct led_data {
    struct device *op_dev;
};

struct led_config {
    u8_t pin_num;
    u8_t pwm_num;
    u8_t pwm_chan;
    u8_t active_level;
	const struct pinctrl_dev_config *pinctrl;
};

int led_pwm_fixed_display(const struct device *dev, pwm_fixed_ctrl_t *fixed_ctrl)
{
    const struct led_config *cfg = dev->config;
    u8_t pwm_num = (u8_t)cfg->pwm_num;
    u8_t pwm_chan = (u8_t)cfg->pwm_chan;
	if(!fixed_ctrl) {
		printk("%s, param error!\n", __func__);
		return -1;
	}

    if((pwm_num  > MAX_PWM_NUM) || (pwm_chan > MAX_PWM_CHANNEL))
    {
        printk("this is not PWM device, pwm_num:%d\n", pwm_num);
        return -1;
    }
	
	printk("CONFIG_PWM_NAME(%d) == %s\n", pwm_num, CONFIG_PWM_NAME(pwm_num));
    const struct device *pwm_dev = device_get_binding(CONFIG_PWM_NAME(pwm_num));
    if (!pwm_dev) {
        printk("PWM device %d not found\n", pwm_num);
        return -1;
    }
    
    // 配置PWM信号
    int ret = pwm_set_cycles(pwm_dev, pwm_chan, fixed_ctrl->period, fixed_ctrl->pulse, 0);
    if (ret < 0) {
        printk("Error setting PWM: %d\n", ret);
        return -1;
    }

	ret = pinctrl_apply_state(cfg->pinctrl, PINCTRL_STATE_DEFAULT);
	if (ret < 0) {
		LOG_ERR("pinctrl_apply_state() => %d", ret);
		return ret;
	}
	
    return 0;
}

int led_pwm_breath_display(const struct device *dev, pwm_breath_ctrl_t *ctrl)
{
    const struct led_config *cfg = dev->config;
    u8_t pwm_num = (u8_t)cfg->pwm_num;
    u8_t pwm_chan = (u8_t)cfg->pwm_chan;

    if(NULL == ctrl){
        printk("%s, param error!\n", __func__);
        return -1;
    }
    if((pwm_num  > MAX_PWM_NUM) || (pwm_chan > MAX_PWM_CHANNEL))
    {
        printk("this is not PWM device, pwm_num:%d\n", pwm_num);
        return -1;
    }
    const struct device *pwm_dev = device_get_binding(CONFIG_PWM_NAME(pwm_num));
    if (!pwm_dev) {
        printk("PWM device %d not found\n", pwm_num);
        return -1;
    }
    
    // 配置PWM信号
    int ret = pwm_set_breath_mode(pwm_dev, pwm_chan, ctrl);
    if (ret < 0) {
        printk("Error setting PWM: %d\n", ret);
        return -1;
    }
    return 0;
}


int led_display(const struct device *dev, u32_t op_code, pwm_fixed_ctrl_t *fixed_ctrl, pwm_breath_ctrl_t *breath_ctrl)
{
	if(!dev) {
		printk("%s, NULL dev!\n", __func__);
		return -1;
	}

    const struct led_config *cfg = dev->config;
    const struct device *op_dev = NULL;
    u8_t pin_num = (u8_t)cfg->pin_num;

    switch (op_code) {
    case LED_OP_OFF:
        // GPIO 控制 LED 关闭
        //ret = pinctrl_apply_state(cfg->pinctrl, PINCTRL_STATE_SLEEP);
        op_dev = device_get_binding(CONFIG_GPIO_PIN2NAME(pin_num));
        gpio_pin_configure(op_dev, (cfg->pin_num) % 32, GPIO_OUTPUT_ACTIVE);
        gpio_pin_set(op_dev, (cfg->pin_num) % 32, !(cfg->active_level));
        break;

    case LED_OP_ON:
        // GPIO 控制 LED 打开
        //ret = pinctrl_apply_state(cfg->pinctrl, PINCTRL_STATE_DEFAULT);//PINCTRL_STATE_LEDON);
        op_dev = device_get_binding(CONFIG_GPIO_PIN2NAME(pin_num));
        gpio_pin_configure(op_dev, (cfg->pin_num) % 32, GPIO_OUTPUT_ACTIVE);
        gpio_pin_set(op_dev, (cfg->pin_num) % 32, (cfg->active_level));
        break;

    case LED_OP_BREATH:
        // PWM 控制 LED 呼吸效果
#ifdef CONFIG_PWM
        led_pwm_breath_display(dev, breath_ctrl);
#endif
        break;

    case LED_OP_FIXED:
        // PWM 控制 LED 闪烁效果
#ifdef CONFIG_PWM
        led_pwm_fixed_display(dev, fixed_ctrl);
#endif
        break;
    }

    return 0;
}

#ifdef CONFIG_PM_DEVICE
#if DT_NODE_HAS_STATUS(LEDXNODE(0), okay)
static int led0_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret = 0;
	if(!device) {
		printk("%s, NULL dev!\n", __func__);
		return -1;
	}

    const struct led_config *cfg = device->config;
    const struct device *op_dev = NULL;
    u8_t pin_num = (u8_t)cfg->pin_num;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		//LOG_INF("led0 resume");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("led0 suspend");
        op_dev = device_get_binding(CONFIG_GPIO_PIN2NAME(pin_num));
        gpio_pin_configure(op_dev, (cfg->pin_num) % 32, GPIO_OUTPUT_ACTIVE);
        gpio_pin_set(op_dev, (cfg->pin_num) % 32, 0);
        
	   break;
	default:
		ret = 0;
	}

	return ret ;
}
#endif

#if DT_NODE_HAS_STATUS(LEDXNODE(1), okay)
static int led1_pm_control(const struct device *device, enum pm_device_action action)
{
	int ret = 0;
	if(!device) {
		printk("%s, NULL dev!\n", __func__);
		return -1;
	}

    const struct led_config *cfg = device->config;
    const struct device *op_dev = NULL;
    u8_t pin_num = (u8_t)cfg->pin_num;

	switch (action) {
	case PM_DEVICE_ACTION_RESUME:
		//LOG_INF("led1 resume");
		break;
	case PM_DEVICE_ACTION_SUSPEND:
		LOG_INF("led1 suspend");
        op_dev = device_get_binding(CONFIG_GPIO_PIN2NAME(pin_num));
        gpio_pin_configure(op_dev, (cfg->pin_num) % 32, GPIO_OUTPUT_ACTIVE);
        gpio_pin_set(op_dev, (cfg->pin_num) % 32, 0);
	   break;
	default:
		ret = 0;
	}

	return ret ;
}
#endif
#else
#if DT_NODE_HAS_STATUS(LEDXNODE(0), okay)
#define led0_pm_control 	NULL
#endif
#if DT_NODE_HAS_STATUS(LEDXNODE(1), okay)
#define led1_pm_control 	NULL
#endif
#endif


int led_init(const struct device *dev)
{
    ARG_UNUSED(dev);
    return 0;
}

// 生成 LED 配置
#define LED_DEFINE_CONFIG(N)                             \
    static const struct led_config led##N##_config = {   \
        .pin_num    = DT_PROP(LEDXNODE(N), pin_num),     \
        .pwm_num    = DT_PROP(LEDXNODE(N), pwm_num),     \
        .pwm_chan    = DT_PROP(LEDXNODE(N), pwm_chan),     \
        .active_level = DT_PROP(LEDXNODE(N), active_level), \
        .pinctrl = PINCTRL_DT_DEV_CONFIG_GET(LEDXNODE(N)), \
    }

// 初始化 LED
#define LED_INIT(N) \
	LED_DEFINE_CONFIG(N); \
    DEVICE_DT_DEFINE(LEDXNODE(N), \
                &led_init, \
                PM_DEVICE_DT_GET(LEDXNODE(N)), \
                NULL, &led##N##_config, \
                POST_KERNEL, CONFIG_KERNEL_INIT_PRIORITY_DEVICE, \
                NULL);

#if DT_NODE_HAS_STATUS(LEDXNODE(0), okay)
    PM_DEVICE_DT_DEFINE(LEDXNODE(0), led0_pm_control);
    LED_INIT(0)
#endif
#if DT_NODE_HAS_STATUS(LEDXNODE(1), okay)
    PM_DEVICE_DT_DEFINE(LEDXNODE(1), led1_pm_control);
    LED_INIT(1)
#endif



