# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(dsp_demo)

target_include_directories(app PRIVATE src src/event)
target_sources(app PRIVATE src/main.c src/dsp_demo.c src/perf_test.c src/play.c src/press_test.c)
target_sources(app PRIVATE src/event/dsp_event.c)
#target_sources(app PRIVATE src/main.c src/dsp_demo.c)
