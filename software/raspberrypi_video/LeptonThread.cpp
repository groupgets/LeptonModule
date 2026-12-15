#include <iostream>

#include "LeptonThread.h"

#include "Palettes.h"
#include "SPI.h"
#include "Lepton_I2C.h"
#include "VoSPI.h"

#define FPS 27;
// About one second of all-zero packets, with the 1 ms sleep after each one
#define ALL_ZERO_HINT_PACKETS 1000

LeptonThread::LeptonThread() : QThread()
{
	//
	loglevel = 0;

	//
	typeColormap = 3; // 1:colormap_rainbow  /  2:colormap_grayscale  /  3:colormap_ironblack(default)
	selectedColormap = colormap_ironblack;
	selectedColormapSize = get_size_colormap_ironblack();

	//
	typeLepton = 2; // 2:Lepton 2.x  / 3:Lepton 3.x
	myImageWidth = 80;
	myImageHeight = 60;

	//
	spiDevice = "/dev/spidev0.0"; // CS wired to CE0
	spiSpeed = 20 * 1000 * 1000; // SPI bus speed 20MHz

	//
	checkCrc = false;

	// min/max value for scaling
	autoRangeMin = true;
	autoRangeMax = true;
	rangeMin = 30000;
	rangeMax = 32000;
}

LeptonThread::~LeptonThread() {
}

void LeptonThread::setLogLevel(uint16_t newLoglevel)
{
	loglevel = newLoglevel;
}

void LeptonThread::useColormap(int newTypeColormap)
{
	switch (newTypeColormap) {
	case 1:
		typeColormap = 1;
		selectedColormap = colormap_rainbow;
		selectedColormapSize = get_size_colormap_rainbow();
		break;
	case 2:
		typeColormap = 2;
		selectedColormap = colormap_grayscale;
		selectedColormapSize = get_size_colormap_grayscale();
		break;
	default:
		typeColormap = 3;
		selectedColormap = colormap_ironblack;
		selectedColormapSize = get_size_colormap_ironblack();
		break;
	}
}

void LeptonThread::useLepton(int newTypeLepton)
{
	switch (newTypeLepton) {
	case 3:
		typeLepton = 3;
		myImageWidth = 160;
		myImageHeight = 120;
		break;
	default:
		typeLepton = 2;
		myImageWidth = 80;
		myImageHeight = 60;
	}
}

void LeptonThread::useSpiDevice(const std::string &newSpiDevice)
{
	spiDevice = newSpiDevice;
}

void LeptonThread::useSpiSpeedMhz(unsigned int newSpiSpeed)
{
	spiSpeed = newSpiSpeed * 1000 * 1000;
}

void LeptonThread::useCrcCheck(bool newCheckCrc)
{
	checkCrc = newCheckCrc;
}

void LeptonThread::setAutomaticScalingRange()
{
	autoRangeMin = true;
	autoRangeMax = true;
}

void LeptonThread::useRangeMinValue(uint16_t newMinValue)
{
	autoRangeMin = false;
	rangeMin = newMinValue;
}

void LeptonThread::useRangeMaxValue(uint16_t newMaxValue)
{
	autoRangeMax = false;
	rangeMax = newMaxValue;
}

void LeptonThread::run()
{
	//create the initial image
	myImage = QImage(myImageWidth, myImageHeight, QImage::Format_RGB888);

	const int *colormap = selectedColormap;
	const int colormapSize = selectedColormapSize;
	uint16_t minValue = rangeMin;
	uint16_t maxValue = rangeMax;
	float diff = maxValue - minValue;
	float scale = 255/diff;
	uint16_t n_wrong_segment = 0;
	uint16_t n_zero_value_drop_frame = 0;
	VoSPISegmentReader reader(result, typeLepton == 3, checkCrc);
	VoSPIFrameAssembler assembler;

	//open spi port
	int spiFd = SpiOpenPort(spiDevice, spiSpeed);

	while(true) {

		//read data packets from lepton over SPI until one Lepton 2 frame or
		//one Lepton 3 segment is complete
		int resets = 0;
		VoSPISegmentReader::Result readResult;
		do {
			read(spiFd, reader.nextPacket(), sizeof(uint8_t)*PACKET_SIZE);
			readResult = reader.accept();
			if (readResult == VoSPISegmentReader::CrcError) {
				//the datasheet recommends a resync after a CRC error:
				//deassert /CS and idle the clock for more than 185 msec
				log_message(10, "[ERROR] CRC mismatch, resynchronizing");
				usleep(200000);
				assembler.reset();
				continue;
			}
			if (readResult == VoSPISegmentReader::AllZero) {
				//nothing is driving the bus: most likely the device is not the
				//chip select the Lepton's CS is wired to. Say so once per run of
				//zeros, whatever the log level.
				if (reader.allZeroPackets() == ALL_ZERO_HINT_PACKETS) {
					std::cerr << "[WARNING] " << spiDevice << " reads only zeros, so no data is arriving from the Lepton." << std::endl
					          << "  Check that the Lepton's CS is wired to the chip select for this device" << std::endl
					          << "  (CE0, pin 24, for /dev/spidev0.0; CE1, pin 26, for /dev/spidev0.1)," << std::endl
					          << "  or pass -sd with the device that matches the wiring." << std::endl;
				}
				assembler.reset();
				usleep(1000);
				continue;
			}
			if (readResult == VoSPISegmentReader::Restarted) {
				log_message(10, "[WARNING] Packet 0 in the middle of a segment, starting over");
				continue;
			}
			if ((readResult == VoSPISegmentReader::Waiting) || (readResult == VoSPISegmentReader::LostSync)) {
				resets += 1;
				usleep(1000);
				//Note: we've selected 750 resets as an arbitrary limit, since there should never be 750 "null" packets between two valid transmissions at the current poll rate
				//By polling faster, developers may easily exceed this count, and the down period between frames may then be flagged as a loss of sync
				if(resets == 750) {
					SpiClosePort(spiFd);
					lepton_reboot();
					n_wrong_segment = 0;
					n_zero_value_drop_frame = 0;
					reader.reset();
					assembler.reset();
					usleep(750000);
					spiFd = SpiOpenPort(spiDevice, spiSpeed);
				}
			}
		} while (readResult != VoSPISegmentReader::SegmentDone);
		if(resets >= 30) {
			log_message(3, "done reading, resets: " + std::to_string(resets));
		}


		//
		int iSegmentStart = 1;
		int iSegmentStop;
		if (typeLepton == 3) {
			//every segment is read out in full, including the invalid ones
			//(segment number 0) that follow each valid frame; those are dropped here
			int segmentNumber = reader.segmentNumber();
			VoSPIFrameAssembler::Result segmentResult = assembler.add(segmentNumber);
			if (segmentResult == VoSPIFrameAssembler::InvalidSegment) {
				continue;
			}
			if (segmentResult == VoSPIFrameAssembler::BadSegment) {
				log_message(10, "[ERROR] Wrong segment number " + std::to_string(segmentNumber));
				n_wrong_segment++;
				if ((n_wrong_segment % 12) == 0) {
					log_message(5, "[WARNING] Got wrong segment number continuously " + std::to_string(n_wrong_segment) + " times");
				}
				continue;
			}
			if (n_wrong_segment != 0) {
				log_message(8, "[WARNING] Got wrong segment number continuously " + std::to_string(n_wrong_segment) + " times [RECOVERED] : " + std::to_string(segmentNumber));
				n_wrong_segment = 0;
			}

			//
			memcpy(shelf[segmentNumber - 1], result, sizeof(uint8_t) * PACKET_SIZE*PACKETS_PER_FRAME);
			if (segmentResult != VoSPIFrameAssembler::FrameComplete) {
				continue;
			}
			iSegmentStop = 4;
		}
		else {
			memcpy(shelf[0], result, sizeof(uint8_t) * PACKET_SIZE*PACKETS_PER_FRAME);
			iSegmentStop = 1;
		}

		if ((autoRangeMin == true) || (autoRangeMax == true)) {
			if (autoRangeMin == true) {
				minValue = 65535;
			}
			if (autoRangeMax == true) {
				maxValue = 0;
			}
			for(int iSegment = iSegmentStart; iSegment <= iSegmentStop; iSegment++) {
				for(int i=0;i<FRAME_SIZE_UINT16;i++) {
					//skip the first 2 uint16_t's of every packet, they're 4 header bytes
					if(i % PACKET_SIZE_UINT16 < 2) {
						continue;
					}

					//flip the MSB and LSB at the last second
					uint16_t value = (shelf[iSegment - 1][i*2] << 8) + shelf[iSegment - 1][i*2+1];
					if (value == 0) {
						// Why this value is 0?
						continue;
					}
					if ((autoRangeMax == true) && (value > maxValue)) {
						maxValue = value;
					}
					if ((autoRangeMin == true) && (value < minValue)) {
						minValue = value;
					}
				}
			}
			diff = maxValue - minValue;
			scale = 255/diff;
		}

		int row, column;
		uint16_t value;
		uint16_t valueFrameBuffer;
		QRgb color;
		for(int iSegment = iSegmentStart; iSegment <= iSegmentStop; iSegment++) {
			int ofsRow = 30 * (iSegment - 1);
			for(int i=0;i<FRAME_SIZE_UINT16;i++) {
				//skip the first 2 uint16_t's of every packet, they're 4 header bytes
				if(i % PACKET_SIZE_UINT16 < 2) {
					continue;
				}

				//flip the MSB and LSB at the last second
				valueFrameBuffer = (shelf[iSegment - 1][i*2] << 8) + shelf[iSegment - 1][i*2+1];
				if (valueFrameBuffer == 0) {
					// Why this value is 0?
					n_zero_value_drop_frame++;
					if ((n_zero_value_drop_frame % 12) == 0) {
						log_message(5, "[WARNING] Found zero-value. Drop the frame continuously " + std::to_string(n_zero_value_drop_frame) + " times");
					}
					break;
				}

				//
				value = (valueFrameBuffer - minValue) * scale;
				int ofs_r = 3 * value + 0; if (colormapSize <= ofs_r) ofs_r = colormapSize - 1;
				int ofs_g = 3 * value + 1; if (colormapSize <= ofs_g) ofs_g = colormapSize - 1;
				int ofs_b = 3 * value + 2; if (colormapSize <= ofs_b) ofs_b = colormapSize - 1;
				color = qRgb(colormap[ofs_r], colormap[ofs_g], colormap[ofs_b]);
				if (typeLepton == 3) {
					column = (i % PACKET_SIZE_UINT16) - 2 + (myImageWidth / 2) * ((i % (PACKET_SIZE_UINT16 * 2)) / PACKET_SIZE_UINT16);
					row = i / PACKET_SIZE_UINT16 / 2 + ofsRow;
				}
				else {
					column = (i % PACKET_SIZE_UINT16) - 2;
					row = i / PACKET_SIZE_UINT16;
				}
				myImage.setPixel(column, row, color);
			}
		}

		if (n_zero_value_drop_frame != 0) {
			log_message(8, "[WARNING] Found zero-value. Drop the frame continuously " + std::to_string(n_zero_value_drop_frame) + " times [RECOVERED]");
			n_zero_value_drop_frame = 0;
		}

		//lets emit the signal for update
		emit updateImage(myImage);
	}
	
	//finally, close SPI port just bcuz
	SpiClosePort(spiFd);
}

void LeptonThread::performFFC() {
	//perform FFC
	lepton_perform_ffc();
}

void LeptonThread::log_message(uint16_t level, std::string msg)
{
	if (level <= loglevel) {
		std::cerr << msg << std::endl;
	}
}

