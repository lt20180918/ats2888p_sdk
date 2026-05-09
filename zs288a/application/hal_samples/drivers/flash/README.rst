.. _spinor-sample:

Spinor Sample
###############

Overview
********

This sample demonstrates how to use the spinor driver API.

Building and Running
********************

Building and Running for ATS3231 SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app: hal_samples/drivers/flash
	:board: hal_ats3231_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

	1.boot print
	read spi nor chipid:0x177025, cid=23, capacity=0x800000 
	nor test! hal_ats3231_dvb_ext_nor
	2.all commands list
	uart:~$ spinor
	spinor - spinor commands
	Subcommands:
	  api_test           :api_test [offset size]
	  read_speed         :read_speed [offset size]
	  erase_write_speed  :erase_write_speed [offset size]
	  dvfs_test          :dvfs_test (start|stop) [offset size]
	  scan_delaychain    :scan_delaychain
	3.spinor api_test
	This cmd use to test spinor api, including read, erase, write.cmd params offset and size is optional, if no params, it will auto use udisk offset and size.
	4.spinor read_speed
	This cmd use to test spinor read speed.cmd params offset and size is optional, if no params, it will auto use udisk offset and size.
	5.spinor erase_write_speed
	This cmd use to test spinor erase and write speed.cmd params offset and size is optional, if no params, it will auto use udisk offset and size.
	6.spinor dvfs_test (start|stop)
	This cmd use to test spinor in dvfs.params start or stop is required, use "spinor dvfs_test start" to begin test, use "spinor dvfs_test stop" to end test.params offset and size are optional.
	7.spinor scan_delaychain
	This cmd use to test spinor best delaychain.cmd params offset and size is optional, if no params, it will auto use udisk offset and size.

.. note:: params offset and size must be in range of spinor capacity.
