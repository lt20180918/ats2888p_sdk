# Copyright (c) 2024 Actions Semiconductor Co., Ltd
#
# SPDX-License-Identifier: Apache-2.0

set_property(GLOBAL PROPERTY CSTD gnu11)
set(CONFIG_ACTDBG_OSAL "zephyr")
include (${CMAKE_CURRENT_LIST_DIR}/../actdbg.cmake)
zephyr_include_directories(${actdbg_incs})

if (CONFIG_ACTDBG)

if (CONFIG_ACTLOG2)
zephyr_linker_sources(SECTIONS actdbg_log_rom.ld)
if (CONFIG_ACTLOG_LOG_FRONT_COMPACT)
zephyr_linker_sources(SECTIONS actdbg_log_compact.ld)
endif()
endif()


zephyr_library()
zephyr_library_sources(${actdbg_srcs})

endif()

