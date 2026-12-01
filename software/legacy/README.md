Legacy examples
===============
These examples are kept for reference only. They are not maintained or tested, and issues about them are labeled `legacy`.

| Example | Platform | Last known toolchain or SDK | Why it is legacy |
|---|---|---|---|
| [beagleboneblack_video](beagleboneblack_video) | BeagleBone Black | Qt 4 (`qt4-dev-tools`, qmake) on Debian | Setup uses the old `bone_capemgr` cape manager and Qt 4. |
| [edison_capture](edison_capture) | Intel Edison | MRAA library, gcc | Intel Edison is discontinued. |
| [STM32F3Discovery_ChibiOS](STM32F3Discovery_ChibiOS) | STM32F3 Discovery | ChibiOS 2.6.5, `arm-none-eabi` gcc | Pinned to an old ChibiOS release that is not included. |
| [stm32nucleo_401re](stm32nucleo_401re) | STM32 Nucleo F401RE | mbed web IDE (developer.mbed.org) | Built with the old mbed web IDE; not tested since. |
| [arduino_i2c](arduino_i2c) | Arduino | not stated | I2C only; most Arduino boards lack the memory to buffer a frame. |
| [ThermalView](ThermalView) | Windows (win32) | MinGW, 32 bit | Desktop viewer for the stm32nucleo_401re serial stream only. |
