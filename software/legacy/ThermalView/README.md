> **Legacy example, not maintained or tested.** Platform: Windows (win32), MinGW. See [../README.md](../README.md) for the status of all legacy examples.

ThermalView is a program that reads the serial frame stream sent by the stm32nucleo_401re and STM32F3Discovery_ChibiOS examples. Each frame starts with the bytes `0xDEADBEEF`.

The program uses the MingGW toolchain for compiling the code. You can obtain a suitable toolchain from http://www.mingw.org/ or http://tdm-gcc.tdragon.net/ - install the 32 bit version for this purpose.

Install the toolchain and add the bin directory to your path, e.g., PATH=C:\MinGW\bin;%PATH%

Run Make (mingw32-make.exe) to build the code. Use the "clean" target to clean before building.

The program has a hardcoded serial (COM) port - you will need to update this accordingly before compiling.

