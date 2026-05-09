# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(include)

target_sources(app PRIVATE media_tool.c)
target_sources(app PRIVATE adt_file.c)
target_sources(app PRIVATE media_set_param.c)




