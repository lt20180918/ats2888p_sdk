.. _reset-sample:

Reset Sample
###############

Overview
********

This sample demonstrates how to use the reset driver API.

Building and Running
********************

In this sample, call reset driver api to assert or deassert uart0. 
After assert uart0, print out will not display any; and after deassert or toggle, print out will display again.

The reset peripheral is configured in the board's ``.dts`` file. Make sure that the rmu is enabled
using the configuration file in ``boards`` folder.

Building and Running for ATS3231 SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app:  ./build.sh -s ../drivers/reset
	:board: hal_ats3231_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

	RESET Test Cnt: 1
	show after deassert!
	show after toggle!
	RESET Test Cnt: 2
	show after deassert!
	show after toggle!
	RESET Test Cnt: 3
	show after deassert!
	show after toggle!
	RESET Test Finish!

.. note:: 
