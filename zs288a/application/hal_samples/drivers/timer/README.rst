.. timer-sample:

#######################################

Overview
********

This sample demonstrates how to use the Timer driver API.

Building and Running
********************

Building and Running for hal_ats3231_dvb_ext_nor
=================================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :./build.sh -s ../drivers/timer

To build for another board, change "hal_ats3231_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below:

.. code-block:: console

<inf> timer_sample_code: Timer Sample run start!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer handle!
<inf> timer_sample_code: ostimer quit!

<inf> timer_sample_code: test hrtimer!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer handle!
<inf> timer_sample_code: hrtimer quit!

<inf> timer_sample_code: Timer Sample run finish!

.. note:: If the TIMER is not supported, the output will be an error message.
