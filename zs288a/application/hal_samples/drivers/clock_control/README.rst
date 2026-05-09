.. _clock-control-sample:

#######################################

Overview
********

This sample demonstrates how to use the Clock Control driver API.

Building and Running
********************

The clock control peripheral is configured in the board's ``.dts`` file. Make
sure that the cmu is enabled (``status = "okay";``).

Building and Running for hal_ats3231_dvb_ext_nor
=================================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :./build.sh -s ../drivers/clock_control

To build for another board, change "hal_ats3231_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below:

.. code-block:: console

<inf> clkctrl_sample_code: Clock Control Sample Run Start!
<inf> clock_control_acts: rc32k cal freq=32218, ctl=0x2d

<inf> clock_control_acts: cur freq=32218

<inf> clock_control_acts: rc32k cal freq=39889, ctl=0x35

<inf> clock_control_acts: rc32k cal freq=34765, ctl=0x30

<inf> clock_control_acts: rc32k cal freq=33006, ctl=0x2e

<inf> clock_control_acts: rc32k cal freq=32209, ctl=0x2d

<inf> clock_control_acts: calibrate freq=32209, mul=745, ctl=0x2d

<inf> clock_control_acts: enable clk source: RC64M

<inf> clock_control_acts: cmu status(id=229): 2
<inf> clock_control_acts: enable clk source: COREPLL

<inf> clock_control_acts: corepll now: 120Mhz

<inf> clock_control_acts: enable clk source: DEVPLL

<inf> clock_control_acts: devpll now: 300Mhz

<inf> clkctrl_sample_code: delay time is 13004 us!
<inf> clock_control_acts: cmu status(id=231): 2
<inf> clock_control_acts: disable clk source: DEVPLL

<inf> clock_control_acts: cmu status(id=231): 1
<inf> clock_control_acts: cmu status(id=17): 1
<inf> clock_control_acts: clock on: LCD
<inf> clock_control_acts: new clk node: 10
<inf> clock_control_acts: cmu status(id=17): 2
<inf> clock_control_acts: clock off: LCD
<inf> clock_control_acts: set cpu clock rate: 120000000hz
<inf> clock_control_acts: corepll now: 120Mhz

<inf> clock_control_acts: CPU: set rate 120000000 Hz, real rate 120000000 Hz, reg: 0x00000002

<inf> clock_control_acts: Current cpu clock: 120000000Hz

<inf> clkctrl_sample_code: curretn cpu freq is 120Mhz
<inf> clkctrl_sample_code: Clock Control Sample Run Finish!

.. note:: If the CMU is not supported, the output will be an error message.
