Raspberry Pi setup
==================

This page sets up a Raspberry Pi to read a Lepton on a breakout board over SPI, for the LeptonModule examples and for [pylepton](https://github.com/groupgets/pylepton): enabling SPI and I2C, SPI device permissions, the wiring, and the SPI device each program opens.

## Enable SPI

Run `sudo raspi-config` and select Interface Options > SPI to enable it, then reboot. Instead of raspi-config, you can make sure the line `dtparam=spi=on` in `/boot/firmware/config.txt` is not commented out, then reboot.

After the reboot, check that the SPI devices exist:
```
ls /dev/spidev*
```
The list should include `/dev/spidev0.0` and `/dev/spidev0.1`.

## Enable I2C

raspberrypi_video and raspberrypi_radiometry also send commands to the Lepton over I2C (see the notes under the [pin table](#pin-table)). For them, also run `sudo raspi-config`, select Interface Options > I2C, and reboot. raspberrypi_capture, v4l2lepton and pylepton do not use I2C.

## SPI device permissions

The LeptonModule examples and pylepton open the SPI device for reading and writing. On our test Pis the devices belong to the `spi` group with mode 660 (`crw-rw----`), so your user needs to be in that group. If a program cannot open the device for lack of permission (for example, `pylepton_capture` prints `no permission to open SPI device`), add your user to the group, then log out and back in:
```
sudo usermod -aG spi $USER
```

## Wiring

This wiring puts the breakout board's CS on CE0 (pin 24). Every LeptonModule example in the [LeptonModule examples](tested-hardware.md#leptonmodule-examples) section of the Tested hardware page was run with CS on CE0, and raspberrypi_video also with CS on CE1. pylepton was tested with CS on CE0 (see the [pylepton](tested-hardware.md#pylepton) section of the same page).

![Breakout board to Raspberry Pi wiring, CS on pin 24 (CE0)](wiring.svg)

## Pin table

| Breakout pin | Raspberry Pi header pin | Pi function |
|---|---|---|
| CS | 24 | GPIO8, SPI0 CE0 |
| MOSI | 19 | GPIO10, SPI0 MOSI |
| MISO | 21 | GPIO9, SPI0 MISO |
| CLK | 23 | GPIO11, SPI0 SCLK |
| GND | 6 | Ground |
| VIN | 1 | 3V3 power |
| SDA | 3 | GPIO2, I2C SDA |
| SCL | 5 | GPIO3, I2C SCL |

Raspberry Pi pin numbers are physical positions on the 40-pin header. The breakout pin names are the labels printed on the PureThermal Breakout Board's header. Its VSYNC and EN pins are left unconnected.

Notes:

- The LeptonModule examples and pylepton read video over SPI (CS, MISO, CLK). raspberrypi_video also uses I2C (SDA, SCL) for the Perform FFC button and to reboot the Lepton after it loses sync. raspberrypi_radiometry uses I2C to read the Lepton's settings, its internal temperatures and the spotmeter, and to run an FFC. raspberrypi_capture and v4l2lepton do not use I2C. pylepton sends no I2C commands, so SDA and SCL are not needed for pylepton.
- The Lepton does not use MOSI. The FLIR Lepton datasheet says it should be grounded or set low. The table wires it to the Pi's MOSI pin.
- Any ground pin on the header works.

## SPI device and chip select

Linux names each SPI device `/dev/spidevB.C`, for bus B and chip select C. On the Raspberry Pi header, SPI0 CE0 is pin 24 (`/dev/spidev0.0`) and CE1 is pin 26 (`/dev/spidev0.1`). The device a program opens must match the pin the CS wire is on.

| Program | Default device | To change it |
|---|---|---|
| raspberrypi_video | `/dev/spidev0.0` (CE0, pin 24) | `-sd /dev/spidev0.1` |
| raspberrypi_capture | `/dev/spidev0.0` (CE0, pin 24) | `-d /dev/spidev0.1` |
| v4l2lepton | `/dev/spidev0.0` (CE0, pin 24) | `-d /dev/spidev0.1` |
| raspberrypi_radiometry | `/dev/spidev0.0` (CE0, pin 24) | `-d /dev/spidev0.1` |
| pylepton | `/dev/spidev0.0` (CE0, pin 24) | `-d /dev/spidev0.1` for its example programs, or `"/dev/spidev0.1"` as the `Lepton3x` or `Lepton2` constructor argument |

To use CE1 instead, move the CS wire to pin 26 and pass the device as shown in the table.

## Further reading

- SparkFun FLIR Lepton hookup guide (external, not maintained here): https://learn.sparkfun.com/tutorials/flir-lepton-hookup-guide
