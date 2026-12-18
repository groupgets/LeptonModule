# LeptonModule

Example code and hardware files for the FLIR Lepton longwave infrared (LWIR) camera module on a breakout board. The examples read video from the Lepton over SPI (VoSPI) on a Raspberry Pi.

The Lepton 2.0 and 2.5 have 80 x 60 pixels, and the Lepton 3.0 and 3.5 have 160 x 120 pixels. The Lepton 2.5 and 3.5 are radiometric: they can output a temperature for each pixel. FLIR gives their typical accuracy as the greater of ±5 °C or 5% in high gain mode.

## Related repositories

- [pylepton](https://github.com/groupgets/pylepton): Python library for capturing images from a FLIR Lepton over SPI, for example on a Raspberry Pi.
- [PureThermal-UVC-Capture](https://github.com/groupgets/PureThermal-UVC-Capture): examples for capturing from a PureThermal board over USB in your own code, on Linux, Windows and macOS.
- [GetThermal](https://github.com/groupgets/GetThermal): thermal camera viewer application for PureThermal boards over USB.

## Examples

| Example | What it does | Lepton | Build |
|---|---|---|---|
| [raspberrypi_video](software/raspberrypi_video) | Live video in a Qt window, with a button to run a flat field correction (FFC) over I2C | 3.x (default), 2.x with `-tl 2` | `qmake && make` (Qt 5) or `qmake6 && make` (Qt 6) |
| [raspberrypi_capture](software/raspberrypi_capture) | Saves one frame as a PGM file | 3.x (default), 2.x with `-tl 2` | `make` |
| [raspberrypi_radiometry](software/raspberrypi_radiometry) | Prints the minimum, maximum and center temperatures of one frame in °C, plus the Lepton's radiometry, FFC and shutter settings | 3.x (default), 2.x with `-tl 2`; temperatures need a 2.5 or 3.5 | `make` |
| [v4l2lepton](software/v4l2lepton) | Streams frames to a v4l2loopback video device, so other programs can open the Lepton like a webcam | 2.x only | `make` |

[raspberrypi_libs](software/raspberrypi_libs) holds the FLIR Lepton SDK, which raspberrypi_video and raspberrypi_radiometry use for I2C commands. The raspberrypi_video, raspberrypi_radiometry and v4l2lepton builds compile it.

Each example's README has its options and setup steps.

Older examples for other boards (BeagleBone Black, Intel Edison, STM32, Arduino, Windows) and two older Raspberry Pi programs are kept in [software/legacy](software/legacy). They are not maintained or tested. See [software/legacy/README.md](software/legacy/README.md) for their status.

## Quick start on a Raspberry Pi

1. Set up the Pi as in the [Raspberry Pi setup guide](docs/raspberry-pi-setup.md).
2. Install a compiler and Qt 5:
   ```
   sudo apt install build-essential qtbase5-dev
   ```
3. Build raspberrypi_video:
   ```
   cd software/raspberrypi_video
   qmake && make
   ```
4. Run it:
   ```
   ./raspberrypi_video
   ```
   For a Lepton 2.x, add `-tl 2`. On a Raspberry Pi 4, set the CPU governor to `performance` first (see [Lepton 3.x on a Raspberry Pi 4 falls behind](docs/troubleshooting.md#lepton-3x-on-a-raspberry-pi-4-falls-behind)).

## Documentation

- [hardware/LeptonBreakout](hardware/LeptonBreakout): breakout board schematic (PDF) and 3D model (STEP).
- [hardware/LeptonMicroBreakout](hardware/LeptonMicroBreakout): PureThermal Micro Breakout Board datasheet, dimensional drawing, KiCad symbol and footprint, and 3D model.
- FLIR Lepton 3.5 at GroupGets: https://groupgets.com/products/flir-lepton-3-5
- [docs/lepton_interface_design_document.pdf](docs/lepton_interface_design_document.pdf): FLIR's Lepton Software Interface Description Document (110-0144-04 Rev 303), which describes the software commands a host can send to Lepton 1.5, 1.6, 2.0, 2.5, 3.0 and 3.5 modules.
- [docs/raspberry-pi-setup.md](docs/raspberry-pi-setup.md): setting up a Raspberry Pi: enabling SPI and I2C, SPI device permissions, wiring the breakout board, and the SPI device each example opens.
- [docs/radiometry-and-ffc.md](docs/radiometry-and-ffc.md): reading temperatures from a Lepton 2.5 or 3.5, the spotmeter, flat field correction (FFC), the shutter position, and the Lepton 3.x resolution.
- [docs/troubleshooting.md](docs/troubleshooting.md): which GroupGets Lepton repository fits your hardware, where to read about temperatures and FFC, and common problems over SPI and over USB.
- [docs/tested-hardware.md](docs/tested-hardware.md): the Raspberry Pi models, operating systems, Lepton models and chip selects the LeptonModule examples and pylepton were run on.

## Troubleshooting

For hardware and setup problems, see [FLIR Lepton: compatibility and troubleshooting](docs/troubleshooting.md). For raspberrypi_video, including a red square that stays in the window, see the [raspberrypi_video README](software/raspberrypi_video/README.md#troubleshooting).

## License

This repository is released under the BSD 2-Clause License, see [`LICENSE`](LICENSE). Some files carry their own copyright headers, such as the FLIR Lepton SDK in `software/raspberrypi_libs`.

Important Note
============
GroupGets does not provide coding, firmware, or software support of any kind and will not respond to related requests. All software and firmware provided by GroupGets are offered solely as examples or potential starting points. These repositories may be outdated and are not guaranteed to function as intended.

We do not accept returns or offer replacements due to issues related to software, firmware, or code compatibility.

The software is provided "AS IS", without warranty of any kind, express or implied, including but not limited to the warranties of merchantability, fitness for a particular purpose and non-infringement. In no event shall the authors or copyright holders be liable for any claim, damages, or other liability, whether in an action of contract, tort, or otherwise, arising from, out of, or in connection with the software or the use or other dealings in the software.
