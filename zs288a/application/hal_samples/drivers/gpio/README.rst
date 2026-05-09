.. _gpio-sample:

#################################

Overview
********

This sample demonstrates how to use the GPIO driver API.

Depending on the target board, it set gpio18/gpio39 as output pin, and set 
gpio63 as input pin. 

gpio63 default pull up, when gpio63 connect to GND, will trigger gpio interrupt.
then gpio18/gpio39 output will reverse.

Building and Running
********************

The GPIO peripheral and pinmux is configured in the board's ``.dts`` file. Make
sure that the gpio0 and gpio1 is enabled (``status = "okay";``).

Building and Running for hal_ats3231_dvb_ext_nor
===================================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :./build.sh -s ../drivers/gpio

To build for another board, change "hal_ats3231_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below, repeated every second:

.. code-block:: console

<inf> gpio_sample_code: set pin 18 to OUT ok!
<inf> gpio_sample_code: set pin 39 to OUT ok!
<inf> gpio_sample_code: gpio val: 0x0

<inf> gpio_sample_code: GPIO_ODAT(0): 0x00000000

<inf> gpio_sample_code: GPIO_ODAT(1): 0x00000000

<inf> gpio_sample_code: gpio irq cb!
<inf> gpio_sample_code: gpio val: 0x1

<inf> gpio_sample_code: GPIO_ODAT(0): 0x00040000

<inf> gpio_sample_code: GPIO_ODAT(1): 0x00000080

<inf> gpio_sample_code: gpio irq cb!
<inf> gpio_sample_code: gpio val: 0x0

<inf> gpio_sample_code: GPIO_ODAT(0): 0x00000000

<inf> gpio_sample_code: GPIO_ODAT(1): 0x00000000

<inf> gpio_sample_code: gpio irq cb!
<inf> gpio_sample_code: gpio val: 0x1

<inf> gpio_sample_code: GPIO_ODAT(0): 0x00040000

<inf> gpio_sample_code: GPIO_ODAT(1): 0x00000080

<inf> gpio_sample_code: gpio irq cb!
<inf> gpio_sample_code: gpio val: 0x0

<inf> gpio_sample_code: GPIO_ODAT(0): 0x00000000

<inf> gpio_sample_code: GPIO_ODAT(1): 0x00000000

<inf> gpio_sample_code: gpio irq cb!
<inf> gpio_sample_code: gpio val: 0x1

<inf> gpio_sample_code: GPIO_ODAT(0): 0x00040000

<inf> gpio_sample_code: GPIO_ODAT(1): 0x00000080

.. note:: If the gpio0/gpio1 is not supported, the output will be an error message.
