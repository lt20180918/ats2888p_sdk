#ifndef _LED_H_
#define _LED_H_

#include <zephyr/device.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <drivers/pwm_acts.h>
#include <types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* LED 操作类型 */
#define LED_OP_OFF      0
#define LED_OP_ON       1
#define LED_OP_BREATH   2
#define LED_OP_FIXED    3

/* LED 呼吸控制结构体，用于控制 PWM 呼吸效果*/
typedef struct pwm_fixed_ctrl {
    uint32_t period;      /* period Period (in clock cycles) set to the PWM. HW specific. */
    uint32_t pulse;       /* pulse Pulse width (in clock cycles) set to the PWM. HW specific. */
} pwm_fixed_ctrl_t;

/* LED 操作接口 */
int led_display(const struct device *dev, u32_t op_code, pwm_fixed_ctrl_t *fixed_ctrl, pwm_breath_ctrl_t *breath_ctrl);
int led_init(const struct device *dev);

#ifdef __cplusplus
}
#endif

#endif /* _LED_H_ */


