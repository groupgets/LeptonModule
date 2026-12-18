> **Legacy example, not maintained or tested.** Platform: Arduino. See [../README.md](../README.md) for the status of all legacy examples.

arduino_i2c
-----------
Sends commands to the Lepton over I2C and reads VoSPI packets over SPI with an Arduino (`Lepton.ino`). It does not assemble a frame: a Lepton 2.x frame is 9600 bytes, more RAM than many Arduino boards have.
