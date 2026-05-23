/**
 * @file    ui_state_machine.c
 * @brief   事件驱动的 UI 状态机 —— 电源管理、音源切换、LED 指示
 *
 * 核心逻辑：
 *   - 电源键长按 3s：开机 / 关机
 *   - 电源键短按：切换屏幕亮灭
 *   - 电量 < 25%：红灯常亮
 *   - 充电中：白灯闪烁
 *   - 音源切换键：循环切换 System -> BT -> HDMI ARC -> AUX IN -> System
 *
 * 所有硬件操作通过 ui_platform_ops 回调完成，本文件不包含任何平台头文件。
 */

#include "common_defs.h"

/* ========================================================================== */
/*  内部状态上下文                                                            */
/* ========================================================================== */

/** UI 状态机上下文 */
typedef struct {
    sys_power_state_t  power_state;    /* 当前电源状态 */
    audio_source_t     audio_src;      /* 当前音源 */
    uint8_t            battery_level;  /* 当前电量百分比 (0-100) */
    bool_t             is_charging;    /* 是否正在充电 */
    bool_t             screen_on;      /* 屏幕是否亮起 */

    /* 音频及音效属性 */
    uint8_t            volume;         /* 整体音量 (0-100) */
    uint8_t            mic_volume;     /* 麦克风音量 (0-100) */
    bool_t             is_muted;       /* 是否静音 */
    bool_t             bass_enhance;   /* 低音增强是否开启 */
    bool_t             voice_enhance;  /* 人声增强是否开启 */
    uint8_t            vocal_cut_val;  /* 一键人声消减强度 */
    uint8_t            eq_mode;        /* EQ 模式 (0: KARAOKE, 1: CINEMA, 2: MUSIC) */
    uint8_t            rgb_mode;       /* RGB 灯效模式 */

    /* 其他状态 */
    bool_t             is_recording;   /* 是否正在录像/录音 */

} ui_context_t;

/* 全局状态（static 限制文件作用域） */
static ui_context_t             g_ctx;
static const ui_platform_ops_t *g_ops = NULL;

/* ========================================================================== */
/*  内部辅助函数                                                              */
/* ========================================================================== */

/**
 * @brief 根据电量和充电状态刷新 LED 指示
 *
 * 优先级：充电闪烁 > 低电量红灯 > 正常关灯
 */
static void update_led_indicator(void)
{
    if (g_ops == NULL || g_ops->led_set == NULL) {
        return;
    }

    if (g_ctx.power_state == POWER_STATE_OFF) {
        /* 关机状态下，只有充电时才亮灯 */
        if (g_ctx.is_charging) {
            g_ops->led_set(LED_COLOR_WHITE, LED_MODE_BLINK);
        } else {
            g_ops->led_set(LED_COLOR_NONE, LED_MODE_OFF);
        }
        return;
    }

    /* 工作/待机状态下的 LED 逻辑 */
    if (g_ctx.is_charging) {
        /* 充电中：白灯闪烁（优先级最高） */
        g_ops->led_set(LED_COLOR_WHITE, LED_MODE_BLINK);
    } else if (g_ctx.battery_level < 25) {
        /* 电量 < 25%：红灯常亮 */
        g_ops->led_set(LED_COLOR_RED, LED_MODE_SOLID);
    } else {
        /* 正常状态：绿灯常亮 */
        g_ops->led_set(LED_COLOR_GREEN, LED_MODE_SOLID);
    }
}

/**
 * @brief 解除静音辅助函数
 */
static void auto_unmute(void)
{
    if (g_ctx.is_muted) {
        g_ctx.is_muted = FALSE;
        if (g_ops->set_mute) {
            g_ops->set_mute(FALSE);
        }
    }
}

/* ========================================================================== */
/*  事件处理函数                                                              */
/* ========================================================================== */

/**
 * @brief 处理电源键长按事件（≥3 秒）
 *
 * 关机状态 → 开机；工作状态 → 关机
 */
static void handle_power_long_press(void)
{
    if (g_ctx.power_state == POWER_STATE_OFF) {
        /* 开机流程 */
        g_ctx.power_state = POWER_STATE_ON;
        g_ctx.screen_on   = TRUE;
        
        /* 避免重启重置某些持久化配置，这里只重置必要状态 */
        g_ctx.is_recording = FALSE;
        g_ctx.vocal_cut_val = 0; /* 需求：重新开机时恢复默认 0 */

        if (g_ops->play_tone) {
            g_ops->play_tone(1); /* 1 为开机提示音 id */
        }
        if (g_ops->play_animation) {
            g_ops->play_animation(1); /* 1 为开机动画 id */
        }
        if (g_ops->power_on) {
            g_ops->power_on();
        }
        if (g_ops->screen_on) {
            g_ops->screen_on();
        }
        if (g_ops->source_switch) {
            g_ops->source_switch(g_ctx.audio_src);
        }

        /* 开机后刷新 LED */
        update_led_indicator();

    } else {
        /* 关机流程 */
        g_ctx.power_state = POWER_STATE_OFF;
        g_ctx.screen_on   = FALSE;

        if (g_ops->play_tone) {
            g_ops->play_tone(2); /* 2 为关机提示音 id */
        }
        if (g_ops->play_animation) {
            g_ops->play_animation(2); /* 2 为关机动画熄灭 id */
        }
        if (g_ops->screen_off) {
            g_ops->screen_off();
        }
        if (g_ops->led_set) {
            g_ops->led_set(LED_COLOR_NONE, LED_MODE_OFF);
        }
        if (g_ops->power_off) {
            g_ops->power_off();
        }
    }
}

/**
 * @brief 处理电源键短按事件
 */
static void handle_power_short_press(void)
{
    if (g_ctx.power_state != POWER_STATE_ON) {
        return; /* 非工作状态短按无效（如果设备待机需要唤醒由底层识别，上层统一当作 ON） */
    }

    g_ctx.screen_on = !g_ctx.screen_on;

    if (g_ctx.screen_on) {
        if (g_ops->screen_on) {
            g_ops->screen_on();
        }
    } else {
        if (g_ops->screen_off) {
            g_ops->screen_off();
        }
    }
}

/**
 * @brief 处理音源切换事件
 *
 * 循环切换：System -> BT -> HDMI ARC -> AUX IN
 */
static void handle_source_switch(void)
{
    if (g_ctx.power_state != POWER_STATE_ON) {
        return;
    }

    /* 恢复 vocal_cut 默认状态 */
    g_ctx.vocal_cut_val = 0;
    if (g_ops->set_vocal_cut) {
        g_ops->set_vocal_cut(0);
    }

    /* 循环切换逻辑： 0 -> 1 -> 2 -> 3 -> 0 */
    g_ctx.audio_src = (audio_source_t)((int)g_ctx.audio_src + 1);
    if (g_ctx.audio_src > AUDIO_SRC_AUX) {
        g_ctx.audio_src = AUDIO_SRC_SYSTEM;
    }

    if (g_ops->source_switch) {
        g_ops->source_switch(g_ctx.audio_src);
    }
}

/**
 * @brief 处理电量和充电事件
 */
static void handle_battery_level(uint32_t level)
{
    g_ctx.battery_level = (uint8_t)(level > 100 ? 100 : level);
    update_led_indicator();
}

static void handle_charge_state(uint32_t charging)
{
    g_ctx.is_charging = (charging != 0) ? TRUE : FALSE;
    update_led_indicator();
}

/**
 * @brief 处理蓝牙特定按键
 */
static void handle_bt_key(ui_event_type_t ev_type)
{
    if (g_ctx.power_state != POWER_STATE_ON) {
        return;
    }

    switch (ev_type) {
    case UI_EVT_KEY_BT_SHORT_PRESS:
        if (g_ctx.audio_src != AUDIO_SRC_BT) {
            g_ctx.audio_src = AUDIO_SRC_BT;
            if (g_ops->source_switch) {
                g_ops->source_switch(g_ctx.audio_src);
            }
        }
        if (g_ops->enter_bt_pairing) g_ops->enter_bt_pairing();
        break;

    case UI_EVT_KEY_BT_DOUBLE_PRESS:
        if (g_ops->enter_auracast) g_ops->enter_auracast();
        break;

    case UI_EVT_KEY_BT_TRIPLE_PRESS:
        if (g_ops->enter_tws_pairing) g_ops->enter_tws_pairing();
        break;

    case UI_EVT_KEY_BT_LONG_PRESS:
        if (g_ops->disconnect_bt) g_ops->disconnect_bt();
        /* 长按断开后需自动进入配对模式 */
        if (g_ops->enter_bt_pairing) g_ops->enter_bt_pairing();
        break;

    default:
        break;
    }
}

/**
 * @brief 处理音量调节
 */
static void handle_volume_key(bool_t is_up, bool_t is_long_press)
{
    if (g_ctx.power_state != POWER_STATE_ON) {
        return;
    }

    auto_unmute();

    uint8_t step = is_long_press ? 2 : 1; /* 长按单次加减 2 级 (1秒10次由上层驱动产生连续事件) */

    if (is_up) {
        if (g_ctx.volume + step <= 100) {
            g_ctx.volume += step;
        } else {
            g_ctx.volume = 100;
        }
    } else {
        if (g_ctx.volume >= step) {
            g_ctx.volume -= step;
        } else {
            g_ctx.volume = 0;
        }
    }

    if (g_ops->set_volume) {
        g_ops->set_volume(g_ctx.volume);
    }
}

/**
 * @brief 处理旋钮事件
 */
static void handle_knob_event(ui_event_type_t ev_type, uint32_t val)
{
    if (g_ctx.power_state != POWER_STATE_ON) {
        return;
    }

    uint8_t v = (uint8_t)val;
    if (v > 100) v = 100;

    switch (ev_type) {
    case UI_EVT_KNOB_MIC_VOL:
        g_ctx.mic_volume = v;
        if (g_ops->set_mic_volume) g_ops->set_mic_volume(v);
        break;
    case UI_EVT_KNOB_REVERB:
        if (g_ops->set_reverb) g_ops->set_reverb(v);
        break;
    case UI_EVT_KNOB_SPEAKER_VOL:
        g_ctx.volume = v;
        if (g_ops->set_volume) g_ops->set_volume(v);
        break;
    default:
        break;
    }
}


/* ========================================================================== */
/*  公共 API                                                                  */
/* ========================================================================== */

/**
 * @brief 初始化 UI 状态机
 * @param ops  平台操作函数指针表（由各平台适配层提供）
 */
void ui_sm_init(const ui_platform_ops_t *ops)
{
    /* 清零上下文 */
    g_ctx.power_state   = POWER_STATE_OFF;
    g_ctx.audio_src     = AUDIO_SRC_BT;
    g_ctx.battery_level = 100;
    g_ctx.is_charging   = FALSE;
    g_ctx.screen_on     = FALSE;
    
    g_ctx.volume        = 50;  /* 出厂默认音量 50 */
    g_ctx.mic_volume    = 50;  /* 默认麦克风音量 50 */
    g_ctx.is_muted      = FALSE;
    g_ctx.bass_enhance  = FALSE;
    g_ctx.voice_enhance = FALSE;
    g_ctx.vocal_cut_val = 0;
    g_ctx.eq_mode       = 0;   /* 默认 KARAOKE 模式 */
    g_ctx.rgb_mode      = 0;   /* 默认 Rhythm 模式 */
    g_ctx.is_recording  = FALSE;

    g_ops = ops;
}

/**
 * @brief 向状态机投递一个事件
 * @param evt  事件指针（不可为 NULL）
 *
 * 根据事件类型路由到对应的内部处理函数。
 */
void ui_sm_handle_event(const ui_event_t *evt)
{
    if (evt == NULL || g_ops == NULL) {
        return;
    }

    switch (evt->type) {
    case UI_EVT_KEY_LONG_PRESS:
        handle_power_long_press();
        break;
    case UI_EVT_KEY_SHORT_PRESS:
        handle_power_short_press();
        break;

    case UI_EVT_KEY_SOURCE:
        handle_source_switch();
        break;

    case UI_EVT_BATTERY_LEVEL:
        handle_battery_level(evt->param);
        break;
    case UI_EVT_CHARGE_STATE:
        handle_charge_state(evt->param);
        break;

    /* 蓝牙按键系列 */
    case UI_EVT_KEY_BT_SHORT_PRESS:
    case UI_EVT_KEY_BT_DOUBLE_PRESS:
    case UI_EVT_KEY_BT_TRIPLE_PRESS:
    case UI_EVT_KEY_BT_LONG_PRESS:
        handle_bt_key(evt->type);
        break;

    /* Bass MAX 音效键系列 */
    case UI_EVT_KEY_BASS_SHORT_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            g_ctx.bass_enhance = !g_ctx.bass_enhance;
            if (g_ops->play_tone) g_ops->play_tone(3); /* BassMAX开/关提示音 */
            if (g_ops->set_bass_enhance) g_ops->set_bass_enhance(g_ctx.bass_enhance);
        }
        break;
    case UI_EVT_KEY_BASS_LONG_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON && g_ctx.audio_src == AUDIO_SRC_USB) {
            if (g_ops->start_usb_upgrade) g_ops->start_usb_upgrade();
        }
        break;

    /* Voice MAX 音效键 */
    case UI_EVT_KEY_VOICE_SHORT_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            g_ctx.voice_enhance = !g_ctx.voice_enhance;
            if (g_ops->set_voice_enhance) g_ops->set_voice_enhance(g_ctx.voice_enhance);
        }
        break;

    /* 音量加减 */
    case UI_EVT_KEY_VOL_UP_SHORT_PRESS:
        handle_volume_key(TRUE, FALSE);
        break;
    case UI_EVT_KEY_VOL_UP_LONG_PRESS:
        handle_volume_key(TRUE, TRUE);
        break;
    case UI_EVT_KEY_VOL_DOWN_SHORT_PRESS:
        handle_volume_key(FALSE, FALSE);
        break;
    case UI_EVT_KEY_VOL_DOWN_LONG_PRESS:
        handle_volume_key(FALSE, TRUE);
        break;

    /* 旋钮系列 */
    case UI_EVT_KNOB_MIC_VOL:
    case UI_EVT_KNOB_REVERB:
    case UI_EVT_KNOB_SPEAKER_VOL:
        handle_knob_event(evt->type, evt->param);
        break;

    /* 其他功能键 */
    case UI_EVT_KEY_VOICE_EFFECT_SHORT_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            /* 每次按键，效果 +1，如果到 6 则回绕回 0 (共7种) */
            uint8_t next_eff = (uint8_t)(evt->param); /* 如果通过 param 传进来可以支持直设，也可以内部存 */
            if (g_ops->set_voice_effect) g_ops->set_voice_effect(next_eff);
        }
        break;
    case UI_EVT_KEY_VOICE_EFFECT_LONG_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            if (g_ops->enter_mic_pairing) g_ops->enter_mic_pairing();
        }
        break;
        
    case UI_EVT_KEY_VOCAL_CUT_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            /* 在 100 和 0 之间切换 */
            g_ctx.vocal_cut_val = (g_ctx.vocal_cut_val == 0) ? 100 : 0;
            if (g_ops->set_vocal_cut) g_ops->set_vocal_cut(g_ctx.vocal_cut_val);
        }
        break;

    case UI_EVT_KEY_RECORD_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            g_ctx.is_recording = !g_ctx.is_recording;
            if (g_ctx.is_recording) {
                if (g_ops->start_record) g_ops->start_record();
            } else {
                if (g_ops->stop_record) g_ops->stop_record();
            }
        }
        break;

    case UI_EVT_KEY_EQ_SHORT_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            g_ctx.eq_mode = (g_ctx.eq_mode + 1) % 3; /* 0: KARAOKE, 1: CINEMA, 2: MUSIC */
            if (g_ops->set_eq_mode) g_ops->set_eq_mode(g_ctx.eq_mode);
        }
        break;
    case UI_EVT_KEY_EQ_LONG_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            if (g_ops->factory_reset) g_ops->factory_reset();
        }
        break;

    case UI_EVT_KEY_RGB_PRESS:
        if (g_ctx.power_state == POWER_STATE_ON) {
            g_ctx.rgb_mode = (g_ctx.rgb_mode + 1) % 7; /* 7 种模式 */
            if (g_ops->set_rgb_lighting) g_ops->set_rgb_lighting(g_ctx.rgb_mode);
        }
        break;

    /* 插拔事件 */
    case UI_EVT_USB_PLUG_IN:
        if (g_ctx.power_state == POWER_STATE_ON) {
            g_ctx.audio_src = AUDIO_SRC_USB;
            if (g_ops->source_switch) g_ops->source_switch(g_ctx.audio_src);
        }
        break;
    case UI_EVT_AUX_PLUG_IN:
        if (g_ctx.power_state == POWER_STATE_ON) {
            /* 如果插入 AUX，可以选择自动切换为 AUX */
            g_ctx.audio_src = AUDIO_SRC_AUX;
            if (g_ops->source_switch) g_ops->source_switch(g_ctx.audio_src);
        }
        break;

    default:
        /* 未知事件，或者无需自动处理的拔出事件，略过 */
        break;
    }
}

/**
 * @brief 获取当前电源状态
 */
sys_power_state_t ui_sm_get_power_state(void)
{
    return g_ctx.power_state;
}

/**
 * @brief 获取当前音源
 */
audio_source_t ui_sm_get_audio_source(void)
{
    return g_ctx.audio_src;
}
