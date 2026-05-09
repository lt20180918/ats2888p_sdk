# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dhrystone)

target_sources(app PRIVATE src/dhry21a.c)
target_sources(app PRIVATE src/dhry21b.c)
target_sources(app PRIVATE src/timers.c)
