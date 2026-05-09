# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dsp_demo)

target_sources(app PRIVATE src/main.c src/dsp_test.c src/dsp_console.c src/dsp_data_process.c src/dsp_work_thread.c src/mmc_init.c src/dsp_config_loader.c)
