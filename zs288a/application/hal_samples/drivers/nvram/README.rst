.. _nvram-sample:

#################################

Overview
********

This sample demonstrates how to use the nvram driver API.

Building and Running for hal_ats3231_dvb_ext_nor
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :zephyr-app: ./build.sh -s ../drivers/nvram
   :board: hal_ats3231_dvb_ext_nor
   :compact:

To build for another board, change "hal_ats3231_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below, repeated every second:

.. code-block:: console
   
   user nvram first: user_data_1
   user nvram second: user_data_2
   factory nvram first: factory_data_1
   factory nvram second: factory_data_2
   clear all user nvram!
   <wrn> nvram_cfg: clear all user nvram config
   <inf> spi_flash_acts: nor_e:offset=0x26e000,len=0x1000
   
   <inf> spi_flash_acts: nor_e:off=0x26e000,len=0x1000, tran=146 us, wait=30777
   
   <err> nvram_cfg: invalid param storage 0x1001a458, offset 0x10, len 0x8
   not get item(USER_SAMPLE) after clear!
   user nvram rewrite: user_data_1
   
.. note:: 
