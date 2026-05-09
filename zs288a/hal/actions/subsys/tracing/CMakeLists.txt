# SPDX-License-Identifier: Apache-2.0

add_subdirectory_ifdef(CONFIG_TRACING_USER user)

zephyr_sources_ifdef(CONFIG_IRQ_STAT irq_profile_stats.c)