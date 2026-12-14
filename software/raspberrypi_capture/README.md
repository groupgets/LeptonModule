Sample program that grabs a frame on the Pi and outputs it as a PGM file
in the current directory, named with the lowest unused number from
`IMG_0000.pgm` to `IMG_9999.pgm`.

SPI must be enabled first: see the
[top-level README](../../README.md#raspberrypi_capture).

Build with `make`. Run `make test` to check the frame assembly without a
camera.

Options:

- `-tl 2` for a Lepton 2.x (80x60, the default) or `-tl 3` for a Lepton 3.x
  (160x120).
- `-d <device>` to choose the SPI device. The default is `/dev/spidev0.1`,
  which is SPI0 with chip select CE1. If CS is wired to CE0, use
  `-d /dev/spidev0.0`.

Example for a Lepton 3.x with CS on CE0:

    ./raspberrypi_capture -tl 3 -d /dev/spidev0.0

On a Raspberry Pi 4 with the default `ondemand` CPU governor, the CPU idles
at about 600 to 700 MHz and a Lepton 3.x capture (`-tl 3`) can fall behind
the camera and time out. Set the governor to `performance` before
capturing:

    sudo sh -c "echo performance > /sys/devices/system/cpu/cpufreq/policy0/scaling_governor"

The setting goes back to `ondemand` on reboot.
