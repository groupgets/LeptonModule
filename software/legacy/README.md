Legacy examples
===============
These examples are kept for reference only. They are not maintained or tested, and issues about them are labeled `legacy`.

| Example | Platform | Last known toolchain or SDK | Why it is legacy |
|---|---|---|---|
| [beagleboneblack_video](beagleboneblack_video) | BeagleBone Black | Qt 4 (`qt4-dev-tools`, qmake) on Debian | Setup uses the old `bone_capemgr` cape manager and Qt 4. |
| [edison_capture](edison_capture) | Intel Edison | MRAA library, gcc | Intel Edison is discontinued. |
| [STM32F3Discovery_ChibiOS](STM32F3Discovery_ChibiOS) | STM32F3 Discovery | ChibiOS 2.6.5, `arm-none-eabi` gcc | Pinned to an old ChibiOS release that is not included. |
| [stm32nucleo_401re](stm32nucleo_401re) | STM32 Nucleo F401RE | mbed web IDE (developer.mbed.org) | Built with the old mbed web IDE; not tested since. |
| [arduino_i2c](arduino_i2c) | Arduino | not stated | Sends commands over I2C and reads VoSPI packets over SPI, but does not assemble a frame. A Lepton 2.x frame is 9600 bytes (80 x 60 pixels, 2 bytes each), more RAM than many Arduino boards have. |
| [ThermalView](ThermalView) | Windows (win32) | MinGW, 32 bit | Desktop viewer for the 80x60 serial frame stream, starting with `0xDEADBEEF`, that stm32nucleo_401re and STM32F3Discovery_ChibiOS send. |
| [raspberrypi_qt](raspberrypi_qt) | Raspberry Pi | Qt (qmake), Qt 4 or later | Lepton 2.x only (80x60 frames); overlaps raspberrypi_video. |
| [flirpi](flirpi) | Raspberry Pi | gcc and make; libpng for `leptgraypng` | Lepton 2.x only (80x60 frames); `leptcam` does not read the camera. |
