Important Note
============
GroupGets does not provide coding, firmware, or software support of any kind and will not respond to related requests. All software and firmware provided by GroupGets are offered solely as examples or potential starting points. These repositories may be outdated and are not guaranteed to function as intended.

We do not accept returns or offer replacements due to issues related to software, firmware, or code compatibility.

The software is provided "AS IS", without warranty of any kind, express or implied, including but not limited to the warranties of merchantability, fitness for a particular purpose and non-infringement. In no event shall the authors or copyright holders be liable for any claim, damages, or other liability, whether in an action of contract, tort, or otherwise, arising from, out of, or in connection with the software or the use or other dealings in the software.

LeptonModule
============
The FLIR Lepton™ is the most compact longwave infrared (LWIR) sensor available as an OEM product. The Lepton 2.x camera cores has a resolution of 80 × 60 pixels and the newer Lepton 3.x camera cores have a resolution of 160 x 120 pixels respectively. The Lepton 2.5 and 3.5 are both also radiometric which means they can output a factory-calibrated temperature value for all pixels in a frame irrespective of the camera temperature with an accuracy of +/-5˚C. Lepton contains a breakthrough lens fabricated in wafer form, along with a microbolometer focal plane array (FPA) and advanced thermal image processing.

More Information
https://groupgets.com/manufacturers/flir/products/lepton-3-5


raspberrypi_capture
--------------
This is for the Raspberry Pi,
you have to enable the spi and i2c ports first for this code to work.

1. sudo vi /etc/modules
2. add # in front of spi-bcm2708 and ic2-dev
3. to compile the code just run "gcc raspberry_pi_capture.c"
4. to capture an image run "sudo ./a.out"
5. a file called image.pgm will be created, you can use GIMP to view the image

See the wiki page for more information: https://github.com/groupgets/LeptonModule/wiki

raspberrypi_video
--------------
This is for the Raspberry Pi, see this page for more information https://github.com/groupgets/LeptonModule/tree/master/software/raspberrypi_video


Software modules:

v4l2lepton
----------
This simple program will stream frames from the Lepton to a v4l2loopback device. Very useful for interacting with the Lepton in the same way you would a webcam. This was created mainly for use on Raspberry Pi with the original breakout board.

Python
--------------
If you'd like to use the breakout board with Python on Linux, check out the pylepton project: https://github.com/groupgets/pylepton

Legacy examples
===============
These examples live in [software/legacy](software/legacy). They are kept for reference and are not maintained or tested. See [software/legacy/README.md](software/legacy/README.md) for their status.

beagleboneblack_video
--------------
This example is for the Beagle Bone Black board and runs a basic video feed.
Requires the device's SPI0 tree to be exported to a slot before running.
Steps are outlined within this directory.

arduino_i2c
--------------
This example shows how to read the i2c ports using an Arduino.
Note that most Arduino hardware does not have enough memory to buffer the thermal image. 80*60*2 = 9600 bytes. Some of the Arm based units will work.

STM32F3Discovery_ChibiOS
--------------
Download and install ChibiOS_2.6.5 into the same directory first.
This example takes the SPI data stream from the Lepton module, buffers it and send it out the USB VCP device.
On the PC the binary stream of data can be parsed easily by looking for the 0xdeadbeef header on each frame.

stm32nucleo_401re
--------------
This example shows how to read stream photos at the rate of about 1 every 2 seconds from the $10 STM32nucleo 401 RE development board. This example uses the mbed toolchain, an extremely simple to use web based IDE.

ThermalView
--------------
This super simple win32 example shows how draw the images onto the screen of a windows computer. This software is compiled using MinGW toolchain.  

edison_capture
--------------
This example shows how to capture a still image from the lepton using Intel Edison.

MbedLPC1768Lepton
--------------
This example uses the Mbed frame work to read from the Lepton camera. The example uses the LPC1768, though any mbed with the correct hardware, spi and usb serial out, will work. This implementation will send at 5FPS. Suggested improvement would use the DMA available on the mbed (platform dependant) to allow parralel reading fromt the Lepton and sending to the PC, this should achieve the max 9FPS.
There is also a python script that reads this, the image is headed with 0xDEADBEEF like the stm32nucleo version. The image is presented as a colour mapped image where the min and max colour can be changed by clicking with the right and left mouse buttons on the points of interest in the image. The image is upscaled for visability, and an FPS readout is given.
