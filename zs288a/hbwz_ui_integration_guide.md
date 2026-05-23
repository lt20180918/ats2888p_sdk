# hbwz_ui 集成与拓展指南

本文档旨在说明如何将跨平台UI框架 [hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56) 集成至 `ats2888p_sdk`，并提供未来业务扩展的指引。

## 1. 集成架构概述

[hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56) 是一个平台无关的状态机 UI 框架。在 `ats2888p_sdk` 中，我们以“中间件”的形式接入：
- **框架存放位置**: `src/main/hbwz_ui/` 目录下（包含 [ui_state_machine.c](file:///e:/Works/Code/hbwz_ui/Common/ui_state_machine.c), [cmd_parser.c](file:///e:/Works/Code/hbwz_ui/Common/cmd_parser.c), [common_defs.h](file:///e:/Works/Code/hbwz_ui/Include/common_defs.h)）。
- **平台适配层**: [src/main/hbwz_ui/hbwz_ui_port.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c)，负责将 UI 的动作要求（如：点亮LED、播放提示音、系统重启）翻译为 SDK 的实际系统 API 调用。
- **系统挂载点**: 在 [main.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/main.c) 的开机初始化阶段（[_scene_power_on](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/main.c#348-358)）调用了 [hbwz_ui_init()](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56)。

## 2. 核心适配文件 ([hbwz_ui_port.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c))

该文件对平台接口 `ui_platform_ops_t` 进行了实例化。当前已实现了部分基础功能：

```c
static void m_power_off(void) {
    system_power_reboot(0); // 利用 SDK 原生 API 关机/重启
}
static uint32_t m_get_tick_ms(void) {
    return os_uptime_get_32(); // 适配 Zephyr 系统时钟
}
// 更多功能留待扩展...
```

## 3. 后续扩展指南

当需要在项目中开发新的 UI 功能或适配新的按键行为时，请按照以下三个步骤进行扩展：

### 步骤一：在 [hbwz_ui_port.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c) 中完善底层动作（Output）

如果 [hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56) 推算出了一个状态变化需要给用户视觉/听觉反馈（如：蓝牙进入配对状态需要蓝色LED快闪），你需要：
1. 找到 [hbwz_ui_port.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c) 中的对应的回调函数，例如 [m_led_set(led_color_t color, led_mode_t mode)](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#5-6)。
2. 引入 SDK 的 LED 或段码屏 API（参考 [ui_event_process.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/ui_process/ui_event_process.c)），将其映射到引脚控制：
   ```c
   static void m_led_set(led_color_t color, led_mode_t mode) {
       // 伪代码: 当传入 LED_COLOR_BLUE + LED_MODE_BLINK 时
       // 调用 SDK 的 pwm_fixed_ctrl_t 或 led_display 接口进行实际控制
   }
   ```

### 步骤二：在 [key_process.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/input_process/key_process.c) 中注入输入事件（Input）

当用户按下一个物流按键时，SDK 的 [key_process.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/input_process/key_process.c) 会捕捉到 `key_code` 和 `key_type`。你需要将这个原始事件投递给 [hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56)。
1. 在 [hbwz_ui_port.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c) 中定义好了发送事件的包裹函数，如 [hbwz_ui_feed_event](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#57-68)。
2. 修改 [key_process.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/input_process/key_process.c)（或 [input_event_process.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/input_process/input_event_process.c)），注入此函数：
   ```c
   #include "hbwz_ui/hbwz_ui_port.h"

   int key_value_map(u16_t key_code, u32_t key_type) {
       // 1. 同步给跨平台UI框架
       hbwz_ui_feed_event(key_code, key_type);
       
       // 2. 原本的 SDK 逻辑（根据阶段性解耦需要，旧逻辑可逐步删除）
       // ...
   }
   ```

### 步骤三：翻译底层事件为标准 UI 事件 (`ui_event_t`)

在 [hbwz_ui_feed_event](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#57-68) 内部，需要将 SDK 体系特定的键值，翻译为 [hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56) 定义的共识事件（如 `UI_EVT_KEY_SHORT_PRESS`），并驱动状态机：

```c
void hbwz_ui_feed_event(uint32_t key_code, uint32_t key_type) {
    ui_event_t evt;
    evt.timestamp = os_uptime_get_32();
    
    // 映射电源长按
    if(key_code == KEY_POWER && key_type == KEY_TYPE_LONG_DOWN) {
        evt.type = UI_EVT_KEY_LONG_PRESS;
        ui_sm_handle_event(&evt);
    }
    // 映射播放键短按
    else if(key_code == KEY_PLAY && key_type == KEY_TYPE_SHORT_UP) {
        evt.type = UI_EVT_KEY_BT_SHORT_PRESS; // 视需求映射
        ui_sm_handle_event(&evt);
    }
}
```

## 4. 常见问题排查与注意事项

1. **时序与同步屏蔽**
   - ats2888p 为 TWS 平台，左右耳具有严格同步要求。注入 [hbwz_ui_feed_event](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#57-68) 的位置应当是已经过 SDK 原生 `tws_sync_control(&msg)` 同步放行的消息里，而非底层 ISR 直接注入，以防左右耳状态分裂。
   
2. **多源状态同步**
   - [hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56) 内建了如播放、暂停、待机状态。但底层 `btplayer_get_state()` 会因为连接意外断开而发生自行转变。必须设立监控器或拦截系统消息（如 `MSG_SYS_EVENT`），在发生连接异常时人为构造一条 `ui_event_t`（如断开事件）推送给 `ui_sm_handle_event`，以对齐本框架内保存的虚假状态。

3. **头文件依赖**
   - 确保 [hbwz_ui](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c#53-56) 的任何 [.c](file:///e:/Works/Code/hbwz_ui/Common/cmd_parser.c) 文件都绝对不要包含任何 `<zephyr.h>` 或 `<app_manager.h>` 等 Actions 私有文件，所有与系统的互动全部通过 [hbwz_ui_port.c](file:///e:/Works/Code/ats2888p_sdk/zs288a/application/bt_speaker/src/main/hbwz_ui/hbwz_ui_port.c) 转接，以保持绝对的跨平台可移植性。
