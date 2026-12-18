For the Raspberry Pi models and OS versions this example has been tested on, see [Tested hardware](../../docs/tested-hardware.md#leptonmodule-examples).

First enable the SPI and I2C interfaces on the Pi.
```
sudo raspi-config
```

Install a compiler and the Qt development package. Either Qt 5 or Qt 6 builds it.

Qt 5:
```
sudo apt install build-essential qtbase5-dev
```

Qt 6:
```
sudo apt install build-essential qt6-base-dev
```

To build (will build any SDK dependencies as well), cd to the *LeptonModule/software/raspberrypi_video* folder, then run `qmake && make` for Qt 5, or `qmake6 && make` for Qt 6.

To clean:
```
make sdkclean && make distclean
```

To list the command-line options:
```
./raspberrypi_video -h
```

## Raspberry Pi 1,2,3, & Zero

### Lepton 2.x
To run the program while still in the raspberrypi_video directory, using a FLIR Lepton 2.x camera core use the following code:
```
./raspberrypi_video -tl 2
```

### Lepton 3.x
To run the program while still in the raspberrypi_video directory, using a FLIR Lepton 3.x camera core use the following code:
```
./raspberrypi_video
```

## Raspberry Pi 4

### Lepton 2.x
To run the program while still in the raspberrypi_video directory, using a FLIR Lepton 2.x camera core first use the following code:
```
sudo sh -c "echo performance > /sys/devices/system/cpu/cpufreq/policy0/scaling_governor"
```
Then run this to start the program:
```
./raspberrypi_video -tl 2
```

### Lepton 3.x
To run the program while still in the raspberrypi_video directory, using a FLIR Lepton 3.x camera core first use the following code:
```
sudo sh -c "echo performance > /sys/devices/system/cpu/cpufreq/policy0/scaling_governor"
```
Then run this to start the program:
```
./raspberrypi_video
```

----

In order for the application to run properly, a Lepton camera must be attached in a specific way to the SPI, power, and ground pins of the Raspi's GPIO interface, as well as the I2C SDA/SCL pins:

Lepton's GND pin should be connected to RasPi's ground.
Lepton's CS pin should be connected to RasPi's CE0 pin (pin 24), or to CE1 (pin 26), see below.
Lepton's MISO pin should be connected to RasPI's MISO pin.
Lepton's CLK pin should be connected to RasPI's SCLK pin.
Lepton's VIN pin should be connected to RasPI's 3v3 pin.
Lepton's SDA pin should be connected to RasPI's SDA pin.
Lepton's SCL pin should be connected to RasPI's SCL pin.

The program reads from `/dev/spidev0.0` by default, which is the CE0 chip select. If CS is wired to CE1, add `-sd /dev/spidev0.1`, for example:
```
./raspberrypi_video -sd /dev/spidev0.1
```

## Troubleshooting

The red square in the top-left corner of the window is drawn at startup, before any frame arrives. If it stays, no complete frame has been read from the Lepton. Check the wiring, that `-sd` matches the CS wire, and that `-tl 2` is given for a Lepton 2.x and left out for a Lepton 3.x. Adding `-d 10` prints the read and sync messages to the terminal.

If the SPI device reads only zeros for about a second, as it usually does when CS is wired to the other chip select, the program prints a warning to the terminal naming the device, whatever the `-d` level.
