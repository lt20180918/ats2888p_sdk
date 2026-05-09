.. _rtc-sample:

RTC Sample
###############

Overview
********

This sample demonstrates how to use the rtc driver API.

Building and Running
********************

In this sample, enable and set rtc time, and set alarm time to check run correct. 

using the configuration file in ``boards`` folder.

Building and Running for ATS3231L SOC
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231L_dvb_ext_nor` as follows:

.. zephyr-app-commands::
	:zephyr-app:  ./build.sh -s ../drivers/rtc
	:board: hal_ats3231L_dvb_ext_nor

Sample output
=============

You should get a similar output as below:

.. code-block:: console

enable rtc!
I: set datetime: 2024-05-29  08:20:00:000
rtc set time successfully
rtc_time: 2024-05-29  08:20:01:970
rtc_time: 2024-05-29  08:20:03:970
rtc_time: 2024-05-29  08:20:05:970
hour=8,min=20,sec=15
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:5
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:6
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:7
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:8
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:9
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:10
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:11
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:12
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:13
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:14
status:1, alarm_h:8, alarm_m:20, alarm_s:15, current_s:15
alarm cb run!
disable alarm!
set period alarm!
status:1, alarm_h:8, alarm_m:20, alarm_s:20, current_s:15
status:1, alarm_h:8, alarm_m:20, alarm_s:20, current_s:16
status:1, alarm_h:8, alarm_m:20, alarm_s:20, current_s:17
status:1, alarm_h:8, alarm_m:20, alarm_s:20, current_s:18
status:1, alarm_h:8, alarm_m:20, alarm_s:20, current_s:19
status:1, alarm_h:8, alarm_m:20, alarm_s:20, current_s:20
period alarm cb run!
period_alarm_cnt:1
status:1, alarm_h:8, alarm_m:20, alarm_s:25, current_s:21
status:1, alarm_h:8, alarm_m:20, alarm_s:25, current_s:22
status:1, alarm_h:8, alarm_m:20, alarm_s:25, current_s:23
status:1, alarm_h:8, alarm_m:20, alarm_s:25, current_s:24
status:1, alarm_h:8, alarm_m:20, alarm_s:25, current_s:25
period alarm cb run!
period_alarm_cnt:2
status:1, alarm_h:8, alarm_m:20, alarm_s:30, current_s:26
status:1, alarm_h:8, alarm_m:20, alarm_s:30, current_s:27
status:1, alarm_h:8, alarm_m:20, alarm_s:30, current_s:28
status:1, alarm_h:8, alarm_m:20, alarm_s:30, current_s:29
status:1, alarm_h:8, alarm_m:20, alarm_s:30, current_s:30
period alarm cb run!
period_alarm_cnt:3
disable period alarm!
disable period alarm!
disable rtc!
RTC Sample Run finish!

.. note:: 
