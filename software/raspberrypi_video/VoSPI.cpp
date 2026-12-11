#include "VoSPI.h"

#include <string.h>

bool vospiIsDiscard(const uint8_t *packet)
{
	return (packet[0] & 0x0f) == 0x0f;
}

bool vospiIsAllZero(const uint8_t *packet)
{
	for (int i = 0; i < VOSPI_PACKET_SIZE; i++) {
		if (packet[i] != 0) {
			return false;
		}
	}
	return true;
}

int vospiPacketNumber(const uint8_t *packet)
{
	return ((packet[0] & 0x0f) << 8) | packet[1];
}

int vospiSegmentNumber(const uint8_t *packet)
{
	return (packet[0] >> 4) & 0x07;
}

static uint16_t crcAddByte(uint16_t crc, uint8_t byte)
{
	crc ^= (uint16_t)byte << 8;
	for (int bit = 0; bit < 8; bit++) {
		if (crc & 0x8000) {
			crc = (crc << 1) ^ 0x1021;
		} else {
			crc <<= 1;
		}
	}
	return crc;
}

uint16_t vospiCrc(const uint8_t *packet)
{
	uint16_t crc = 0;
	crc = crcAddByte(crc, packet[0] & 0x0f);
	crc = crcAddByte(crc, packet[1]);
	crc = crcAddByte(crc, 0);
	crc = crcAddByte(crc, 0);
	for (int i = 4; i < VOSPI_PACKET_SIZE; i++) {
		crc = crcAddByte(crc, packet[i]);
	}
	return crc;
}

bool vospiCrcMatches(const uint8_t *packet)
{
	uint16_t received = (packet[2] << 8) | packet[3];
	return vospiCrc(packet) == received;
}


VoSPISegmentReader::VoSPISegmentReader(uint8_t *buffer, bool lepton3, bool checkCrc)
	: buffer(buffer), lepton3(lepton3), checkCrc(checkCrc), expectedPacket(0), segment(-1), allZeroRun(0)
{
}

void VoSPISegmentReader::reset()
{
	expectedPacket = 0;
	segment = -1;
}

uint8_t *VoSPISegmentReader::nextPacket()
{
	return buffer + VOSPI_PACKET_SIZE * expectedPacket;
}

VoSPISegmentReader::Result VoSPISegmentReader::accept()
{
	uint8_t *packet = nextPacket();

	// Checked before the packet number: an all-zero packet would otherwise
	// pass as packet 0 (and, with its zero CRC field, pass the CRC check).
	if (vospiIsAllZero(packet)) {
		allZeroRun++;
		reset();
		return AllZero;
	}
	allZeroRun = 0;

	if (vospiIsDiscard(packet)) {
		if (expectedPacket == 0) {
			return Waiting;
		}
		reset();
		return LostSync;
	}

	if (checkCrc && !vospiCrcMatches(packet)) {
		reset();
		return CrcError;
	}

	int packetNumber = vospiPacketNumber(packet);
	if (packetNumber != expectedPacket) {
		if (packetNumber == 0) {
			// A new segment started: keep this packet as its first one.
			memmove(buffer, packet, VOSPI_PACKET_SIZE);
			segment = -1;
			expectedPacket = 1;
			return Restarted;
		}
		reset();
		return LostSync;
	}

	if (packetNumber == 0) {
		segment = -1;
	}
	if (lepton3 && (packetNumber == VOSPI_SEGMENT_NUMBER_PACKET)) {
		segment = vospiSegmentNumber(packet);
	}

	expectedPacket++;
	if (expectedPacket < VOSPI_PACKETS_PER_SEGMENT) {
		return InProgress;
	}
	expectedPacket = 0;
	return SegmentDone;
}

int VoSPISegmentReader::segmentNumber() const
{
	return segment;
}

unsigned long VoSPISegmentReader::allZeroPackets() const
{
	return allZeroRun;
}


VoSPIFrameAssembler::VoSPIFrameAssembler() : nextSegment(1)
{
}

void VoSPIFrameAssembler::reset()
{
	nextSegment = 1;
}

VoSPIFrameAssembler::Result VoSPIFrameAssembler::add(int segmentNumber)
{
	if (segmentNumber == 0) {
		reset();
		return InvalidSegment;
	}
	if ((segmentNumber < 1) || (4 < segmentNumber)) {
		reset();
		return BadSegment;
	}
	if (segmentNumber != nextSegment) {
		if (segmentNumber != 1) {
			reset();
			return BadSegment;
		}
		// Segment 1 always starts a new frame.
		nextSegment = 1;
	}
	if (segmentNumber == 4) {
		reset();
		return FrameComplete;
	}
	nextSegment = segmentNumber + 1;
	return Stored;
}
