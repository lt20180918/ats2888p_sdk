.. _input-sample:

#################################

Overview
********

This sample demonstrates how to use the INPUT driver API.

Depending on the target board, use WIO1 as adckey sample pin. 

Building and Running
********************

The Input peripheral and pinmux is configured in the board's ``.dts`` file. Make
sure that the adckey and onoffkey is enabled (``status = "okay";``).

Building and Running for hal_ats3231L_dvb_ext_nor
===================================================

The sample can be built and executed for the
:ref:`hal_ats3231L_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :./build.sh -s ../drivers/input

To build for another board, change "hal_ats3231L_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below: after press onoffkey or adckey, will print information

.. code-block:: console

I: KEY DOWN, code:1, value:1

I: KEY UP, code:1, value:0

I: KEY DOWN, code:3, value:1

I: KEY UP, code:3, value:0

I: reg notify: 2

I: pmu intmask: 0x0000004f

I: pmu register dev ok:2
I: KEY DOWN, code:2, value:1

I: KEY UP, code:2, value:0

I: reg notify: 2

I: pmu intmask: 0x0000004f

I: pmu register dev ok:2
I: KEY DOWN, code:5, value:1

I: KEY UP, code:5, value:0

I: reg notify: 2

I: pmu intmask: 0x0000004f

I: pmu register dev ok:2
I: Input Sample Run finish!

wdt enable: 0x1a
Waiting for reset...

.. note:: If the adckey/onoffkey is not supported, the output will be an error message.
