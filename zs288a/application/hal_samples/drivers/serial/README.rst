.. _serial-sample:

#################################

Overview
********

This sample demonstrates how to use the serial driver API.

Building and Running for hal_ats3231_dvb_ext_nor
=========================================

The sample can be built and executed for the
:ref:`hal_ats3231_dvb_ext_nor` as follows:

.. zephyr-app-commands::
   :zephyr-app: ./build.sh -s ../drivers/serial
   :board: hal_ats3231_dvb_ext_nor
   :compact:

To build for another board, change "hal_ats3231_dvb_ext_nor" above to that board's name
and provide a corresponding devicetree overlay.

Sample output
=============

You should get a similar output as below, repeated every second:

.. code-block:: console
   
test uart dev: uart@4003C000
set uart config!
get uart config!
br:2000000,parity:0,stop_bits:1,data_bits:3,flow_ctrl:0
please enter char!
poll in char: M
recvData: 
fifo fill!
no uart error!
fifo fill test pass!
Please send characters to serial console
recvData: S
recvData: e
recvData: n
recvData: d
recvData:  
recvData: a
recvData:  
recvData: s
recvData: t
recvData: r
recvData: i
recvData: n
recvData: g
recvData:  
recvData: t
recvData: o
recvData:  
recvData: u
recvData: a
recvData: r
recvData: t
recvData:  
recvData: r
recvData: x
recvData: 
no uart error!
fifo read test pass!
<inf> uart: uart dma dev get!

<inf> uart: uart use txdma chan=19

<inf> uart: dma config finish!

dma send length: 33, continue
dma send length: 66, continue
dma send length: 99, continue
dma send length: 132, finish
<inf> uart: free uart txdma chan=19

uart dma send test pass!
<inf> uart: uart use rxdma chan=19

dma read 16,32 @ 287590727
read: 128, 34 
Rev len: 34
Rev data: This is a Uart Rx DMA test string
dma read 14,0 @ 363421449
dma read 12,32 @ 401242457
read: 128, 68 
Rev len: 102
Rev data: This is a Uart Rx DMA test stringThis is a Uart Rx DMA test string
free uart rxdma chan=19
uart dma receive test pass!

.. note:: 
