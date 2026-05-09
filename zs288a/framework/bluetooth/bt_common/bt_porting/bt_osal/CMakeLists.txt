#
# Copyright (c) 2024 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

#default os is zephyr
if (1)
  add_subdirectory(zephyr)
elseif (CONFIG_OS_FREERTOS)
  add_subdirectory(freertos)
elseif (CONFIG_OS_RTTHREAD)
  add_subdirectory(rtthread)
endif ()

