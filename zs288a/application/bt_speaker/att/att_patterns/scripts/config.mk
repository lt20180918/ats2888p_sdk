FIX_USEGCC := YES

ifeq ($(OS),Windows_NT)
POSIXSHELL :=
else
# not on windows:
POSIXSHELL := 1
endif

#$(CURDIR)是makefile内部变量，对于cygwin编译需要转换路径

CURPATH := $(abspath $(lastword $(MAKEFILE_LIST)))
PREFIX := $(findstring /cygdrive/, $(CURDIR))
ifeq ($(PREFIX), /cygdrive/) 
	CURDIR := $(shell cygpath -a -m $(CURDIR))
	#cygwin使用clang编译器
	POSIXSHELL :=  
endif
#$(info "CURDIR is $(CURDIR)")

# 固定使用gcc工具链
ifeq ($(FIX_USEGCC), YES)
POSIXSHELL := 1
endif

ifneq ($(POSIXSHELL),)

CMDSEP := ;
PSEP := /
CPF := cp -f
# more variables for commands you need

TOOLCHAIN       := GCC

else

CMDSEP := &
PSEP := \\
CPF := cp
# more variables for commands you need
TOOLCHAIN       := CLANG

endif

#$(info "current shell is  $(POSIXSHELL)")
$(info "current toolchain is $(TOOLCHAIN)")


# Build verbosity
V			:= 0
# Debug build
DEBUG			:= 1
# Build platform
PLAT			:= EAGLE

IC_TYPE ?= eagle
ARCH ?= csky
BOARD ?= eagle_dvb

ifeq ($(TOOLCHAIN), GCC)
LIBSUFFIX=a
LDFILE = link.ld.S
OUTBINSUFFIX=bin
else
LIBSUFFIX=lib
LDFILE = link.sct.S
OUTBINSUFFIX=bin
endif