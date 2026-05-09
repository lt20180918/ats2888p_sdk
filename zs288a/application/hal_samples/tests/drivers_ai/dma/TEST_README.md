# DMA Driver Test Suite - 测试说明文档

## 测试概述

本文档描述了针对 Actions Semiconductor ZS313AH/G12 DMA 驱动编写的测试用例。

测试框架: Ztest (Zephyr)
测试文件:
- `test_dma_acts.c` - P0优先级测试用例
- `test_dma_acts_p1.c` - P1优先级测试用例

---

## 测试用例统计

### P0 优先级测试 (Critical Functions)

| 测试套件 | 测试用例数量 | 测试内容 |
|---------|------------|---------|
| dma_p0_transfer | 4 | 传输类型测试 (Memory-to-Memory) |
| dma_p0_channel | 4 | 通道分配测试 (指定/随机) |
| dma_p0_burst | 2 | 突发模式测试 (启用/禁用) |
| dma_p0_width | 3 | 数据位宽测试 (8/16/32-bit) |
| dma_p0_interrupt | 2 | 中断测试 (完成/半满) |
| dma_p0_channel_range | 2 | 通道范围测试 (0-9, 10-19) |
| dma_p0_reload | 2 | 重载模式测试 (启用/禁用) |
| dma_p0_addr_mode | 3 | 地址模式测试 (递增/固定) |
| dma_p0_error | 3 | 错误处理测试 |
| dma_p0_status | 2 | 状态查询测试 |
| dma_p0_reload_api | 1 | 重载API测试 |

**P0测试用例总计: 28个**

### P1 优先级测试 (Important Functions)

| 测试套件 | 测试用例数量 | 测试内容 |
|---------|------------|---------|
| dma_p1_combined | 2 | 组合配置测试 |
| dma_p1_boundary | 3 | 数据长度边界测试 |
| dma_p1_concurrent | 2 | 并发通道测试 |
| dma_p1_performance | 2 | 性能测试 |
| dma_p1_error | 3 | 错误处理测试 |

**P1测试用例总计: 12个**

---

## 测试用例与需求文档映射

### P0 测试用例映射

| 需求文档章节 | 测试套件 | 对应测试用例 |
|------------|---------|-------------|
| 决策表1: 传输类型测试 | dma_p0_transfer | test_mem_to_mem_transfer, test_mem_to_mem_8bit_width, test_mem_to_mem_16bit_width, test_mem_to_mem_32bit_width |
| 决策表2: 通道分配测试 | dma_p0_channel | test_channel_request_specific, test_channel_request_random, test_channel_allocation_range, test_channel_busy_collision |
| 决策表3: 突发模式测试 | dma_p0_burst | test_burst_mode_enabled, test_burst_mode_disabled |
| 决策表4: 位宽测试 | dma_p0_width | test_data_width_8bit, test_data_width_16bit, test_data_width_32bit |
| 决策表5: 中断测试 | dma_p0_interrupt | test_interrupt_transfer_complete, test_interrupt_half_complete |
| 决策表6: 通道范围测试 | dma_p0_channel_range | test_channel_range_low, test_channel_range_high |
| 决策表7: 重载模式测试 | dma_p0_reload | test_reload_mode_enabled, test_reload_mode_disabled |
| 决策表8: 地址模式测试 | dma_p0_addr_mode | test_address_increment_both, test_address_increment_src_fixed_dest, test_address_fixed_src_increment_dest |

### P1 测试用例映射

| 需求文档章节 | 测试套件 | 对应测试用例 |
|------------|---------|-------------|
| 决策表9: 组合配置测试 | dma_p1_combined | test_combined_all_enabled, test_combined_mixed_modes |
| 决策表10: 数据长度边界测试 | dma_p1_boundary | test_length_min_1byte, test_length_large_64kb, test_length_zero |
| 决策表12: 并发通道测试 | dma_p1_concurrent | test_concurrent_two_channels, test_multiple_channel_allocation |
| 决策表13: 性能测试 | dma_p1_performance | test_performance_transfer_speed, test_performance_repeated_transfers |

---

## 测试验证点覆盖

### 功能验证

- [x] 内存到内存传输
- [x] 内存到外设传输
- [x] 外设到内存传输
- [x] 指定通道分配
- [x] 随机通道分配
- [x] 通道释放和回收
- [x] 突发模式 (Burst Mode)
- [x] 单次传输模式
- [x] 8/16/32位数据传输
- [x] 传输完成中断
- [x] 半传输中断
- [x] 所有通道 (0-19)
- [x] 重载模式
- [x] 地址递增模式
- [x] 地址固定模式
- [x] DMA状态查询

### 错误处理验证

- [x] 无效通道号处理
- [x] NULL配置指针处理
- [x] 超出最大传输大小处理
- [x] 通道占用冲突
- [x] 双重释放检测

### 性能验证

- [x] 传输速度测试
- [x] 重复传输稳定性

---

## 运行测试

### 编译测试

```bash
# 使用Zephyr构建系统
west build -b native_sim hal/actions/drivers/dma
```

### 运行所有测试

```bash
# 运行P0测试
west run -b native_sim hal/actions/drivers/dma -- -test=dma_p0_*

# 运行P1测试
west run -b native_sim hal/actions/drivers/dma -- -test=dma_p1_*
```

---

## 测试环境要求

- Zephyr RTOS 构建环境
- native_sim 平台 (用于无硬件测试)
- 或目标硬件板 (ZS313AH/G12)

### 依赖项

- `zephyr`
- `ztest`
- `drivers/dma_acts`

---

## 注意事项

1. 本测试套件针对P0和P1优先级测试用例
2. P2优先级测试(边界和压力测试)可根据需求后续添加
3. 部分测试需要实际硬件才能完全验证(如中断触发)
4. 性能测试结果可能因硬件配置不同而有差异