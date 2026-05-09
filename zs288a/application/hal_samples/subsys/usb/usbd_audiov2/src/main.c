/*
 * Copyright (c) 2024, Actions
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/shell/shell.h>
#include "usbd_core.h"
#include "usbd_audio.h"
#include "sine_wave.h"

#define USB_REG_BASE DT_REG_ADDR(DT_NODELABEL(usb))

#define USBD_VID           0x10D6
#define USBD_PID           0xffff
#define USBD_MAX_POWER     100
#define USBD_LANGID_STRING 1033

#ifdef CONFIG_USB_HS
#define EP_INTERVAL              0x01
// iso intrrupt callback interval.
#define CONFIG_ISO_INTR_INTERVAL (0x04)
#else
#define EP_INTERVAL              0x01
#define CONFIG_ISO_INTR_INTERVAL (0x01)
#endif

// ============================================================================
// USB Audio 2.0 Channel Mask
// ============================================================================
#define AUDIO_CHANNEL_FL    (1 << 0)   // Front Left
#define AUDIO_CHANNEL_FR    (1 << 1)   // Front Right
#define AUDIO_CHANNEL_FC    (1 << 2)   // Front Center
#define AUDIO_CHANNEL_LFE   (1 << 3)   // Low Frequency Effects
#define AUDIO_CHANNEL_BL    (1 << 4)   // Back Left / Rear Left
#define AUDIO_CHANNEL_BR    (1 << 5)   // Back Right / Rear Right
#define AUDIO_CHANNEL_FLC   (1 << 6)   // Front Left of Center
#define AUDIO_CHANNEL_FRC   (1 << 7)   // Front Right of Center
#define AUDIO_CHANNEL_BC    (1 << 8)   // Back Center / Rear Center
#define AUDIO_CHANNEL_SL    (1 << 9)   // Side Left
#define AUDIO_CHANNEL_SR    (1 << 10)  // Side Right

#define CH_CONFIG_MONO        0x00000004  // FC
#define CH_CONFIG_STEREO      0x00000003  // FL + FR
#define CH_CONFIG_2_1         0x0000000B  // FL + FR + LFE
#define CH_CONFIG_3_0         0x00000007  // FL + FR + FC
#define CH_CONFIG_3_1         0x0000000F  // FL + FR + FC + LFE
#define CH_CONFIG_QUAD        0x00000033  // FL + FR + BL + BR
#define CH_CONFIG_4_1         0x0000003B  // FL + FR + LFE + BL + BR
#define CH_CONFIG_5_0         0x00000607  // FL + FR + FC + SL + SR
#define CH_CONFIG_5_1         0x0000060F  // FL + FR + FC + LFE + SL + SR
#define CH_CONFIG_6_1         0x0000070F  // FL + FR + FC + LFE + BC + SL + SR
#define CH_CONFIG_7_1         0x0000063F  // FL + FR + FC + LFE + BL + BR + SL + SR

#if CONFIG_ISO_INTR_INTERVAL < EP_INTERVAL
#error "CONFIG_ISO_INTR_INTERVAL cannot be less than EP_INTERVAL!"
#endif

#define AUDIO_OUT_EP   0x02
#define AUDIO_FB_IN_EP 0x82
#define AUDIO_IN_EP    0x81
#define AUDIO_INT_EP   0x84

#define AUDIO_OUT_CLOCK_ID 0x01
#define AUDIO_OUT_FU_ID    0x03
#define AUDIO_IN_CLOCK_ID  0x05
#define AUDIO_IN_FU_ID     0x07

#define MAX_MIC_FREQ 48000

#ifdef CONFIG_USB_HS
#define MAX_SPK_FREQ 192000
#else
#define MAX_SPK_FREQ 48000
#endif

#define MIC_SAMPLE_BITS   32
#define SPEAK_SAMPLE_BITS 32

// #define MIC_SAMPLE_FLOAT_FMT 1

#define BMCONTROL (AUDIO_V2_FU_CONTROL_MUTE | AUDIO_V2_FU_CONTROL_VOLUME)
// #define BMCONTROL    (AUDIO_V2_FU_CONTROL_UNDEF)

#define IN_CHANNEL_NUM 2
#define OUT_CHANNEL_NUM 8

#if OUT_CHANNEL_NUM == 1
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_MONO       // 0x00000004 (FC)
#elif OUT_CHANNEL_NUM == 2
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_STEREO     // 0x00000003 (FL + FR)
#elif OUT_CHANNEL_NUM == 3
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_3_0        // 0x00000007 (FL + FR + FC)
#elif OUT_CHANNEL_NUM == 4
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_QUAD       // 0x00000033 (FL + FR + BL + BR)
#elif OUT_CHANNEL_NUM == 5
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_5_0        // 0x00000607 (FL + FR + FC + SL + SR)
#elif OUT_CHANNEL_NUM == 6
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_5_1        // 0x0000060F (FL + FR + FC + LFE + SL + SR)
#elif OUT_CHANNEL_NUM == 7
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_6_1        // 0x0000070F (FL + FR + FC + LFE + BC + SL + SR)
#elif OUT_CHANNEL_NUM == 8
#define OUTPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                        DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define OUTPUT_CH_ENABLE CH_CONFIG_7_1        // 0x0000063F (FL + FR + FC + LFE + BL + BR + SL + SR)
#endif


#if IN_CHANNEL_NUM == 1
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x00000001  // bit 0: 通道1
#elif IN_CHANNEL_NUM == 2
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x00000003  // bit 0,1: 通道1,2
#elif IN_CHANNEL_NUM == 3
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x00000007  // bit 0,1,2: 通道1,2,3
#elif IN_CHANNEL_NUM == 4
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000000F  // bit 0,1,2,3: 通道1,2,3,4
#elif IN_CHANNEL_NUM == 5
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000001F  // bit 0-4: 通道1-5
#elif IN_CHANNEL_NUM == 6
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000003F  // bit 0-5: 通道1-6
#elif IN_CHANNEL_NUM == 7
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x0000007F  // bit 0-6: 通道1-7
#elif IN_CHANNEL_NUM == 8
#define INPUT_CTRL      DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL), \
                       DBVAL(BMCONTROL), DBVAL(BMCONTROL), DBVAL(BMCONTROL)
#define INPUT_CH_ENABLE 0x000000FF  // bit 0-7: 通道1-8
#endif

#ifdef CONFIG_USB_HS
/* 高速模式 - 8000微帧/秒 */
#define AUDIO_IN_PACKET(bits)                                                                      \
    ((((MAX_MIC_FREQ * (bits >> 3) * IN_CHANNEL_NUM) + 7999) << (EP_INTERVAL - 1)) / 8000)
#else
/* 全速模式 - 1000帧/秒 */
#define AUDIO_IN_PACKET(bits) ((((MAX_MIC_FREQ * (bits >> 3) * IN_CHANNEL_NUM) + 999) / 1000)
#endif

#ifdef CONFIG_USB_HS
/* 高速模式 - 8000微帧/秒 */
#define AUDIO_OUT_PACKET(bits)                                                                     \
    ((((MAX_SPK_FREQ * (bits >> 3) * OUT_CHANNEL_NUM) + 7999) << (EP_INTERVAL - 1)) / 8000)
#else
/* 全速模式 - 1000帧/秒 */
#define AUDIO_OUT_PACKET(bits) (((MAX_SPK_FREQ * (bits >> 3) * OUT_CHANNEL_NUM) + 999) / 1000)
#endif

#define MAX_SYNC_PACKET_SIZE 1024 // USB高速同步端点最大负载

// 向上取整除法宏
#define CEIL_DIV(a, b) (((a) + (b) - 1) / (b))

// 计算需要的包数
#define CALC_PACKET_COUNT(total_size) CEIL_DIV(total_size, MAX_SYNC_PACKET_SIZE)

// 计算每包大小
#define CALC_PACKET_SIZE(total_size, mult) CEIL_DIV(total_size, mult)

#if 1
// #ifdef CONFIG_USB_AUDIO_FEEDBACK
//  输入端点最大包大小宏
#define AUDIO_IN_MPS(bits)                                                                         \
    ((AUDIO_IN_PACKET(bits) + IN_CHANNEL_NUM * ((bits >> 3))) <= MAX_SYNC_PACKET_SIZE              \
         ? (AUDIO_IN_PACKET(bits) + IN_CHANNEL_NUM * ((bits >> 3)))                                \
         : ((CALC_PACKET_SIZE(                                                                     \
                AUDIO_IN_PACKET(bits) + IN_CHANNEL_NUM * ((bits >> 3)),                            \
                CALC_PACKET_COUNT(AUDIO_IN_PACKET(bits) + IN_CHANNEL_NUM * ((bits >> 3))))) |      \
            ((CALC_PACKET_COUNT(AUDIO_IN_PACKET(bits) + IN_CHANNEL_NUM * ((bits >> 3))) - 1)       \
             << 11)))
#else
#define AUDIO_IN_MPS(bits)                                                                         \
    ((AUDIO_IN_PACKET(bits)) <= MAX_SYNC_PACKET_SIZE                                               \
         ? (AUDIO_IN_PACKET(bits))                                                                 \
         : ((CALC_PACKET_SIZE(AUDIO_IN_PACKET(bits), CALC_PACKET_COUNT(AUDIO_IN_PACKET(bits)))) |  \
            ((CALC_PACKET_COUNT(AUDIO_IN_PACKET(bits)) - 1) << 11)))
#endif

#if 1
// 输出端点最大包大小宏
#define AUDIO_OUT_MPS(bits)                                                                        \
    ((AUDIO_OUT_PACKET(bits) + OUT_CHANNEL_NUM * ((bits >> 3))) <= MAX_SYNC_PACKET_SIZE            \
         ? (AUDIO_OUT_PACKET(bits) + OUT_CHANNEL_NUM * ((bits >> 3)))                              \
         : ((CALC_PACKET_SIZE(                                                                     \
                AUDIO_OUT_PACKET(bits) + OUT_CHANNEL_NUM * ((bits >> 3)),                          \
                CALC_PACKET_COUNT(AUDIO_OUT_PACKET(bits) + OUT_CHANNEL_NUM * ((bits >> 3))))) |    \
            ((CALC_PACKET_COUNT(AUDIO_OUT_PACKET(bits) + OUT_CHANNEL_NUM * ((bits >> 3))) - 1)     \
             << 11)))
#else
// 输出端点最大包大小宏（无反馈）
#define AUDIO_OUT_MPS(bits)                                                                        \
    ((AUDIO_OUT_PACKET(bits)) <= MAX_SYNC_PACKET_SIZE                                              \
         ? (AUDIO_OUT_PACKET(bits))                                                                \
         : ((CALC_PACKET_SIZE(AUDIO_OUT_PACKET(bits),                                              \
                              CALC_PACKET_COUNT(AUDIO_OUT_PACKET(bits)))) |                        \
            ((CALC_PACKET_COUNT(AUDIO_OUT_PACKET(bits)) - 1) << 11)))
#endif

#define USB_AUDIO_CONFIG_DESC_SIZ                                                                  \
    (9 + AUDIO_V2_AC_DESCRIPTOR_INIT_LEN + 0x7 + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +            \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(OUT_CHANNEL_NUM) +                                       \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +              \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(IN_CHANNEL_NUM) +                                        \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_V2_AS_FEEDBACK_DESCRIPTOR_INIT_LEN + 53 * 2 + \
     AUDIO_V2_AS_DESCRIPTOR_INIT_LEN + 46 * 2)

#define AUDIO_AC_SIZ                                                                               \
    (AUDIO_V2_SIZEOF_AC_HEADER_DESC + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +                       \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(OUT_CHANNEL_NUM) +                                       \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC + AUDIO_V2_SIZEOF_AC_CLOCK_SOURCE_DESC +              \
     AUDIO_V2_SIZEOF_AC_INPUT_TERMINAL_DESC +                                                      \
     AUDIO_V2_SIZEOF_AC_FEATURE_UNIT_DESC(IN_CHANNEL_NUM) +                                        \
     AUDIO_V2_SIZEOF_AC_OUTPUT_TERMINAL_DESC)

#define WAVE_SIMPLE_COUNT (12)

typedef struct audio_config {
    uint32_t pack_size;
    uint32_t sample_rate;
    uint8_t sample_bits;
    uint8_t chan_num;
    uint8_t buff_interval;
} audio_config_t;

audio_config_t mic_config[3] = {{
                                    .pack_size = AUDIO_IN_PACKET(32),
                                    .sample_rate = MAX_MIC_FREQ,
                                    .sample_bits = 32,
                                    .chan_num = IN_CHANNEL_NUM,
                                    .buff_interval = 1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL),
                                },
                                {
                                    .pack_size = AUDIO_IN_PACKET(24),
                                    .sample_rate = MAX_MIC_FREQ,
                                    .sample_bits = 24,
                                    .chan_num = IN_CHANNEL_NUM,
                                    .buff_interval = 1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL),
                                },
                                {
                                    .pack_size = AUDIO_IN_PACKET(16),
                                    .sample_rate = MAX_MIC_FREQ,
                                    .sample_bits = 16,
                                    .chan_num = IN_CHANNEL_NUM,
                                    .buff_interval = 1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL),
                                }};

audio_config_t spk_config[3] = {
    {
        .pack_size = AUDIO_OUT_PACKET(16),
        .sample_rate = MAX_SPK_FREQ,
        .sample_bits = 16,
        .chan_num = OUT_CHANNEL_NUM,
        .buff_interval = 1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL),
    },
    {
        .pack_size = AUDIO_OUT_PACKET(24),
        .sample_rate = MAX_SPK_FREQ,
        .sample_bits = 24,
        .chan_num = OUT_CHANNEL_NUM,
        .buff_interval = 1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL),
    },
    {
        .pack_size = AUDIO_OUT_PACKET(32),
        .sample_rate = MAX_SPK_FREQ,
        .sample_bits = 32,
        .chan_num = OUT_CHANNEL_NUM,
        .buff_interval = 1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL),
    },
};

static uint32_t cur_spk_setting = 0;
static uint32_t cur_mic_setting = 0;

struct sine_wave wave;

static const uint8_t device_descriptor[] = {
    USB_DEVICE_DESCRIPTOR_INIT(USB_2_0, 0xEF, 0x02, 0x01, USBD_VID, USBD_PID, 0x0100, 0x01)};

static uint8_t config_descriptor[] = {
    USB_CONFIG_DESCRIPTOR_INIT(USB_AUDIO_CONFIG_DESC_SIZ, 0x03, 0x01, USB_CONFIG_BUS_POWERED,
                               USBD_MAX_POWER),

    AUDIO_V2_AC_INTERRUPT_DESCRIPTOR_INIT(0x00, 0x03, AUDIO_AC_SIZ, AUDIO_CATEGORY_UNDEF, 0x00,
                                          0x00),
    AUDIO_V2_AC_CLOCK_SOURCE_DESCRIPTOR_INIT(0x01, 0x03, 0x03),
    AUDIO_V2_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x02, AUDIO_TERMINAL_STREAMING, 0x01,
                                               OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE, 0x0000),
    AUDIO_V2_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x03, 0x02, OUTPUT_CTRL),
    AUDIO_V2_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x04, AUDIO_OUTTERM_SPEAKER, 0x03, 0x01, 0x0000),
    AUDIO_V2_AC_CLOCK_SOURCE_DESCRIPTOR_INIT(0x05, 0x03, 0x03),
    AUDIO_V2_AC_INPUT_TERMINAL_DESCRIPTOR_INIT(0x06, AUDIO_INTERM_MIC, 0x05, IN_CHANNEL_NUM,
                                               INPUT_CH_ENABLE, 0x0000),
    AUDIO_V2_AC_FEATURE_UNIT_DESCRIPTOR_INIT(0x07, 0x06, INPUT_CTRL),
    AUDIO_V2_AC_OUTPUT_TERMINAL_DESCRIPTOR_INIT(0x08, AUDIO_TERMINAL_STREAMING, 0x07, 0x05, 0x0000),
    AUDIO_V2_AC_INTERRUPT_EP_INIT(AUDIO_INT_EP, 0x05),

    AUDIO_V2_AS_FEEDBACK_DESCRIPTOR_INIT(0x01, 0x02, OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE, 2, 16,
                                         AUDIO_OUT_EP, AUDIO_OUT_MPS(16), EP_INTERVAL,
                                         AUDIO_FB_IN_EP),
    AUDIO_V2_AS_FEEDBACK_DESCRIPTOR_ALT_SETTING(0x01, 0x02, 0x02, OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE,
                                                3, 24, AUDIO_OUT_EP, AUDIO_OUT_MPS(24), EP_INTERVAL,
                                                AUDIO_FB_IN_EP),
    AUDIO_V2_AS_FEEDBACK_DESCRIPTOR_ALT_SETTING(0x01, 0x03, 0x02, OUT_CHANNEL_NUM, OUTPUT_CH_ENABLE,
                                                4, 32, AUDIO_OUT_EP, AUDIO_OUT_MPS(32), EP_INTERVAL,
                                                AUDIO_FB_IN_EP),

    AUDIO_V2_AS_DESCRIPTOR_INIT(0x02, 0x08, IN_CHANNEL_NUM, INPUT_CH_ENABLE, 4, 32, AUDIO_IN_EP,
                                0x09, AUDIO_IN_MPS(32), EP_INTERVAL),
    AUDIO_V2_AS_DESCRIPTOR_ALT_SETTING(0x02, 0x02, 0x08, IN_CHANNEL_NUM, INPUT_CH_ENABLE, 3, 24,
                                       AUDIO_IN_EP, 0x09, AUDIO_IN_MPS(24), EP_INTERVAL),
    AUDIO_V2_AS_DESCRIPTOR_ALT_SETTING(0x02, 0x03, 0x08, IN_CHANNEL_NUM, INPUT_CH_ENABLE, 2, 16,
                                       AUDIO_IN_EP, 0x09, AUDIO_IN_MPS(16), EP_INTERVAL),
};

// struct audio_v2_as_feedback_alt_setting *spk_alt_setting = (void
// *)&config_descriptor[USB_AUDIO_SPEAK_ALT_SETTING_OFFSET]; struct audio_v2_as_alt_setting
// *mic_alt_setting = (void *)&config_descriptor[USB_AUDIO_MIC_ALT_SETTING_OFFSET];

static const uint8_t device_quality_descriptor[] = {
    ///////////////////////////////////////
    /// device qualifier descriptor
    ///////////////////////////////////////
    0x0a, USB_DESCRIPTOR_TYPE_DEVICE_QUALIFIER, 0x00, 0x02, 0x02, 0x02, 0x01, 0x40, 0x01, 0x00,
};

static const char *string_descriptors[] = {
    (const char[]){0x09, 0x04}, /* Langid */
    "Actions",                  /* Manufacturer */
    "UAC 2.0 DEMO",             /* Product */
    "2022123456",               /* Serial Number */
};

static inline void update_audio_packsize(struct audio_config *config, uint32_t sample_rate,
                                         uint32_t frame_div, bool has_feedback)
{
    config->sample_rate = sample_rate;
    config->pack_size =
        ((uint32_t)(((config->sample_rate / 100) * (config->sample_bits >> 3) * config->chan_num) /
                    (frame_div / 100))
         << (EP_INTERVAL - 1));

    if (has_feedback) {
        config->pack_size += (config->sample_bits >> 3) * config->chan_num;
    }
}
/**
 * @brief 计算音频输入端点最大包大小
 * @return 计算得到的最大包大小 (包含mult和size信息)
 */
static inline uint32_t calc_audio_iso_mps(uint32_t total_size)
{

    if (total_size <= MAX_SYNC_PACKET_SIZE) {
        return total_size;
    } else {
        uint32_t count = CALC_PACKET_COUNT(total_size);
        uint32_t size = CALC_PACKET_SIZE(total_size, count);
        return size | ((count - 1) << 11);
    }
}

static const uint8_t *device_descriptor_callback(uint8_t speed)
{
    return device_descriptor;
}

static const uint8_t *config_descriptor_callback(uint8_t speed)
{
    return config_descriptor;
}

static const uint8_t *device_quality_descriptor_callback(uint8_t speed)
{
    return device_quality_descriptor;
}

static const char *string_descriptor_callback(uint8_t speed, uint8_t index)
{
    if (index > 3) {
        return NULL;
    }
    return string_descriptors[index];
}

static const uint8_t *other_speed_descriptor_callback(uint8_t speed)
{
    return NULL;
}

const struct usb_descriptor audiov2_descriptor = {
    .device_descriptor_callback = device_descriptor_callback,
    .config_descriptor_callback = config_descriptor_callback,
    .device_quality_descriptor_callback = device_quality_descriptor_callback,
    .string_descriptor_callback = string_descriptor_callback,
    .other_speed_descriptor_callback = other_speed_descriptor_callback};

static const uint8_t speaker_default_sampling_freq_table[] = {
#ifdef CONFIG_USB_HS
    AUDIO_SAMPLE_FREQ_NUM(7),
#else
    AUDIO_SAMPLE_FREQ_NUM(4),
#endif
    AUDIO_SAMPLE_FREQ_4B(16000),  AUDIO_SAMPLE_FREQ_4B(16000),  AUDIO_SAMPLE_FREQ_4B(0x00),
    AUDIO_SAMPLE_FREQ_4B(32000),  AUDIO_SAMPLE_FREQ_4B(32000),  AUDIO_SAMPLE_FREQ_4B(0x00),
    AUDIO_SAMPLE_FREQ_4B(44100),  AUDIO_SAMPLE_FREQ_4B(44100),  AUDIO_SAMPLE_FREQ_4B(0x00),
    AUDIO_SAMPLE_FREQ_4B(48000),  AUDIO_SAMPLE_FREQ_4B(48000),  AUDIO_SAMPLE_FREQ_4B(0x00),
#ifdef CONFIG_USB_HS
    AUDIO_SAMPLE_FREQ_4B(96000),  AUDIO_SAMPLE_FREQ_4B(96000),  AUDIO_SAMPLE_FREQ_4B(0x00),
    AUDIO_SAMPLE_FREQ_4B(192000), AUDIO_SAMPLE_FREQ_4B(192000), AUDIO_SAMPLE_FREQ_4B(0x00),
    AUDIO_SAMPLE_FREQ_4B(384000), AUDIO_SAMPLE_FREQ_4B(384000), AUDIO_SAMPLE_FREQ_4B(0x00),
#endif
};

static const uint8_t mic_default_sampling_freq_table[] = {
#if (IN_CHANNEL_NUM <= 2)
    AUDIO_SAMPLE_FREQ_NUM(2),           AUDIO_SAMPLE_FREQ_4B(16000),
    AUDIO_SAMPLE_FREQ_4B(16000),        AUDIO_SAMPLE_FREQ_4B(0x00),
#else
    AUDIO_SAMPLE_FREQ_NUM(1),
#endif
    AUDIO_SAMPLE_FREQ_4B(MAX_MIC_FREQ), AUDIO_SAMPLE_FREQ_4B(MAX_MIC_FREQ),
    AUDIO_SAMPLE_FREQ_4B(0x00),
};

USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t
    read_buffer[AUDIO_OUT_MPS(32) * (1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL))];
USB_NOCACHE_RAM_SECTION USB_MEM_ALIGNX uint8_t
    write_buffer[AUDIO_IN_MPS(32) * (1 << (CONFIG_ISO_INTR_INTERVAL - EP_INTERVAL))];

volatile bool tx_flag = 0;
volatile bool rx_flag = 0;

static void usbd_event_handler(uint8_t busid, uint8_t event)
{
    switch (event) {
    case USBD_EVENT_RESET:
        break;
    case USBD_EVENT_CONNECTED:
        break;
    case USBD_EVENT_DISCONNECTED:
        break;
    case USBD_EVENT_RESUME:
        break;
    case USBD_EVENT_SUSPEND:
        break;
    case USBD_EVENT_CONFIGURED:
        break;
    case USBD_EVENT_SET_REMOTE_WAKEUP:
        break;
    case USBD_EVENT_CLR_REMOTE_WAKEUP:
        break;

    default:
        break;
    }
}

struct _feedback_t {
    uint32_t send_buf;
    uint32_t value;     // Feedback value for asynchronous mode (in 16.16 format).
    uint32_t min_value; // min value according to UAC2 FMT-2.0 section 2.3.1.1.
    uint32_t max_value; // max value according to UAC2 FMT-2.0 section 2.3.1.1.

    uint8_t frame_shift; // bInterval-1 in unit of frame (FS), micro-frame (HS)
    uint8_t compute_method;
    bool format_correction;
    union {
        uint8_t power_of_2; // pre-computed power of 2 shift
        float float_const;  // pre-computed float constant

        struct {
            uint32_t sample_freq;
            uint32_t mclk_freq;
        } fixed;

        struct {
            uint32_t nom_value;     // In 16.16 format
            uint32_t fifo_lvl_avg;  // In 16.16 format
            uint16_t fifo_lvl_thr;  // fifo level threshold
            uint16_t rate_const[2]; // pre-computed feedback/fifo_depth rate
        } fifo_count;
    } compute;

} feedback;

static void usbd_audio_feedback_init(uint8_t busid, uint32_t sample_rate)
{
    uint32_t frame_div = usbd_get_port_speed(busid) == USB_SPEED_HIGH ? 8000 : 1000;
    feedback.min_value = ((sample_rate - 1) / frame_div) << 16;
    feedback.max_value = ((sample_rate / frame_div) + 1) << 16;
    feedback.compute.fifo_count.fifo_lvl_thr = 128;
    feedback.compute.fifo_count.nom_value = ((sample_rate / 100) << 16) / (frame_div / 100);
    feedback.compute.fifo_count.rate_const[0] =
        (feedback.max_value - feedback.compute.fifo_count.nom_value) /
        feedback.compute.fifo_count.fifo_lvl_thr;
    feedback.compute.fifo_count.rate_const[1] =
        (feedback.compute.fifo_count.nom_value - feedback.min_value) /
        feedback.compute.fifo_count.fifo_lvl_thr;
}

static void usbd_audio_sync_fb_packet(uint8_t busid, uint8_t ep)
{
    feedback.send_buf = feedback.compute.fifo_count.nom_value;
    usbd_ep_start_write(busid, AUDIO_FB_IN_EP, (void *)&feedback.send_buf, 4);
}

static void mic_fill_sine_wave(struct audio_config *conf, uint8_t *buff)
{
    uint32_t bit_type = conf->sample_bits >> 3;
    uint32_t sample_count = conf->buff_interval * conf->pack_size / conf->chan_num / bit_type;
    sine_wave_fill_samples(&wave, buff, sample_count, bit_type, conf->chan_num);
}

static uint64_t rev_nbytes = 0;
void usbd_audio_iso_out_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // USB_LOG_RAW("actual out len:%d\r\n", nbytes);
    rev_nbytes += nbytes;
    usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer,
                       spk_config[cur_spk_setting].pack_size *
                           spk_config[cur_spk_setting].buff_interval);
    // usbd_audio_sync_fb_packet(busid, ep);
}

void usbd_audio_iso_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    if (tx_flag) {
        // usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer,
        // mic_config[cur_mic_setting].pack_size); mic_fill_sine_wave(&mic_config[cur_mic_setting]
        // ,(void *)write_buffer);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer,
                            mic_config[cur_mic_setting].pack_size *
                                mic_config[cur_mic_setting].buff_interval);
    }
}

void usbd_audio_int_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    USB_LOG_RAW("Report interrupt message data done.\r\n");
}

void usbd_audio_iso_fb_in_callback(uint8_t busid, uint8_t ep, uint32_t nbytes)
{
    // USB_LOG_RAW("fb_in\r\n");
    usbd_audio_sync_fb_packet(busid, ep);
}

static struct usbd_endpoint audio_out_ep = {.ep_cb = usbd_audio_iso_out_callback,
                                            .ep_addr = AUDIO_OUT_EP};

static struct usbd_endpoint audio_in_ep = {.ep_cb = usbd_audio_iso_in_callback,
                                           .ep_addr = AUDIO_IN_EP};

static struct usbd_endpoint audio_int_ep = {.ep_cb = usbd_audio_int_callback,
                                            .ep_addr = AUDIO_INT_EP};

static struct usbd_endpoint audio_fb_in_ep = {.ep_cb = usbd_audio_iso_fb_in_callback,
                                              .ep_addr = AUDIO_FB_IN_EP};

struct usbd_interface intf0;
struct usbd_interface intf1;
struct usbd_interface intf2;

struct audio_entity_info audio_entity_table[] = {
    {.bEntityId = AUDIO_OUT_CLOCK_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_CLOCK_SOURCE,
     .ep = AUDIO_OUT_EP},
    {.bEntityId = AUDIO_OUT_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_OUT_EP},
    {.bEntityId = AUDIO_IN_CLOCK_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_CLOCK_SOURCE,
     .ep = AUDIO_IN_EP},
    {.bEntityId = AUDIO_IN_FU_ID,
     .bDescriptorSubtype = AUDIO_CONTROL_FEATURE_UNIT,
     .ep = AUDIO_IN_EP},
};

void audio_v2_init(uint8_t busid, uintptr_t reg_base)
{

    // for (int i = 0; i < AUDIO_IN_PACKET(32); i++) {
    //     // memset(write_buffer, 'a', AUDIO_IN_PACKET);
    //     write_buffer[i] = (i % 256) - 128;
    // }
    usbd_desc_register(busid, &audiov2_descriptor);
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf0, 0x0200, audio_entity_table, 4));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf1, 0x0200, audio_entity_table, 4));
    usbd_add_interface(busid, usbd_audio_init_intf(busid, &intf2, 0x0200, audio_entity_table, 4));
    usbd_add_endpoint(busid, &audio_in_ep);
    usbd_add_endpoint(busid, &audio_out_ep);
    usbd_add_endpoint(busid, &audio_int_ep);
    usbd_add_endpoint(busid, &audio_fb_in_ep);

    usbd_initialize(busid, reg_base, usbd_event_handler);
}

void usbd_audio_open(uint8_t busid, uint8_t intf, uint8_t alt_setting)
{
    if (intf == 1) {
        rx_flag = 1;
        cur_spk_setting = alt_setting - 1;
        usbd_audio_feedback_init(busid, spk_config->sample_rate);
        usbd_audio_sync_fb_packet(busid, 0);
        /* setup first out ep read transfer */
        usbd_ep_start_read(busid, AUDIO_OUT_EP, read_buffer,
                           spk_config[cur_spk_setting].pack_size *
                               spk_config[cur_spk_setting].buff_interval);
        USB_LOG_RAW("OPEN1, read %d bytes max\r\n", spk_config[cur_spk_setting].pack_size);
    } else {
        tx_flag = 1;
        cur_mic_setting = alt_setting - 1;
        mic_fill_sine_wave(&mic_config[cur_mic_setting], (void *)write_buffer);
        usbd_ep_start_write(busid, AUDIO_IN_EP, write_buffer,
                            mic_config[cur_mic_setting].pack_size *
                                mic_config[cur_mic_setting].buff_interval);
        USB_LOG_RAW("OPEN2, write %d bytes max\r\n", mic_config[cur_mic_setting].pack_size);
    }
}

void usbd_audio_close(uint8_t busid, uint8_t intf)
{
    if (intf == 1) {
        rx_flag = 0;
        cur_spk_setting = 0;
        USB_LOG_RAW("CLOSE1\r\n");
    } else {
        tx_flag = 0;
        cur_mic_setting = 0;
        USB_LOG_RAW("CLOSE2\r\n");
    }
}

void usbd_audio_get_sampling_freq_table(uint8_t busid, uint8_t ep, uint8_t **sampling_freq_table)
{
    if (ep == AUDIO_OUT_EP) {
        *sampling_freq_table = (uint8_t *)speaker_default_sampling_freq_table;
    } else if (ep == AUDIO_IN_EP) {
        *sampling_freq_table = (uint8_t *)mic_default_sampling_freq_table;
    } else {
    }
}

struct usb_endpoint_descriptor *
found_altsettings_ep_desc(struct usbd_interface_altsetting *intf_setting, uint8_t ep_addr)
{
    struct usb_endpoint_descriptor *ep_desc = NULL;
    struct usb_endpoint_descriptor *curr_ep_desc;
    uint8_t num_ep =
        ((struct usb_interface_descriptor *)(intf_setting->intf_desc_offset + config_descriptor))
            ->bNumEndpoints;
    for (int i = 0; i < num_ep; i++) {
        curr_ep_desc =
            (struct usb_endpoint_descriptor *)(intf_setting->ep_desc_offset[i] + config_descriptor);
        if (curr_ep_desc->bEndpointAddress == ep_addr) {
            ep_desc = curr_ep_desc;
            break;
        }
    }
    return ep_desc;
}

void usbd_audio_set_sampling_freq(uint8_t busid, uint8_t ep, uint32_t sampling_freq)
{
    audio_config_t *conf;
    uint32_t frame_div = usbd_get_port_speed(busid) == USB_SPEED_HIGH ? 8000 : 1000;
    struct usb_endpoint_descriptor *ep_desc;
    if (ep == AUDIO_OUT_EP) {
        for (int i = 0; i < 3; i++) {
            conf = &spk_config[i];
            update_audio_packsize(conf, sampling_freq, frame_div, true);
            ep_desc = found_altsettings_ep_desc(&intf1.altsetting_desc[i + 1], ep);
            ep_desc->wMaxPacketSize = calc_audio_iso_mps(conf->pack_size);
        }

    } else if (ep == AUDIO_IN_EP) {
        for (int i = 0; i < 3; i++) {
            conf = &mic_config[i];
            update_audio_packsize(conf, sampling_freq, frame_div, false);
            ep_desc = found_altsettings_ep_desc(&intf2.altsetting_desc[i + 1], ep);
            ep_desc->wMaxPacketSize =
                calc_audio_iso_mps(conf->pack_size + (conf->sample_bits >> 3) * conf->chan_num);
        }
    }
}

int main(void)
{
    uint32_t timing = 0;
    audio_v2_init(0, USB_REG_BASE);
    printk("Hello World! %s\n", CONFIG_BOARD);
    sine_wave_init(&wave);
    while (1) {
        k_msleep(1000);
        if (timing % 10 == 0) {
            printk("rev speaker data: %lld k/s\n", (rev_nbytes / 1024));
            // printk("tx mic data: %lld k/s\n", (tx_nbytes / 1024));
        }
        timing++;
        rev_nbytes = 0;
    }

    return 0;
}

typedef struct __PACKED {
    uint8_t bInfo;
    uint8_t bAttribute;
    union {
        uint16_t wValue;
        struct {
            uint8_t wValue_cn_or_mcn;
            uint8_t wValue_cs;
        };
    };
    union {
        uint16_t wIndex;
        struct {
            uint8_t wIndex_ep_or_int;
            uint8_t wIndex_entity_id;
        };
    };
} audio_interrupt_data_t;

static int g_volume = 0;
static bool g_mute = false;

USB_MEM_ALIGNX uint8_t ep_int_buf[6];
static inline void usbd_audio_status_int_report(const audio_interrupt_data_t *data)
{
    memcpy(ep_int_buf, data, 6);
    usbd_ep_start_write(0, AUDIO_INT_EP, ep_int_buf, 6U);
}

static void usbd_audio_mute_int_report()
{
    // 6.1 Interrupt Data Message
    const audio_interrupt_data_t data = {
        .bInfo = 0,                      // Class-specific interrupt, originated from an interface
        .bAttribute = AUDIO_REQUEST_CUR, // Caused by current settings
        .wValue_cn_or_mcn = 0,           // CH0: master volume
        .wValue_cs = AUDIO_FU_CONTROL_MUTE,  // mute change
        .wIndex_ep_or_int = 0,               // From the interface itself
        .wIndex_entity_id = AUDIO_OUT_FU_ID, // From feature unit
    };
    usbd_audio_status_int_report(&data);
}

static void usbd_audio_volume_int_report()
{
    // 6.1 Interrupt Data Message
    const audio_interrupt_data_t data = {
        .bInfo = 0,                      // Class-specific interrupt, originated from an interface
        .bAttribute = AUDIO_REQUEST_CUR, // Caused by current settings
        .wValue_cn_or_mcn = 0,           // CH0: master volume
        .wValue_cs = AUDIO_FU_CONTROL_VOLUME, // Volume change
        .wIndex_ep_or_int = 0,                // From the interface itself
        .wIndex_entity_id = AUDIO_OUT_FU_ID,  // From feature unit
    };
    usbd_audio_status_int_report(&data);
}

void usbd_audio_set_volume(uint8_t busid, uint8_t ep, uint8_t ch, int volume)
{
    (void)busid;
    (void)ep;
    (void)ch;
    g_volume = volume;
    usbd_audio_volume_int_report();
}

int usbd_audio_get_volume(uint8_t busid, uint8_t ep, uint8_t ch)
{
    (void)busid;
    (void)ep;
    (void)ch;

    return g_volume;
}

void usbd_audio_set_mute(uint8_t busid, uint8_t ep, uint8_t ch, bool mute)
{
    (void)busid;
    (void)ep;
    (void)ch;
    g_mute = mute;
    usbd_audio_mute_int_report();
}

bool usbd_audio_get_mute(uint8_t busid, uint8_t ep, uint8_t ch)
{
    (void)busid;
    (void)ep;
    (void)ch;

    return g_mute;
}

static int shell_uac_media_key_trl(const struct shell *shell, size_t argc, char **argv)
{
    int volume;
    ARG_UNUSED(shell);
    if (!strcmp(argv[1], "up")) {
        volume = usbd_audio_get_volume(0, AUDIO_OUT_EP, 0);
        volume += 5;
        if (volume > 255) {
            volume = 255;
        }
        usbd_audio_set_volume(0, AUDIO_OUT_EP, 0, volume);
    } else if (!strcmp(argv[1], "down")) {
        volume = usbd_audio_get_volume(0, AUDIO_OUT_EP, 0);
        volume -= 5;
        if (volume < 0) {
            volume = 0;
        }
        usbd_audio_set_volume(0, AUDIO_OUT_EP, 0, volume);
    } else if (!strcmp(argv[1], "mute")) {
        usbd_audio_set_mute(0, AUDIO_OUT_EP, 0, true);
    } else if (!strcmp(argv[1], "unmute")) {
        usbd_audio_set_mute(0, AUDIO_OUT_EP, 0, false);
    }
    return 0;
}

static void shell_mic_step_change(bool up)
{
    if (up) {
        wave.step += (int)0x10000;
        if (wave.step > POS_MAX / 2) {
            wave.step = POS_MAX / 2;
        }
    } else if (wave.step >= (int)0x20000) {
        wave.step -= (int)0x10000;
    } else {
        wave.step = (int)0x100000;
    }
    uint32_t freq = (mic_config[cur_mic_setting].sample_rate / 100) * wave.step / (POS_MAX / 100);
    printf("mic sine wave freq %dHz\r\n", freq);
}

static void shell_mic_vol_change(bool up)
{
    if (up) {
        wave.vol += 5;
    } else {
        wave.vol -= 5;
    }
    if (wave.vol > 255) {
        wave.vol = 255;
    }
    if (wave.vol < 0) {
        wave.vol = 0;
    }
    printf("mic sine wave vol %d rang[0,255]\r\n", wave.vol);
}

static int shell_mic_key_trl(const struct shell *shell, size_t argc, char **argv)
{
    ARG_UNUSED(shell);
    if (!strcmp(argv[1], "step-")) {
        shell_mic_step_change(false);
    } else if (!strcmp(argv[1], "step+")) {
        shell_mic_step_change(true);
    } else if (!strcmp(argv[1], "vol+")) {
        shell_mic_vol_change(true);
    } else if (!strcmp(argv[1], "vol-")) {
        shell_mic_vol_change(false);
    }
    return 0;
}

SHELL_STATIC_SUBCMD_SET_CREATE(
    usb_key_media, SHELL_CMD(uac, NULL, "uac media key control", shell_uac_media_key_trl),
    SHELL_CMD(sine_wave, NULL, "mic sine wave key control", shell_mic_key_trl), );

SHELL_CMD_REGISTER(key, &usb_key_media, "uac media key ctrl", NULL);