# FLIR Lepton: compatibility and troubleshooting

This page covers four GroupGets repositories for the FLIR Lepton thermal camera. It says which one fits your hardware, where to find how to read temperatures, and what to check for common problems. Each section links to the detailed documentation.

- [Which repository for which hardware](#which-repository-for-which-hardware)
- [Temperatures and flat field correction (FFC)](#temperatures-and-flat-field-correction-ffc)
- [Common problems: SPI on a Raspberry Pi](#common-problems-spi-on-a-raspberry-pi)
- [Common problems: PureThermal boards over USB](#common-problems-purethermal-boards-over-usb)
- [Where to ask](#where-to-ask)

## Which repository for which hardware

A Lepton reaches the host in one of two ways:

- **SPI (VoSPI):** the Lepton sits on a PureThermal Breakout Board or PureThermal Micro Breakout Board wired to a Raspberry Pi's SPI pins.
- **USB:** a PureThermal board (PureThermal 3, PureThermal Mini Pro JST-SR, PureThermal Mini USB, PureThermal 2 Shielded) reads the Lepton and shows up on the host as a USB webcam (UVC).

| Connection | Host | Repository | What it gives you | Lepton models |
|---|---|---|---|---|
| SPI | Raspberry Pi (Linux) | [pylepton](https://github.com/groupgets/pylepton) | Python library, plus `pylepton_capture` (saves one frame as an image) | Lepton 3.x by default (`Lepton3x`); Lepton 2.x with `Lepton2` or `--lepton2` |
| SPI | Raspberry Pi (Linux) | [LeptonModule](../README.md) | C and C++ examples: `raspberrypi_video` (live Qt viewer), `raspberrypi_capture` (saves one frame), `raspberrypi_radiometry` (temperatures and FFC status), `v4l2lepton` (Lepton as a V4L2 video device); breakout board hardware files | `raspberrypi_video`, `raspberrypi_capture` and `raspberrypi_radiometry`: Lepton 3.x unless started with `-tl 2`. `v4l2lepton`: 80x60 frames (Lepton 2.x) |
| USB | Linux, Raspberry Pi, Windows, macOS | [PureThermal-UVC-Capture](https://github.com/groupgets/PureThermal-UVC-Capture) | Capture examples in Python (libuvc, OpenCV), C (V4L2), C++ (Media Foundation) and Objective-C (AVFoundation) | The board reads the Lepton; temperatures need a radiometric Lepton |
| USB | Desktop Linux and macOS (see its README) | [GetThermal](https://github.com/groupgets/GetThermal) | A Qt thermal camera viewer application. Read its README for its current status | See its README |

The SPI examples open a `/dev/spidev*` device, so they get no frames from a PureThermal board plugged in over USB (`raspberrypi_video` then keeps its red square). The USB repositories need a PureThermal board connected over USB.

raspberrypi_video, raspberrypi_capture and pylepton were tested on a Raspberry Pi 4 and a Raspberry Pi 5, and raspberrypi_radiometry on a Raspberry Pi 4. v4l2lepton was built but not run on hardware. See [Tested hardware](tested-hardware.md). Other hosts were not tested. pylepton imports Python's `fcntl` module, which Windows does not have.

## Temperatures and flat field correction (FFC)

Radiometric Leptons, such as the Lepton 2.5 and 3.5, can output a temperature for each pixel. On a non-radiometric Lepton, such as the Lepton 3.0, the pixel values are not temperatures. At the radiometric factory defaults (T-Linear enabled at 0.01 K per count, AGC off), each 16-bit pixel value is kelvin x 100, so °C = value / 100 - 273.15.

On radiometric Leptons, the factory default FFC mode is automatic: the Lepton runs an FFC on its own after a set time (3 minutes by default) or a temperature change, and the video holds still while it runs. So a short pause in the video now and then can be an FFC.

- **SPI:** [Temperatures, FFC and shutter on the Lepton](radiometry-and-ffc.md) (LeptonModule) explains the conversion, the T-Linear and AGC settings, the spotmeter, FFC and the shutter position, with the [`raspberrypi_radiometry`](../software/raspberrypi_radiometry) example. For Python, see [Temperatures in °C](https://github.com/groupgets/pylepton/blob/master/readme.md#temperatures-in-c) in the pylepton README.
- **USB:** read the raw 16-bit Y16 format. UYVY and the other 8-bit and color formats are images for viewing, not temperatures. [`python/uvc-radiometry.py`](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/python/uvc-radiometry.py) streams Y16 and marks the coldest and hottest points. See [Lepton controls](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#lepton-controls) for gain mode, FFC and the temperature range.

## Common problems: SPI on a Raspberry Pi

For enabling SPI, wiring the breakout board and matching the SPI device to the chip select, see [Raspberry Pi setup](raspberry-pi-setup.md). Problems specific to raspberrypi_video are in the [raspberrypi_video README](../software/raspberrypi_video/README.md#troubleshooting).

### Lepton type does not match the program setting

- **Symptom:** a Lepton 3.0 or 3.5 read as a Lepton 2.x gives scrambled noise, a split image, an 80x60 image or a capture timeout. A Lepton 2.x read as a Lepton 3.x can give no frame at all: the red square stays in `raspberrypi_video`, and `raspberrypi_capture` times out.
- **Cause:** a Lepton 3.x sends each 160x120 frame as four segments, and a Lepton 2.x sends each 80x60 frame whole. The program is set for the other type.
- **Fix:** for a Lepton 3.x, start `raspberrypi_video` and `raspberrypi_capture` without `-tl` (or with `-tl 3`); for a Lepton 2.x, add `-tl 2`. In pylepton, use `Lepton3x` (the default) for a Lepton 3.x, and `Lepton2` or `--lepton2` for a Lepton 2.x. `v4l2lepton` reads 80x60 frames.
- **More:** [Lepton 3.x resolution](radiometry-and-ffc.md#lepton-3x-resolution-160x120), [LeptonModule examples](../README.md#examples).

### No image: the wrong chip select

- **Symptom:** `raspberrypi_video` keeps the red square in the corner, or prints `[WARNING] /dev/spidev0.0 reads only zeros, so no data is arriving from the Lepton.` `raspberrypi_capture` prints `No complete frame within 10 seconds. Check the wiring, the SPI device and the -tl setting.` `pylepton_capture` prints `no valid frame from /dev/spidev0.0 after 20 retries. Check the wiring and the SPI device`.
- **Cause:** the program opens a different SPI device than the one the CS wire is on. `raspberrypi_video`, `raspberrypi_capture`, `raspberrypi_radiometry`, `v4l2lepton` and pylepton open `/dev/spidev0.0` (CE0, pin 24) by default.
- **Fix:** pass the device that matches the wiring: `-sd` for `raspberrypi_video`, `-d` for the other programs. On our test Pis, after pylepton had used one chip select, that pin stayed low at idle, and a program on the other device could then still read the Lepton. Check the device choice on a freshly booted Pi.
- **More:** [SPI device and chip select](raspberry-pi-setup.md#spi-device-and-chip-select).

### Lepton 3.x on a Raspberry Pi 4 falls behind

- **Symptom:** with the wiring and device right, `raspberrypi_capture` times out, `pylepton_capture` prints the "no valid frame" error, or `raspberrypi_video` runs slowly (about 1.5 frames per second in our test).
- **Cause:** at the default `ondemand` CPU governor, the Pi 4 idles at a low clock (600 to 700 MHz in our tests) and the program falls behind the camera. On our Raspberry Pi 5, `raspberrypi_capture` and `raspberrypi_video` kept up at `ondemand`.
- **Fix:** set the governor to `performance` before running. It goes back to `ondemand` on reboot.
  ```
  sudo sh -c "echo performance > /sys/devices/system/cpu/cpufreq/policy0/scaling_governor"
  ```
  In our test, after many failed reads at `ondemand`, capture kept failing after the switch to `performance` until the Lepton was rebooted with an I2C command.

### SPI device not found

- **Symptom:** `Error - Could not open SPI device /dev/spidev0.0: No such file or directory` (`raspberrypi_video`), `Error - Could not open SPI device: No such file or directory` (`v4l2lepton`), `can't open device: No such file or directory` (`raspberrypi_capture`), or `SPI device /dev/spidev0.0 not found. Enable the SPI interface and check that the device path matches the chip select the Lepton is wired to` (pylepton).
- **Cause:** SPI is not enabled, or the device path is wrong.
- **Fix:** run `sudo raspi-config`, select Interface Options > SPI, reboot, and check that `ls /dev/spidev*` lists the device. If pylepton prints `no permission to open SPI device`, add your user to the `spi` group (`sudo usermod -aG spi $USER`) and log in again.
- **More:** [Enable SPI](raspberry-pi-setup.md#enable-spi), [SPI device permissions](raspberry-pi-setup.md#spi-device-permissions).

### The stream stays stuck after lost sync

- **Symptom:** frames stop and do not come back, in raspberrypi_capture too, although the wiring, device and governor are right.
- **Cause:** in our tests the Lepton's video stream stayed stuck until the Lepton was rebooted: once after many lost-sync reads at the `ondemand` governor, once at `performance` after about 30 runs. What triggers it is not known.
- **Fix:** reboot the Lepton. In our tests, the FLIR SDK's `LEP_RunOemReboot` command over I2C (the SDK is in [`software/raspberrypi_libs`](../software/raspberrypi_libs)) brought frames back about 6 seconds later.

### Long SPI wires

Long wires between the breakout board and the Pi can corrupt the SPI signal, which can leave the red square in `raspberrypi_video`: in one report, a 2.5 m cable failed where short wires worked. Keep the wires short; `raspberrypi_video` can lower the SPI clock with `-ss` (10 to 20 MHz, default 20).

## Common problems: PureThermal boards over USB

The [PureThermal-UVC-Capture README](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#troubleshooting) has more detail.

First checks, before any of the entries below:

1. Press the Lepton firmly into its socket on the PureThermal board.
2. Check that the board works as a plain webcam. On Linux, `v4l2-ctl --list-devices` should list it, and a webcam viewer such as guvcview should show an image (see [Quick start](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#quick-start)). If it does, the board and Lepton are sending video, and the entries below can help narrow down the rest.

### The video freezes or the camera stops after a while

- **Symptom:** the image freezes, the camera drops off or stops sending frames after minutes or hours, and replugging the board or rebooting brings it back.
- **Cause:** common causes are a Lepton that is not fully seated in its socket and PureThermal firmware older than 1.3.1. Firmware 1.3.1 resets the Lepton when its stream stalls and resyncs the stream after the host stops and restarts it.
- **Fix:** press the Lepton firmly into its socket, then update the board to the latest [PureThermal firmware release](https://github.com/groupgets/PureThermal-Firmware/releases). If the problem continues on the latest firmware, report it in [PureThermal-Firmware](https://github.com/groupgets/PureThermal-Firmware/issues).

### Lepton controls missing in V4L2

- **Symptom:** `v4l2-ctl -l` lists few Lepton controls, or `uvcdynctrl` prints errors while loading `pt1.xml`.
- **Cause:** the `pt1.xml` mapping was not loaded, or the control is one the Linux `uvcvideo` driver cannot map (it maps controls of 32 bits or less of type integer, boolean, button or menu; 31 mappings in `pt1.xml` are larger or are strings).
- **Fix:** load the mapping with `uvcdynctrl -v -d /dev/video0 -i pt1.xml` on a freshly plugged board: a second load fails every mapping until the board is replugged. Reach the other controls by unit and selector with `uvcdynctrl -G` and `-S`.
- **More:** [uvcdynctrl](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#uvcdynctrl).

### `Access denied` when opening the board

- **Symptom:** `uvc-radiometry.py` or `uvc-deviceinfo.py` reports `Access denied` (libuvc error -3).
- **Cause:** your user may not have permission to open the board over USB.
- **Fix:** on Linux, run with `sudo` or add the udev rule from the README, then unplug the board and plug it in again. On macOS, `sudo` let `uvc-deviceinfo.py` open the board in our tests. Read the README's macOS warning before streaming with it.
- **More:** [Linux](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#python-uvc-radiometrypy-and-uvc-deviceinfopy), [macOS](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#python-uvc-radiometrypy-and-uvc-deviceinfopy-1).

### Several boards at once

On Linux, run one copy of `uvc-radiometry.py` per board. On a Raspberry Pi 4, a second board on the built-in USB ports failed to stream while the first one streamed ("Not enough bandwidth" in `dmesg`). On macOS, stream one board at a time. See the [Linux](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#python-uvc-radiometrypy-and-uvc-deviceinfopy) and [macOS](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#python-uvc-radiometrypy-and-uvc-deviceinfopy-1) sections.

### `uvc_start_streaming failed: -2`

Earlier versions of the Python examples requested Y16 by the groupgets/libuvc fork's format value, which upstream libuvc uses for a different format, and did not check the result. Use the current examples from the repository.

### Raspberry Pi 5: a small black line in the image

Update the Pi 5 bootloader EEPROM (`sudo apt update`, `sudo apt full-upgrade`, `sudo rpi-eeprom-update -a`, then reboot). See [Raspberry Pi 5: small black line in the image](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#raspberry-pi-5-small-black-line-in-the-image), including the check that `CURRENT` matches `LATEST`.

### gstreamer shows a black image with white dots at the bottom

Without a format in the pipeline, gstreamer can pick the raw 16-bit format. Add `video/x-raw,format=UYVY` to the pipeline. See [gstreamer](https://github.com/groupgets/PureThermal-UVC-Capture/blob/master/readme.md#gstreamer-shows-a-black-image-with-white-dots-at-the-bottom).

## Where to ask

- **A bug in an example:** open an issue in the repository the example is in, using its issue form.
- **PureThermal firmware** (flashing, DFU mode, or a fault that continues on the latest firmware): [PureThermal-Firmware issues](https://github.com/groupgets/PureThermal-Firmware/issues).
- **Questions and help from other Lepton users:** the [Lepton community group](https://groups.google.com/g/flir-lepton).
