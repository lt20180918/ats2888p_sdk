.. _charger-sample:

Charger Sample
###############

Overview
********

This sample demonstrates how to use the power supply driver API.

Building and Running
********************

Building and Running for ATS3231 SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app: hal_samples/drivers/charger
	:board: hal_ats3231_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

	1.all commands list
	uart:~$ charger
	charger - charger test shell
	Subcommands:
	  charge_start  :start charge.
	  charge_stop  :stop charge.
	  check_charger_status  :check dc5v status and charger status etc..

.. note:: After exec charger check_charger_status cmd, the board will print out current bat status as below:
	dc5v is in.
	charger is chargering.
