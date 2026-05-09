.. _sdcard-sample:

Sdcard配置项和接口使用简述
==================================================

概述
--------------------------------------------------
本文档简述sdhc的配置以及使用方法，方便研发人员快速开发。

Sdcard驱动的使能配置
--------------------------------------------------
- CONFIG_SDHC是sdhc的大宏，使能了它才能索引到drivers/sdhc目录。每个IC厂家在CONFIG_SDHC大宏的基础上又可以定义自己的sdhc的小宏，只有同时使能了CONFIG_SDHC和IC厂家自定义的sdhc宏，sdhc层才能正常被编译和使用。 \
- CONFIG_SDHC_ACTS是炬芯定义的SDHC控制器，这个宏由dts使能。通过dts的compatible = "actions,falcon-sdhc"的okay属性使能来打开宏。所以在宏配置中没有看到CONFIG_SDHC_ACTS，而是在dts配置上体现。 \
- CONFIG_DISK_ACCESS和CONFIG_DISK_DRIVERS涉及到disk驱动，不涉及具体的磁盘。具体的磁盘通过dts的compatible = "actions,sdmmc-disk"的okay属性使能，并依据kconfig.acts自动使能sdmmc_stack_acts协议栈。 \
- CONFIG_SDMMC_STACK_ACTS是炬芯为节省cd-gpios增加卡热插拔功能而创建的sdmmc协议栈层使能。这个宏也是通过dts的compatible = "actions,sdmmc-disk"的okay属性自动使能。 \
- CONFIG_FILE_SYSTEM/CONFIG_FAT_FILESYSTEM_ELM/CONFIG_FILE_SYSTEM_SHELL这三个宏打开可以使能文件系统并且在shell终端可以操作文件。 \
- Sample的宏配置上，看不到IC厂家的信息，而是在dts上进行体现。这也是zephyr3.4原生SDHC框架的特点。 \

1. 宏配置用例:

//sdhc

CONFIG_SDHC=y

//disk

CONFIG_DISK_ACCESS=y
CONFIG_DISK_DRIVERS=y

//filesystem

CONFIG_FILE_SYSTEM=y
CONFIG_FAT_FILESYSTEM_ELM=y
CONFIG_FILE_SYSTEM_SHELL=y

2. DTS配置用例:

- falcon_ats3231.dtsi 根节点中定义mmc1节点:

.. code-block:: C  

    mmc1: mmc@40058000 {
      compatible = "actions,falcon-sdhc";
      reg = <0x40058000 0x38>;
      interrupts = <17 FALCON_DEFAULT_IRQ_PRIORITY>;
      status = "okay";
    };

- 具体板型引用mmc1节点，再进行一次功能配置:

.. code-block:: C  

    &mmc1 {
      status = "okay";
      clock-id = <5>;
      reset-id = <5>;
      clock-sel = <0>;
      bus-width = <1>;
      data-reg-width = <4>;
      use-dma;
      dma-id = <28>;
      dma-chan = <255>;
      pwr-gpios = <&gpio2 0 GPIO_ACTIVE_LOW>;
      cd-gpios  = <&gpio1 31 GPIO_ACTIVE_LOW>;
      /* Storage media: SD card */
      mmcdisk1 {
        compatible = "actions,sdmmc-disk";
        status = "okay";
      };
      /* Storage media: MMC card/eMMC
       * mmcdisk1 {
       *   compatible = "zephyr,mmc-disk";
       *   status = "okay";
       */
      pinctrl-0 = <&mmc1_default>;
      pinctrl-1 = <&mmc1_sleep>;
      pinctrl-names = "default", "sleep";
    };

Sdcard Sample编译
--------------------------------------------------
进入application/hal_samples/build目录，执行./build.sh -s ../subsys/fs/fatfs_sd_card_demo

Sdcard Sample烧录
--------------------------------------------------
编译成功后，会在application/hal_samples/build/product目录下生成download.ini文件，修改port对应上电脑USB转UART的COM。执行download.bat然后使用该PORT，连接样机uart0，样机上电，开始按ini文件指定的命令执行，直至所有指定的bin都写入存储介质。

Sdcard 接口使用
--------------------------------------------------
* Disk接口

  sd卡/mmc在disk接口中被定义为磁盘，驱动器名称默认为“SD”。所以disk_access_init/disk_access_ioctl/ disk_access_write/disk_access_read调用时传入驱动器名称“SD”，数据以block方式读写。

* Fatfs接口

  在读写文件前需要先挂载，挂载点名称为"/SD:"。可调用fs_open/fs_seek/fs_write/fs_read/fs_close，以byte方式读写数据。

* 热插拔接口

  在disk接口应用通过轮询disk_access_status来查询卡的插入状态或发命令检测卡的状态。当卡插入和拔出时，会提示一次状态。由拔出切换至插入状态，内部会自动完成存储设备初始化。当为节省carddetected pin时且不为emmc时，内部会以发状态命令的方式查询卡是否在线。
