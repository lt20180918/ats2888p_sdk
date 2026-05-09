#
# Copyright (c) 2020 Actions Semiconductor
#
# SPDX-License-Identifier: LicenseRef-BSD-5-Clause-Actions
#

zephyr_sources_ifdef(CONFIG_THREAD_TIMER thread_timer.c)
#zephyr_sources_ifdef(CONFIG_THREAD_TIMER thread_timer_origin.c)
