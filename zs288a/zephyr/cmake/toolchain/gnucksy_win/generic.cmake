# SPDX-License-Identifier: Apache-2.0

zephyr_get(GNUCKSY_TOOLCHAIN_PATH)
assert(    GNUCKSY_TOOLCHAIN_PATH "GNUCKSY_TOOLCHAIN_PATH is not set")

if(NOT EXISTS ${GNUCKSY_TOOLCHAIN_PATH})
  message(FATAL_ERROR "Nothing found at GNUCKSY_TOOLCHAIN_PATH: '${GNUCKSY_TOOLCHAIN_PATH}'")
endif()

set(TOOLCHAIN_HOME ${GNUCKSY_TOOLCHAIN_PATH})

set(COMPILER gcc)
set(LINKER ld)
set(BINTOOLS gnu)

set(CROSS_COMPILE_TARGET csky-elf-noneabiv2)
set(SYSROOT_TARGET       csky-elf-noneabiv2)

set(CROSS_COMPILE ${TOOLCHAIN_HOME}/bin/${CROSS_COMPILE_TARGET}-)
set(SYSROOT_DIR   ${TOOLCHAIN_HOME}/${SYSROOT_TARGET})
#set(TOOLCHAIN_HAS_NEWLIB ON CACHE BOOL "True if toolchain supports newlib")

message(STATUS "Found toolchain: gnu cksy (${GNUCKSY_TOOLCHAIN_PATH})")
