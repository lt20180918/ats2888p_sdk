#!/bin/bash -e

ROOT=$PWD
NAME=$0
ARGV=$*

uNames=`uname -s`
osName=${uNames: 0 : 5}
echo $osName
if [ "$osName" == "Linux" ]; then
	export ZEPHYR_TOOLCHAIN_VARIANT=gnucksy
	export GNUCKSY_TOOLCHAIN_PATH=/opt/csky-elf-noneabiv2-tools-x86_64-newlib-20240823
	echo "linux"
else
	export ZEPHYR_TOOLCHAIN_VARIANT=gnucksy_win
	#export GNUCKSY_TOOLCHAIN_PATH=E:/win10/csky-n
	echo "windows"
fi

if [ -d build ]; then
	cd build
fi

#source ./zephyr-env.sh
python ${NAME%.*}.py $ARGV

cd $ROOT
