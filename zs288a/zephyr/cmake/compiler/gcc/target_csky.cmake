# Copyright (c) 2021 Antony Pavlov <antonynpavlov@gmail.com>
# Copyright (c) 2021 Remy Luisant <remy@luisant.ca>
#
# SPDX-License-Identifier: Apache-2.0

list(APPEND TOOLCHAIN_LD_FLAGS  -no-pie   -mcpu=ck802 )
#list(APPEND TOOLCHAIN_LD_FLAGS  -mcpu=ck802)

list(APPEND TOOLCHAIN_C_FLAGS  -mcpu=ck802)


