Tested hardware
===============

This page lists the hardware the LeptonModule examples and [pylepton](https://github.com/groupgets/pylepton) were run on.

## LeptonModule examples

Tested on the bench in December 2026.

| Example | Raspberry Pi | OS | Lepton | Chip select |
|---|---|---|---|---|
| raspberrypi_video | Raspberry Pi 4 Model B | Debian 13 (trixie), 64-bit | Lepton 3.5 | CE0, and CE1 with `-sd /dev/spidev0.1` |
| raspberrypi_video | Raspberry Pi 4 Model B | Debian 13 (trixie), 64-bit | Lepton 3.0 | CE0 |
| raspberrypi_video | Raspberry Pi 5 | Debian 12 (bookworm) | Lepton 3.5 | CE0, and CE1 with `-sd /dev/spidev0.1` |
| raspberrypi_video | Raspberry Pi 5 | Debian 12 (bookworm) | Lepton 3.0 | CE0 |
| raspberrypi_capture | Raspberry Pi 4 Model B | Debian 13 (trixie), 64-bit | Lepton 3.5 | CE0 |
| raspberrypi_capture | Raspberry Pi 4 Model B | Debian 13 (trixie), 64-bit | Lepton 3.0 | CE0 |
| raspberrypi_capture | Raspberry Pi 5 | Debian 12 (bookworm) | Lepton 3.5 | CE0 |
| raspberrypi_capture | Raspberry Pi 5 | Debian 12 (bookworm) | Lepton 3.0 | CE0 |
| raspberrypi_radiometry | Raspberry Pi 4 Model B | Debian 13 (trixie), 64-bit | Lepton 3.5 | CE0 |

The Lepton was on a PureThermal Breakout Board. The [Raspberry Pi setup guide](raspberry-pi-setup.md#wiring) shows the wiring with CS on CE0. On the Raspberry Pi 4 these results are with the `performance` CPU governor (see [Lepton 3.x on a Raspberry Pi 4 falls behind](troubleshooting.md#lepton-3x-on-a-raspberry-pi-4-falls-behind)).

v4l2lepton is built in CI but was not run on hardware.

## pylepton

Tested on the bench in December 2026.

| Raspberry Pi | OS | Python | Lepton | Board | Chip select |
|---|---|---|---|---|---|
| Raspberry Pi 4 Model B | Debian 13 (trixie) | 3.13.5 | Lepton 3.5 | PureThermal Breakout Board | CE0 (`/dev/spidev0.0`) |
| Raspberry Pi 4 Model B | Debian 13 (trixie) | 3.13.5 | Lepton 3.0 | PureThermal Breakout Board | CE0 (`/dev/spidev0.0`) |
| Raspberry Pi 5 | Debian 12 (bookworm) | 3.11.2 | Lepton 3.5 | PureThermal Breakout Board | CE0 (`/dev/spidev0.0`) |

All were wired as in the [pin table](raspberry-pi-setup.md#pin-table) of the Raspberry Pi setup guide. These runs used the `performance` CPU governor. On each, `pylepton_capture` saved a full 160x120 image. 200 captures in a row with the Lepton 3.x class each returned a frame.
