.. _segled-sample:

SEGLED Sample
###############

Overview
********

This sample demonstrates how to use the segled driver API.

Building and Running
********************

In this sample, call segled driver api to display number/icon. 

using the configuration file in ``boards`` folder.

Building and Running for ATS288X SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats2888_dvb` as follows:

.. zephyr-app-commands::
	:zephyr-app:  ./build_csky.sh -s ../drivers/seg_led
	:board: hal_ats2888_dvb

Sample output
=============

You should see segled display to check correct.

.. code-block:: console

.. note:: 
