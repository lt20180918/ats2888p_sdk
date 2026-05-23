#include "hbwz_ui_port.h"
#include <sys_manager.h>
#include <bt_player.h>

static void m_led_set(led_color_t color, led_mode_t mode) {}
static void m_set_rgb_lighting(uint8_t mode) {}
static void m_play_animation(uint8_t anim_id) {}
static void m_screen_on(void) {}
static void m_screen_off(void) {}
static void m_power_on(void) {}
static void m_power_off(void) {
    system_power_reboot(0); // Execute power off reboot
}
static void m_factory_reset(void) {}
static void m_start_usb_upgrade(void) {}
static void m_source_switch(audio_source_t src) {}
static void m_play_tone(uint8_t tone_id) {}
static void m_set_volume(uint8_t vol) {}
static void m_set_mute(bool_t mute) {}
static void m_set_bass_enhance(bool_t enable) {}
static void m_set_voice_enhance(bool_t enable) {}
static void m_set_eq_mode(uint8_t mode) {}
static void m_set_reverb(uint8_t val) {}
static void m_set_mic_volume(uint8_t vol) {}
static void m_set_vocal_cut(uint8_t val) {}
static void m_set_voice_effect(uint8_t effect) {}
static void m_enter_bt_pairing(void) {}
static void m_disconnect_bt(void) {}
static void m_enter_auracast(void) {}
static void m_exit_auracast(void) {}
static void m_enter_tws_pairing(void) {}
static void m_enter_mic_pairing(void) {}
static void m_start_record(void) {}
static void m_stop_record(void) {}
static void m_send_response(const uint8_t *data, uint16_t len) {}
static uint32_t m_get_tick_ms(void) {
    return os_uptime_get_32();
}

static const ui_platform_ops_t ats2888p_ui_ops = {
    .led_set = m_led_set, .set_rgb_lighting = m_set_rgb_lighting, .play_animation = m_play_animation,
    .screen_on = m_screen_on, .screen_off = m_screen_off,
    .power_on = m_power_on, .power_off = m_power_off, .factory_reset = m_factory_reset, .start_usb_upgrade = m_start_usb_upgrade,
    .source_switch = m_source_switch, .play_tone = m_play_tone, .set_volume = m_set_volume, .set_mute = m_set_mute,
    .set_bass_enhance = m_set_bass_enhance, .set_voice_enhance = m_set_voice_enhance, .set_eq_mode = m_set_eq_mode,
    .set_reverb = m_set_reverb, .set_mic_volume = m_set_mic_volume, .set_vocal_cut = m_set_vocal_cut, .set_voice_effect = m_set_voice_effect,
    .enter_bt_pairing = m_enter_bt_pairing, .disconnect_bt = m_disconnect_bt, .enter_auracast = m_enter_auracast,
    .exit_auracast = m_exit_auracast, .enter_tws_pairing = m_enter_tws_pairing, .enter_mic_pairing = m_enter_mic_pairing,
    .start_record = m_start_record, .stop_record = m_stop_record,
    .send_response = m_send_response, .get_tick_ms = m_get_tick_ms
};

void hbwz_ui_init(void) {
    ui_sm_init(&ats2888p_ui_ops);
}

// Convert SDK keys to hbwz_ui events
void hbwz_ui_feed_event(uint32_t key_code, uint32_t key_type) {
    // Basic mapping example (expand in real use)
    ui_event_t evt;
    evt.timestamp = k_uptime_get_32();
    if(key_code == 1/*KEY_POWER*/ && key_type == ((uint32_t)0x30000)/*KEY_TYPE_LONG_DOWN*/) {
        evt.type = UI_EVT_KEY_LONG_PRESS;
        evt.param = 0;
        ui_sm_handle_event(&evt);
    }
}
