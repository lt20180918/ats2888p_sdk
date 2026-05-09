.. _watchdog-sample:

Watchdog Sample
###############

Overview
********

This sample demonstrates how to use the watchdog driver API.

A typical use case for a watchdog is that the board is restarted in case some piece of code
is kept in an infinite loop.

Building and Running
********************

In this sample, a watchdog callback is used to handle a timeout event once. This functionality is used to request an action before the board
restarts due to a timeout event in the watchdog driver.

The watchdog peripheral is configured in the board's ``.dts`` file. Make sure that the watchdog is enabled
using the configuration file in ``boards`` folder.

Building and Running for ATS3231 SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app: hal_samples/drivers/watchdog
	:board: hal_ats3231_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

	Watchdog sample application
	Watchdog IRQ Test!
	wdt enable: 0x3a
	WDT Callback run time:1
	WDT Callback run time:2
	WDT Callback run time:3
	wdt disable: 0x2a
	Watchdog Reset Test!
	wdt enable: 0x1a
	Waiting for reset...

.. note:: After the last message, the board will reset and the sequence will start again
