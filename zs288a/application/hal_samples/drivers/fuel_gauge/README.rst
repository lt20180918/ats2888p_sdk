.. _battery-sample:

Battery Sample
###############

Overview
********

This sample demonstrates how to use the battery driver API.

Building and Running
********************

Building and Running for ATS3231 SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app: hal_samples/drivers/fuel_gauge
	:board: hal_ats3231_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

.. note:: After boot, the board will auto print out current bat message every 5 seconds:
	Full charge capacity 290000 mah
	Voltage 4426000
	Charge 100%