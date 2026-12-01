> **Legacy example, not maintained or tested.** Platform: STM32F3 Discovery with ChibiOS 2.6.5. See [../README.md](../README.md) for the status of all legacy examples.

STM32F3Discovery_ChibiOS
-----------
Download and install ChibiOS_2.6.5 into the same directory first. 
This example takes the SPI data stream from the Lepton module, buffers it and send it out the USB VCP device. On the PC the binary stream of data can be parsed easily by looking for the 0xdeadbeef header on each frame.

