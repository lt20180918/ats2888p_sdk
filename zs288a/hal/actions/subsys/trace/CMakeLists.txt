#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_include_directories(.)

#zephyr_sources_ifdef(CONFIG_ACTIONS_PRINTK_DMA cbuf.c printk_dma.c)
if(CONFIG_ACTIONS_PRINTK_DMA)
if(CONFIG_SOC_EAGLE) 
zephyr_sources(cbuf.c printk_dma_brom.c)
else()
zephyr_sources(cbuf.c printk_dma.c)
endif()
elseif(CONFIG_TOOL_UART_SPECIAL)
zephyr_sources(cbuf.c)
else()
endif()

zephyr_sources_ifdef(CONFIG_PRINTK printk_acts.c)
zephyr_sources_ifdef(CONFIG_KERNEL_SHOW_STACK show_thread.c)

if(CONFIG_SOC_FALCON) 
zephyr_sources_ifdef(CONFIG_ACTIONS_ARM_MPU falcon_mpu_arm.c)
else() 
zephyr_sources_ifdef(CONFIG_ACTIONS_ARM_MPU act_mpu_arm.c)
endif()


