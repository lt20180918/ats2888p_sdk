#include <drivers/dvfs.h>
#include <dsp.h>
#include <dsp_hal.h>
#include <soc_clock.h>
#include <soc_dsp.h>
#include <soc_regs.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include "dsp_test_inner.h"
#include "ipc.h"

static int dsp_test_config_input_channel(void)
{
    int ret_val;

    dsp_input_config_param_t param;

    memset(&param, 0, sizeof(param));
    param.ch = 0;
    param.channels = 2;
    param.frame_size = 128;
    param.sample_rate = 48000;
    param.sample_bits = 16;

    ret_val = configure_input_channel(&param, "input_ch0.pcm");
    if(ret_val){
        return ret_val;
    }

    return ret_val;
}

static int dsp_test_config_output_channel(void)
{
    int ret_val;

    dsp_output_config_param_t param;

    memset(&param, 0, sizeof(param));
    param.ch = 0;
    param.channels = 2;
    param.frame_size = 128;
    param.sample_rate = 48000;
    param.sample_bits = 16;

    ret_val = configure_output_channel(&param, "output_ch0.pcm");
    if(ret_val){
        return ret_val;
    }

    return ret_val;
}

int load_default_dsp_config(void)
{
    int ret_val;
    ret_val = dsp_test_config_input_channel();
    if(ret_val){
        return ret_val;
    }

    ret_val = dsp_test_config_output_channel();
    if(ret_val){
        return ret_val;
    }

    return ret_val;
}

#define DSP_LL_NAME "Main_LL.dsp"
#define DSP_HP_NAME "Main_HP.dsp"

ipc_handle_t ipchp_handle = NULL;
// ipc_handle_t ipcll_handle = NULL;
extern int main_recv_process(void);

int dsp_test()
{
    // struct dsp_session* session = NULL;
    int ret = 0;
    // struct dsp_session_info session_info = { .main_dsp = "MAIN.dsp", .music_effect_dsp = NULL};

    printk("\n-----------------dsp test started--------------------------\n");
#ifdef CONFIG_DVFS
    dsp_dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "dsp_test");
    dvfs_set_level(DVFS_LEVEL_HIGH_PERFORMANCE, "dsp_test");
#endif

    disk_mount();

    dsp_handle_t hp_handle = dsp_hal_init(DSP_HP, DSP_HP_NAME);
    // dsp_handle_t ll_handle = dsp_hal_init(DSP_LL, DSP_LL_NAME);

    if(hp_handle == NULL){
        goto test_end;
    }

    ipchp_handle = ipc_init(DSP_HP);
    // ipcll_handle = ipc_init(DSP_LL);

    k_sleep(K_MSEC(10));

    dsp_system_init();

    ret = load_dsp_config("mcu_channel_config.bin");
    if (ret) {
        printk("\n load default config\n");
        ret = load_default_dsp_config();
        if(ret){
            goto test_end;
        }
    }

    start_dsp_system();

    while (1) {
        main_recv_process();
        if(check_dsp_system_end() == true){
            break;
        }

        k_sleep(K_MSEC(1));
    }

test_end:

#ifdef CONFIG_DVFS
    dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "dsp_test");
    dsp_dvfs_unset_level(DVFS_LEVEL_HIGH_PERFORMANCE, "dsp_test");
#endif
    printk("\n-----------------dsp test end--------------------------\n");
    return 0;
}
