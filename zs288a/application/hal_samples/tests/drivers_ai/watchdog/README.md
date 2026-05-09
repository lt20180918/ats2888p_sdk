# Watchdog Driver Test Directory

## 对应文档
ZS313AH_G12_WATCHDOG驱动测试需求文档_V1.0.docm

## 测试文件
- test_watchdog_acts.c - Watchdog 驱动测试用例

## 测试用例说明

### P0 测试用例（核心功能）
1. **test_watchdog_init** - 看门狗设备初始化测试
2. **test_watchdog_install_timeout** - 超时配置安装测试
3. **test_watchdog_setup** - 看门狗启用测试
4. **test_watchdog_feed** - 喂狗功能测试
5. **test_watchdog_disable** - 看门狗禁用测试

### P1 测试用例（重要功能）
1. **test_watchdog_timeout_values** - 不同超时值配置测试
2. **test_watchdog_invalid_params** - 无效参数处理测试
3. **test_watchdog_callback** - 回调函数（中断模式）测试

## 编译方法
1. 确保 `application\hal_samples\build\.build_config` 文件内容与 watchdog 路径匹配：
   ```
   BOARD=hal_tcc2700a_dvb_nor
   APPLICATION=tests
   SUB_APP=drivers_ai\watchdog
   APP_CONF=
   ```
2. 执行命令：`./build.cmd -o`
3. 编译成功后，`outdir\hal_tcc2700a_dvb_nor\zephyr\zephyr.bin` 为生成的固件

## 驱动 API
- `wdt_setup()` - 设置并启用看门狗
- `wdt_disable()` - 禁用看门狗
- `wdt_install_timeout()` - 安装超时配置
- `wdt_feed()` - 喂狗（重置计数器）
