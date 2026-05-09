#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// #include <os_api.h>
#include <acts_ringbuf.h>
#include <soc_regs.h>
#include <soc_dsp.h>
#include "app_user.h"
#include <dsp_hal.h>
#include "ipc.h"

extern ipc_handle_t ipchp_handle;
extern ipc_handle_t ipcll_handle;

extern uint8_t audio_state;
extern uint8_t press_test_run;

#include <zephyr/logging/log.h>
#define LOG_LEVEL LOG_LEVEL_INF
LOG_MODULE_REGISTER(dsp_demo, LOG_LEVEL_INF);

extern void demo_audio_play_init(void);
extern void demo_rpm_press_test_init(void);
extern uint32_t perf_test_total_cnt_get(void);

typedef struct {
    uint32_t sample_rate;
    uint32_t channel_num;
    uint32_t channel_width;
} __packed cmd_private_t;

typedef struct {
    uint32_t sync_type;
    uint32_t len;
    uint8_t data[0x10];
} __packed sync_private_t;

static uint32_t perf_test_total_cnt = 0;

#define BUFFER_SIZE 0x1000
static uint8_t buffer[BUFFER_SIZE];
void audio_play_thread(void *arg);

void task_cmd(ipc_cmd_t *p_cmd)
{
    uint32_t len = p_cmd->parm_len;
    uint32_t cmd = p_cmd->cmd;
    uint8_t from = p_cmd->from;
    // uint8_t *parm = p_cmd->parm;

    switch (cmd) {
    case CMD_PERF_TEST_CPU_DSP_DONE: {
        LOG_INF("recv cmd: CMD_PERF_TEST_CPU_DSP_DONE\n");
        if (from == IPC_FROM_HP) {
            ipc_data_channel_destory(ipchp_handle, PERF_DATA_CHANNEL);
        } else if (from == IPC_FROM_LL) {
            ipc_data_channel_destory(ipcll_handle, PERF_DATA_CHANNEL);
        }
    } break;
    default:
        LOG_INF("Note!!! get a unvalid cmd, cmd:%d, len:%d\r\n", cmd, len);
        break;
    }
}

void task_data(ipc_data_t *data)
{
    uint32_t ch = 0;
    uint32_t len = 0;
    uint8_t from = 0;

    memset(buffer, 0, sizeof(buffer));

    len = acts_ringbuf_length(data->ringbuf_handle);
    if (len > sizeof(buffer)) {
        len = sizeof(buffer);
    }
    acts_ringbuf_get(data->ringbuf_handle, buffer, len);
    from = data->from;
    ch = data->channel_id;

    switch (ch) {
    case SYS_DATA_CHANNEL: {
        switch (from) {
        case IPC_FROM_HP:
            LOG_INF("DATA FROM [HP]\r\n");
            break;
        case IPC_FROM_LL:
            LOG_INF("DATA FROM [LL]\r\n");
            break;
        }
    } break;
    case PERF_DATA_CHANNEL: {
        static uint32_t count_perf_test;
        count_perf_test++;
        if (count_perf_test == perf_test_total_cnt) {
            LOG_INF("dsp perf test end\r\n");
            count_perf_test = 0;

            if (from == IPC_FROM_HP) {
                ipc_send_cmd(ipchp_handle, CMD_PERF_TEST_CPU_DSP_DONE, NULL, 0);
            } else {
                ipc_send_cmd(ipcll_handle, CMD_PERF_TEST_CPU_DSP_DONE, NULL, 0);
            }
        }
    } break;
    case NOKICK_DATA_CHANNEL:
    case NOKICK_DATA_CHANNEL_2: {
        switch (from) {
        case IPC_FROM_HP:
            LOG_INF("NOKICK DATA FROM [HP], ch:%d, len:%d\r\n", ch, len);
            break;
        case IPC_FROM_LL:
            LOG_INF("NOKICK DATA FROM [LL], ch:%d, len:%d\r\n", ch, len);
            break;
        }
    } break;
    case TEST_CHANNEL0:
    case TEST_CHANNEL1: {
        void check_data_valid(uint8_t *buf, uint32_t len, uint8_t from, uint8_t ch);
        check_data_valid(buffer, len, from, ch);
    } break;
    default:
        break;
    }
}

void task_sync(ipc_sync_t *sync)
{
    switch (sync->from) {
    case IPC_FROM_HP:
        LOG_INF("SYNC FROM [HP]\r\n");
        break;
    case IPC_FROM_LL:
        LOG_INF("SYNC FROM [LL]\r\n");
        break;
    }

    LOG_INF("SYNC len:%d, 0x%x\n", sync->parm_len, sync->parm[0]);

    if (sync->from == IPC_FROM_HP) {
        ipc_send_sync_ack(ipchp_handle, IPC_BLOCK);
    } else {
        ipc_send_sync_ack(ipcll_handle, IPC_BLOCK);
    }
}

static void demo_data_ch_init(void)
{
    ipc_data_channel_create(ipchp_handle, 0x400, WAV_DATA_CHANNEL);
    ipc_data_channel_create(ipcll_handle, 0x10, NOKICK_DATA_CHANNEL);
    ipc_data_channel_create(ipchp_handle, 0x10, NOKICK_DATA_CHANNEL);
}

void dsp_demo_init(void)
{
    demo_data_ch_init();
    demo_audio_play_init();
    demo_rpm_press_test_init();

    perf_test_total_cnt = perf_test_total_cnt_get();

    /**
     * The processing thread for receiving full data,
     * avoid modifying the following code as much as possible.
     * the default is to use a blocking method
     */
    uint8_t type = 0;
    void *p_data = NULL;
    while (1) {
        int ret = ipc_recv_poll(&type, &p_data, 10);
        switch (ret) {
        case 0: // SUC
            if (type == IPC_TYPE_CMD) {
                task_cmd((ipc_cmd_t *)p_data);
            } else if (type == IPC_TYPE_DATA) {
                task_data((ipc_data_t *)p_data);
            } else if (type == IPC_TYPE_SYNC) {
                task_sync((ipc_sync_t *)p_data);
            }
            break;
        case -ETIMEDOUT:
            break;
        default:
            LOG_ERR("ipc_recv_poll occur error, reason=%x\n", ret);
            break;
        }
    }
}

static int cmd_dsp_audio_local_play(const struct shell *shell, size_t argc, char **argv)
{
    if (audio_state != AUDIO_STATE_IDLE) {
        LOG_ERR("shell excute failed, reason: invalid audio_state\n");
        return -1;
    }
    LOG_INF("cmd_dsp_audio_local_play\n");

    cmd_private_t data = {
        .sample_rate = 44,
        .channel_num = 1,
        .channel_width = 0 /*CHANNEL_WIDTH_16BITS*/,
    };

    ipc_send_cmd(ipcll_handle, CMD_PLAY, (void *)&data, sizeof(data));
    ipc_send_cmd(ipchp_handle, CMD_PLAY, (void *)&data, sizeof(data));
    audio_state = AUDIO_STATE_LOCAL_RUNNING;
    return 0;
}

static int cmd_dsp_audio_stop(const struct shell *shell, size_t argc, char **argv)
{
    LOG_INF("cmd_dsp_audio_stop\n");

    audio_state = AUDIO_STATE_IDLE;

    ipc_send_cmd(ipcll_handle, CMD_STOP, NULL, 0x0);
    ipc_send_cmd(ipchp_handle, CMD_STOP, NULL, 0x0);
    return 0;
}

extern void rpmsg_performance_test_entry(ipc_handle_t handle);

static int cmd_perf_test1(const struct shell *shell, size_t argc, char **argv)
{
    ipc_data_channel_create(ipcll_handle, PERF_TEST_PKT_SIZE, PERF_DATA_CHANNEL);
    rpmsg_performance_test_entry(ipcll_handle);
    ipc_send_cmd(ipcll_handle, CMD_PERF_TEST_CPU_DSP, NULL, 0);

    return 0;
}

static int cmd_perf_test2(const struct shell *shell, size_t argc, char **argv)
{
    ipc_data_channel_create(ipchp_handle, PERF_TEST_PKT_SIZE, PERF_DATA_CHANNEL);
    rpmsg_performance_test_entry(ipchp_handle);
    ipc_send_cmd(ipchp_handle, CMD_PERF_TEST_CPU_DSP, NULL, 0);

    return 0;
}

static int cmd_perf_test3(const struct shell *shell, size_t argc, char **argv)
{
    ipc_send_cmd(ipcll_handle, CMD_PERF_TEST_LL_HP, NULL, 0);

    return 0;
}

static int cmd_perf_test4(const struct shell *shell, size_t argc, char **argv)
{
    ipc_send_cmd(ipchp_handle, CMD_PERF_TEST_LL_HP, NULL, 0);
    return 0;
}

static int cmd_sync_test_hp(const struct shell *shell, size_t argc, char **argv)
{
    uint8_t buffer[0x10] = {0xA5};
    uint32_t start_time = k_cycle_get_32();
    ipc_send_sync(ipchp_handle, buffer, 0x10, 2000);
    uint32_t end_time = k_cycle_get_32();
    LOG_INF("cycle: %d\n", end_time - start_time);
    return 0;
}

static int cmd_sync_test_ll(const struct shell *shell, size_t argc, char **argv)
{
    uint8_t buffer[0x10] = {0xA5};
    uint32_t start_time = k_cycle_get_32();
    ipc_send_sync(ipcll_handle, buffer, 0x10, 2000);
    uint32_t end_time = k_cycle_get_32();
    LOG_INF("cycle: %d\n", end_time - start_time);
    return 0;
}

static int cmd_press_test(const struct shell *shell, size_t argc, char **argv)
{
    if (!strcmp(argv[1], "start")) {
        LOG_INF("cmd_press_test start\n");

        sync_private_t sync;
        sync.sync_type = 1;

        int ret = ipc_send_sync(ipcll_handle, &sync, sizeof(sync_private_t), 2000);
        ret = ipc_send_sync(ipchp_handle, &sync, sizeof(sync_private_t), 2000);
        if (!ret) {
            press_test_run = 1;
        } else {
            LOG_ERR("sync failed, ret:%d\n", ret);
        }
    } else if (!strcmp(argv[1], "stop")) {
        LOG_INF("cmd_press_test stop\n");

        sync_private_t sync;
        sync.sync_type = 0;

        int ret = ipc_send_sync(ipcll_handle, &sync, sizeof(sync_private_t), 2000);
        ret = ipc_send_sync(ipchp_handle, &sync, sizeof(sync_private_t), 2000);
        if (!ret) {
            press_test_run = 0;
        } else {
            LOG_ERR("sync failed, ret:%d\n", ret);
        }
    }

    return 0;
}

static int cmd_ringbuf_trans_test(const struct shell *shell, size_t argc, char **argv)
{
    uint8_t buf[10] = {0xA5};
    if (!strcmp(argv[1], "ll")) {
        struct acts_ringbuf *rb =
            (struct acts_ringbuf *)ipc_get_local_rb(ipcll_handle, NOKICK_DATA_CHANNEL);
        acts_ringbuf_put(rb, buf, 10);

        uint32_t ringbuf_addr = (uint32_t)cpu_addr_to_dsp_uncache((uint32_t)rb);

        sync_private_t sync;
        sync.sync_type = 2;
        sync.len = 5;
        sync.data[0] = NOKICK_DATA_CHANNEL;
        memcpy(&sync.data[1], &ringbuf_addr, 4);

        int ret = ipc_send_sync(ipcll_handle, &sync, sizeof(sync_private_t), 2000);
        if (!ret) {
            uint8_t buf_r[10];
            uint32_t len = acts_ringbuf_length(rb);
            acts_ringbuf_get(rb, buf_r, len);
            if (memcmp(buf, buf_r, 10)) {
                LOG_INF("cmd_ringbuf_trans_test success\n");
            } else {
                LOG_INF("cmd_ringbuf_trans_test failed\n");
            }
        } else {
            LOG_INF("sync failed\n");
        }
    } else if (!strcmp(argv[1], "hp")) {
        struct acts_ringbuf *rb =
            (struct acts_ringbuf *)ipc_get_local_rb(ipchp_handle, NOKICK_DATA_CHANNEL);
        acts_ringbuf_put(rb, buf, 10);

        uint32_t ringbuf_addr = (uint32_t)cpu_addr_to_dsp_uncache((uint32_t)rb);

        sync_private_t sync;
        sync.sync_type = 2;
        sync.len = 5;
        sync.data[0] = NOKICK_DATA_CHANNEL;
        memcpy(&sync.data[1], &ringbuf_addr, 4);

        int ret = ipc_send_sync(ipchp_handle, &sync, sizeof(sync_private_t), 2000);
        if (!ret) {
            uint8_t buf_r[10];
            uint32_t len = acts_ringbuf_length(rb);
            acts_ringbuf_get(rb, buf_r, len);

            if (memcmp(buf, buf_r, 10)) {
                LOG_INF("cmd_ringbuf_trans_test success\n");
            } else {
                LOG_INF("cmd_ringbuf_trans_test failed\n");
            }
        } else {
            LOG_INF("sync failed\n");
        }
    }

    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(
    app_cmd, SHELL_CMD(play_local, NULL, "cmd_dsp_audio_play", cmd_dsp_audio_local_play),
    SHELL_CMD(stop, NULL, "cmd_dsp_audio_stop", cmd_dsp_audio_stop),
    SHELL_CMD(perf1, NULL, "performance test of CPU <--> DSPLL", cmd_perf_test1),
    SHELL_CMD(perf2, NULL, "performance test of CPU <--> DSPLL", cmd_perf_test2),
    SHELL_CMD(perf3, NULL, "performance test of DSP_LL --> DSP_HP", cmd_perf_test3),
    SHELL_CMD(perf4, NULL, "performance test of DSP_LL <-- DSP_HP", cmd_perf_test4),
    SHELL_CMD(sync_test_ll, NULL, "cmd_sync_test", cmd_sync_test_ll),
    SHELL_CMD(sync_test_hp, NULL, "cmd_sync_test", cmd_sync_test_hp),
    SHELL_CMD(press, NULL, "cmd_press_test", cmd_press_test),
    SHELL_CMD(rb_trans, NULL, "cmd_ringbuf_trans_test", cmd_ringbuf_trans_test),
    SHELL_SUBCMD_SET_END /* Array terminated. */
);

SHELL_CMD_REGISTER(dsp_app, &app_cmd, "dsp_app", NULL);
