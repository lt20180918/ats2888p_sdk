
#include <string.h>
#include <os_common_api.h>
#include <zephyr/irq.h>
#include <media_asrc.h>
#include <drivers/asrc.h>
#include <soc_regs.h>
#include <soc_clock.h>
#include <soc_dsp.h>

#define  CONFIG_ASRC_NAME                  "ASRC"

static int asrc_ref_cnt = 0;

int media_asrc_request(void)
{
    uint32_t key;

    key = irq_lock();
    if(asrc_ref_cnt == 0) {
        struct device *dev = (struct device *)device_get_binding(CONFIG_ASRC_NAME);
        asrc_poweron(dev);
    }
    asrc_ref_cnt++;
    irq_unlock(key);
    return 0;
}

int media_asrc_release(void)
{
    uint32_t key;

    key = irq_lock();
    asrc_ref_cnt--;
    if(asrc_ref_cnt == 0) {
        struct device *dev = (struct device *)device_get_binding(CONFIG_ASRC_NAME);
        asrc_poweroff(dev);
    }
    irq_unlock(key);
    return 0;
}

int media_asrc_init(void)
{
    return 0;
}

