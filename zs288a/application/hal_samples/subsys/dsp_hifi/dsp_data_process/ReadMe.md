# DSP-MCU数据交互示例代码说明

## 1.硬件说明

当前测试代码是在FALCON2硬件平台（TCC2700A_DVB）上验证的，测试需要支持卡驱动，文件系统，dsp驱动。

## 2.编译说明

首先，在hal_samples/subsys/dsp_hifi/dsp_data_process目录下执行如下命令:

```shell
./build.sh -n -o -g
```

-n表示重新选择 -o表示不签名 -g表示选择生成fw文件。

在输出的数字中选择7， hal_tcc2700a_dvb_nor

```console
 Select boards configuration:

    1. hal_falcon2_fpga_evb
    2. hal_ats286x_dvb_ext_nor
    3. hal_ats3231CL_dvb_ext_nor
    4. hal_ats3231L_dvb_ext_nor
    5. hal_tcc2701a_psram
    6. hal_ats3231CL_dvb_olt
    7. hal_tcc2700a_dvb_nor
    8. hal_ats3627H_dvb_ext_nor
    9. hal_ats3231L_dvb_dataemmc
```

在application中选择subsys, 3

```
 Select application:

    1. drivers
    2. hello_world
    3. subsys
    4. tests
    5. actdebugger
```

在susbsys示例代码中选择4. dsp_hifi

```
1. dsp_cim
2. mem_guard
3. fs
4. dsp_hifi
5. data_dump
6. dsp_data_process
7. bt_rf_phy_test
8. usb
9. shell
10. dsp_v1
11. logging
12. bqb_acts
13. dsp
14. bt_olt
15. micro-ecc
```

继续选择1. dsp_data_process

```
application: subsys
  Continue to select sub app:
1. dsp_data_process
2. dsp_app
3. dsp_image_load
```

这种选择只需要第一次的时候执行一次，后续如果选择编译的应用不变，可以直接输入如下命令

```
./build.sh -o -g
```

如果需要清除编译结果，可以选择输入如下命令:

```
./build.sh  -c
```

如果编译没有问题，默认在dsp_data_process目录下生成一个outdir目录，在如下路径就存在生成的fw文件:dsp_data_process\outdir\hal_ats2895h_dvb\_firmware，使用多媒体量产工具量产固件即可。

## 3. 测试说明

### 3.1 卡初始化

准备一张mmc卡，将卡格式化成fat32或exfat文件系统，开机后小机会检测mmc卡，打印如下提示:

```
please insert sdcard
```

如果卡检测成功，有如下提示:

```
[10:29:53.179] I: mmc@c0054000 plug in
[10:29:53.179] check disk existed
```

然后会对卡进行文件系统初始化，初始化成功返回0

```
[10:29:53.179] mount fs ret 0
```

### 3.2.准备dsp工程文件(必选)

固件默认是从卡根目录加载Main_HP.dsp文件。测试前需要将该文件放到卡根目录。

### 3.4准备音频测试文件（必须）

当前测试需要至少一个测试文件，测试前需要在根目录存放了input_ch0.pcm文件，是一个1khz，16bite，双声道，48K采样率，持续3s的测试音频文件。

## 4.dsp代码修改说明

dsp工程的目录：\ACTS_SDK_DSP_HIFI\samples\app\main_demo\dsp_data_process\

编译后生成Main_HP.dsp文件。

## 5. dsp独立开发环境说明

当前dsp开发生成的*.dsp文件，音频测试文件都是从mmc卡加载的。因此小机端生成的fw文件一旦生成。如果dsp开发不涉及mcu流程的修改，相关dsp的开发可以完全脱离mcu的编译环境。如果 *.dsp 文件有更新，只需要将更新后的文件重新放到卡上，就可以验证修改成果，方便加速dsp端的开发。
