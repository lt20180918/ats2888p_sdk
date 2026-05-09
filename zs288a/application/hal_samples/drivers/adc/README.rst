.. _pmuadc-sample:

PMU Analog-to-Digital Converter (ADC)
#######################################

Overview
********

This sample demonstrates how to use the PMU ADC driver API.

Depending on the target board, it reads BATADC/SYSIADC/DC5VADC samples from channels
and prints the readings on the console. If voltage of the used reference can
be obtained, the raw readings are converted to millivolts.

The pins of the ADC channels are board-specific. Please refer to the board
or MCU datasheet for further details.

Building and Running
********************

The ADC peripheral and pinmux is configured in the board's ``.dts`` file. Make
sure that the ADC is enabled (``status = "okay";``).

Building and Running for hal_ats3231_dvb_ext_nor
=================================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :./build.sh -s ../drivers/adc

To build for another board, change "hal_ats3231_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below:

.. code-block:: console

<inf> adc_sample_code: ADC Sample Run Start!
<inf> adc_sample_code: setup batadc channel!
<inf> pmuadc0: Enable PMU ADC channel@1
<inf> adc_sample_code: setup sysi channel!
<inf> pmuadc0: Enable PMU ADC channel@0
<inf> adc_sample_code: setup dc5v channel!
<inf> pmuadc0: Enable PMU ADC channel@2
<inf> adc_sample_code: BATADC: 0x2f0e(3529mv)
<inf> adc_sample_code: SYSIADC: 0x00f4(7ma)
<inf> adc_sample_code: DC5VADC: 0x0018(9mv)
<inf> adc_sample_code: BATADC: 0x2f13(3530mv)
<inf> adc_sample_code: SYSIADC: 0x0078(3ma)
<inf> adc_sample_code: DC5VADC: 0x0014(7mv)
<inf> adc_sample_code: BATADC: 0x2f12(3530mv)
<inf> adc_sample_code: SYSIADC: 0x00a4(5ma)
<inf> adc_sample_code: DC5VADC: 0x000c(4mv)
<inf> adc_sample_code: ADC Sample Run Finish!

.. note:: If the ADC is not supported, the output will be an error message.
