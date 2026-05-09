@echo off

set ROOT=%cd%
set NAME=%~n0
set ARGV=%*

set ZEPHYR_TOOLCHAIN_VARIANT=gnucksy_win
::set GNUCKSY_TOOLCHAIN_PATH=E:/win10/csky-n

if exist build (
	cd build
)

cmd /c python %NAME%.py %ARGV%

cd %ROOT%
