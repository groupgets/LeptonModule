Sample program that reads the Lepton's radiometry and flat field correction
(FFC) settings over I2C, grabs one frame over SPI and prints the minimum,
maximum and center pixel temperatures in °C. It can also run an FFC before
the capture, save the frame as a CSV file or a PPM image, or print the
Lepton's spotmeter once a second without capturing a frame.

The temperature output (T-Linear) is a feature of the radiometric Lepton 2.5
and 3.5.

See [docs/radiometry-and-ffc.md](../../docs/radiometry-and-ffc.md) for how the
temperature output, FFC and shutter position work.

## Setup

Both SPI (video) and I2C (commands) must be enabled: run `sudo raspi-config`
and select Interface Options > SPI, then Interface Options > I2C, and reboot.
Wire the breakout board as shown in
[docs/raspberry-pi-setup.md](../../docs/raspberry-pi-setup.md#wiring).

Build with `make`. This also builds the FLIR Lepton SDK in
[../raspberrypi_libs/leptonSDKEmb32PUB](../raspberrypi_libs/leptonSDKEmb32PUB)
and compiles the frame assembly from
[../raspberrypi_capture](../raspberrypi_capture). Run `make test` to check the
temperature conversion without a camera.

## Options

- `-d <device>` to choose the SPI device. The default is `/dev/spidev0.0`,
  which is SPI0 with chip select CE0. If CS is wired to CE1, use
  `-d /dev/spidev0.1`.
- `-tl 3` for a Lepton 3.x (160x120, the default) or `-tl 2` for a Lepton 2.x
  (80x60).
- `-ffc` to run an FFC before the capture.
- `-o <file>` to save the frame as CSV.
- `-p <file>` to save the frame as a PPM image with the coldest and hottest
  pixels marked.
- `-spot` to print the spotmeter once a second instead of capturing a frame.
  It cannot be combined with `-o` or `-p`.
- `-h` to list the options.

The program opens I2C on `/dev/i2c-1`. Use `sudo` if your user cannot open
the SPI or I2C device.

## Examples

Lepton 3.5 with CS on CE0:

    ./raspberrypi_radiometry

Run an FFC first and save the frame:

    ./raspberrypi_radiometry -ffc -o frame.csv

Save an image with the coldest and hottest pixels marked:

    ./raspberrypi_radiometry -p frame.ppm

Print the spotmeter once a second, while raspberrypi_video shows the image
in another terminal:

    ./raspberrypi_radiometry -spot

Lepton 2.5 with CS on CE1:

    ./raspberrypi_radiometry -tl 2 -d /dev/spidev0.1

## Output

The program first prints what the Lepton reports over I2C:

- T-Linear: whether the Lepton outputs temperatures (`ENABLED` or
  `DISABLED`), and the T-Linear resolution (0.1 K or 0.01 K per count).
- FFC mode (`MANUAL`, `AUTO` or `EXTERNAL`), whether an FFC is desired, the
  time since the last FFC and the desired FFC period in milliseconds, and the
  desired FFC temperature delta in kelvin.
- Shutter position (`UNKNOWN`, `IDLE`, `OPEN`, `CLOSED` or `BRAKE_ON`).
  FLIR's interface document says the Lepton reports `UNKNOWN` when no shutter
  is attached.
- FPA (focal plane array) and AUX temperatures in °C.

Each named value (T-Linear state and resolution, FFC mode, FFC desired,
shutter position) is followed by its number in parentheses.

It then grabs one frame and prints the minimum, maximum and center pixel.
The minimum and maximum lines end with the pixel's location, for example
`at x 12, y 87`: x is the column and y the row, counted from 0 at the top
left. If several pixels share the minimum or maximum, the first one is
reported, reading rows from the top and each row from the left.
With T-Linear enabled, each pixel is a temperature in kelvin times 10 or 100,
depending on the resolution, and the program prints it in °C:
`raw / 10 - 273.15` or `raw / 100 - 273.15`, followed by the raw value. If
T-Linear is disabled, or its settings could not be read or are not
recognized, the program says so
and prints raw counts instead, which are not temperatures.

With `-o`, the CSV file has one image row per line, values separated by
commas: °C with two decimals, or raw counts when T-Linear is not used.

With `-p`, the PPM file is a binary (P6) image, 4 times the frame size in
each direction (640x480 for a Lepton 3.x, 320x240 for a Lepton 2.x). It is
grayscale from the frame's minimum (black) to its maximum (white). A blue
cross marks the coldest pixel and a red cross the hottest, each with its
value next to it, for example `-9.65C` and `33.98C`, or raw counts when
T-Linear is not used.

With `-spot`, the program prints the spotmeter region once, as rows and
columns, then one line a second until Ctrl-C, for example
`Spot: 21.34 °C (min 21.20, max 21.45, 4 pixels)`: the mean, minimum and
maximum temperature of the region and its number of pixels, as computed by
the Lepton. The values use the T-Linear resolution read in the status
block, or are printed raw when T-Linear is not used. In this mode the
program only uses I2C and does not open the SPI device, so it can run while
raspberrypi_video shows the image.

With `-ffc`, the program waits until the Lepton no longer reports the FFC as
busy before it captures the frame. The status block is printed before the
FFC runs.

The program exits with status 1 if I2C cannot be opened, an I2C command
fails, no frame arrives within 10 seconds, or the CSV or PPM file cannot be
written. SPI errors abort the program.

`make test` checks the temperature conversion, the spotmeter line, the
min and max search and the PPM drawing without a camera.

The capture loop is the same as in raspberrypi_capture. On a Raspberry Pi 4,
see the CPU governor entry in the
[troubleshooting guide](../../docs/troubleshooting.md#lepton-3x-on-a-raspberry-pi-4-falls-behind).
