.. power_service-sample:

Power_Service Sample
###############

Overview
********

This sample demonstrates how to use the power service driver API.

Building and Running
********************

Building and Running for ATS3231 SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app: hal_samples/drivers/power_service
	:board: hal_ats3231_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

	1.all commands list
	uart:~$ charger
	charger - charger test shell
	Subcommands:
	  check_bat_status  :check bat vol, capacity, charger and dc5v status and etc.

.. note:: After exec charger check_bat_status cmd, the board will print out current bat status as below:
	bat voltage now: 4426 mv.
	bat capacity now: 100%.
	bat is full power.
	bat is dischargering.
	dc5v is in.
