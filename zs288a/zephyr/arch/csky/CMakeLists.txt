#
# Copyright (c) 2020 Antony Pavlov <antonynpavlov@gmail.com>
#
# based on arch/riscv/CMakeLists.txt
#
# SPDX-License-Identifier: Apache-2.0
#

add_subdirectory(core)
zephyr_include_directories(include)


zephyr_compile_options(-mcpu=ck802 -Os -fshort-enums -fsigned-char -fno-common -fno-delete-null-pointer-checks)
zephyr_cc_option(-ffunction-sections -fdata-sections)
#zephyr_ld_options(-mbranch-stub)

set_property(GLOBAL PROPERTY PROPERTY_OUTPUT_FORMAT elf32-csky-little)
