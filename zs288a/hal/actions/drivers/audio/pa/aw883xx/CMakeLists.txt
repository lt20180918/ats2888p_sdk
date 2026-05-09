# Copyright(C) 2020 Actions Corporation.
# SPDX-License-Identifier: Apache-2.0

zephyr_library_include_directories(.)

zephyr_library_sources(
  aw883xx.c
  aw883xx_calib.c
  aw883xx_device.c
  aw883xx_zephyr.c
  product_init_files/aw88166/aw883xx_pid_2066_init.c
  )
