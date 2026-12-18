Temperatures, FFC and shutter on the Lepton
===========================================

This guide covers reading temperatures from a radiometric Lepton, flat field correction (FFC), the shutter position, and the Lepton 3.x resolution. The runnable example is [software/raspberrypi_radiometry](../software/raspberrypi_radiometry): it reads the T-Linear, FFC and shutter settings over I2C, grabs one frame over SPI and prints the minimum, maximum and center temperatures.

Section numbers like "IDD 4.8.9" refer to FLIR's [Lepton Software Interface Description Document](lepton_interface_design_document.pdf) (110-0144-04 Rev 303), which lists every command, its ID and its defaults.

## Which Leptons give temperatures

The Lepton 2.5 and 3.5 are radiometric: they can output a temperature for each pixel. The T-Linear commands that turn this on are listed for the Lepton 2.5 and 3.5 (IDD 4.8.9, 4.8.10). On the other models, the pixel values are not temperatures.

FLIR gives the typical accuracy as the greater of ±5 °C or 5% in high gain mode (see the [top-level README](../README.md)).

## From pixel values to °C

With T-Linear enabled, each 16-bit pixel is a temperature in kelvin, multiplied by a scale factor set by the T-Linear resolution (IDD 4.8.9, 4.8.10):

| T-Linear resolution | Value | Scale | Conversion |
|---|---|---|---|
| 0.01 K per count | 1 | kelvin x100 | °C = raw / 100 - 273.15 |
| 0.1 K per count | 0 | kelvin x10 | °C = raw / 10 - 273.15 |

For example, a raw value of 30000 at 0.01 K per count is 300.00 K, or 26.85 °C.

On radiometric Leptons, the factory default is T-Linear enabled at 0.01 K per count (IDD 4.8.9, 4.8.10). To see what your camera is set to, run raspberrypi_radiometry. It prints the T-Linear state and resolution first, then converts the frame with the matching scale and prints where the coldest and hottest pixels are. With `-p frame.ppm` it also saves the frame as an image with those two pixels marked and labeled. If T-Linear is disabled or its settings cannot be read, it prints raw counts and says they are not temperatures.

On a Lepton 3.5 on a PureThermal Breakout Board with a Raspberry Pi 4, raspberrypi_radiometry read T-Linear `ENABLED` at 0.01 K per count. A room scene read about 18 to 30 °C, and a hand in front of the camera gave a frame maximum of 33.2 to 34.0 °C. These readings were not compared against a calibrated reference.

### AGC

AGC (automatic gain control) processes the video for scene contrast. It is disabled by default (IDD 4.4.1). With AGC on and its default settings (HEQ policy, IDD 4.4.2), the output is scaled for display contrast (on a Lepton 2.x the default output is 8 bits, 0 to 255, IDD 4.4.9), so it no longer holds kelvin values. Leave AGC off to read temperatures. None of the Raspberry Pi examples change the AGC setting.

### Using the SDK directly

The RAD (radiometry) commands need the protection bit 0x4000 added to the command ID (IDD 4.3.2, 4.8.1). The FLIR SDK bundled in [software/raspberrypi_libs](../software/raspberrypi_libs/leptonSDKEmb32PUB) has no RAD module, so raspberrypi_radiometry reads them with `LEP_GetAttribute` and the raw command IDs:

| Command | Get ID | Words | IDD |
|---|---|---|---|
| T-Linear enable state | 0x4EC0 | 2 | 4.8.9 |
| T-Linear resolution | 0x4EC4 | 2 | 4.8.10 |
| Spotmeter region | 0x4ECC | 4 | 4.8.12 |
| Spotmeter value | 0x4ED0 | 4 | 4.8.13 |

The bundled SDK's `LEP_SYS_FFC_SHUTTER_MODE_OBJ_T` declares `explicitCmdToOpen` as a 1-byte `LEP_BOOL`, but the camera sends that field as 32 bits, so `LEP_GetSysFfcShutterModeObj` misreads the two fields after it. raspberrypi_radiometry reads the 16 words with `LEP_GetAttribute` and decodes them itself (see `radiometry.c`).

## Spotmeter

A radiometric Lepton can compute the mean, maximum and minimum temperature of a rectangle (the spotmeter region) itself (IDD 4.8.12, 4.8.13). The spotmeter value get (0x4ED0) returns four 16-bit words: mean, maximum, minimum, and the number of pixels in the region. The temperatures use the same kelvin x10 or x100 scale as the T-Linear resolution.

The default region on a Lepton 3.0 or 3.5 starts at row 59, column 79 and ends at row 60, column 80 (IDD 4.8.12). On the Lepton 3.5 above, the pixel count read back as 4, a 2x2 block at the center.

The spotmeter is read over I2C, separately from the video on SPI. In our test it was read once a second while raspberrypi_video streamed. `./raspberrypi_radiometry -spot` prints the region once and then the spotmeter once a second, without opening the SPI device, so it can run next to raspberrypi_video. It reads both with `LEP_GetAttribute`: 0x4ECC and 4 words for the region (IDD 4.8.12), and 0x4ED0 and 4 words for the value.

## Flat field correction (FFC)

FFC is a correction the Lepton runs to normalize its image. During an FFC it averages a set of frames (8 on a Lepton 3.x, IDD 4.5.10).

The FFC mode is read and set with the SYS FFC Mode Control command (IDD 4.5.16). The factory defaults on radiometric Leptons are:

- Mode `AUTO`: the Lepton starts FFCs itself, based on time or temperature changes.
- Desired FFC period 180000 ms (3 minutes) and desired FFC temperature delta 1.50 K, the time and temperature settings for `AUTO` mode.
- Video freeze during FFC enabled: the video holds still while the FFC runs.

The Lepton 3.5 above read back mode `AUTO`, period 180000 ms and delta 1.50 K.

So with the defaults the Lepton runs FFCs without being asked, and the video holds still during each one.

To run an FFC manually:

- In raspberrypi_video, click the **Perform FFC** button. It needs I2C wired and enabled (see [raspberry-pi-setup.md](raspberry-pi-setup.md)).
- Run `./raspberrypi_radiometry -ffc`. It runs the FFC, waits until the Lepton no longer reports it as busy, then captures the frame.

Both call the SDK's `LEP_RunSysFFCNormalization` (IDD 4.5.17). raspberrypi_radiometry prints the time since the last FFC in its status block.

With the Lepton 3.5 above on a Raspberry Pi 4, 8 of 8 `-ffc` runs, each followed by a plain run, returned a frame (16 of 16 runs) with the CPU governor at `performance`. At the default governor, Lepton 3.x capture can fall behind on a Pi 4: see [Lepton 3.x on a Raspberry Pi 4 falls behind](troubleshooting.md#lepton-3x-on-a-raspberry-pi-4-falls-behind).

## Shutter position

The SYS Shutter Position command (IDD 4.5.15) returns:

| Value | Name |
|---|---|
| -1 | `UNKNOWN` (the IDD says the Lepton returns this when no shutter is attached) |
| 0 | `IDLE` |
| 1 | `OPEN` |
| 2 | `CLOSED` |
| 3 | `BRAKE_ON` |

raspberrypi_radiometry prints it as "Shutter position", with the number in parentheses. On the Lepton 3.5 above it read `IDLE` (0).

## Other ways to read temperatures

- **Python:** [pylepton](https://github.com/groupgets/pylepton) reads frames over SPI: 160x120 from a Lepton 3.x with `Lepton3x`, the default for its `pylepton_capture` command, and 80x60 from a Lepton 2.x with `Lepton2` (`--lepton2`). Its `capture()` returns each pixel's 16-bit value as the Lepton sends it, without scaling, so on a Lepton 2.5 or 3.5 with T-Linear enabled the conversion above applies. pylepton does not use I2C, so it does not read the T-Linear settings.
- **USB:** on a PureThermal board, [PureThermal-UVC-Capture](https://github.com/groupgets/PureThermal-UVC-Capture) has `python/uvc-radiometry.py`, which streams the raw 16-bit (Y16) frames, converts them from hundredths of a kelvin and marks the coldest and hottest points in °F.

## Lepton 3.x resolution (160x120)

A Lepton 3.x sends each frame as four segments, which the program has to put back together into one 160x120 image (see the comment at the top of [lepton_frame.c](../software/raspberrypi_capture/lepton_frame.c)). raspberrypi_video, raspberrypi_capture and raspberrypi_radiometry assume a Lepton 3.x unless started with `-tl 2` for a Lepton 2.x (80x60), and v4l2lepton supports the Lepton 2.x only. See the [Examples table](../README.md#examples) and the [raspberrypi_video README](../software/raspberrypi_video/README.md).
