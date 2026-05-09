# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)



find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(coremark)

target_sources(app PRIVATE main/core_util.c)
target_sources(app PRIVATE main/core_state.c)
target_sources(app PRIVATE main/core_matrix.c)
target_sources(app PRIVATE main/core_main.c)
target_sources(app PRIVATE main/core_list_join.c)
target_sources(app PRIVATE main/zephyr/core_portme.c)

target_include_directories(app PRIVATE main)
target_include_directories(app PRIVATE main/zephyr)
