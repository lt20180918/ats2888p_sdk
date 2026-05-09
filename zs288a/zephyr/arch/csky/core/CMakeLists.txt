# SPDX-License-Identifier: Apache-2.0

zephyr_library()

zephyr_include_directories(${ZEPHYR_BASE}/arch/csky/core)
zephyr_library_sources(
  irq_vector.c
  crt0.S
  entry.S
  exc_exit.S
  prep_c.c
  irq_init.c
  swap.S
  irq_manage.c
  thread.c
  cpu_idle.S
  fatal.c
  sys_fatal_error_handler.c
  swap_c.c
 )

zephyr_library_sources_ifdef(CONFIG_IRQ_OFFLOAD irq_offload.c)
zephyr_library_sources_ifdef(CONFIG_KALLSYMS csky_backtrace.c)
zephyr_linker_sources(ROM_START SORT_KEY 0x0vectors vector_table.ld)
 