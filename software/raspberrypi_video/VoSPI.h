#ifndef VOSPI_H
#define VOSPI_H

#include <stdint.h>

// VoSPI packet layout for Raw14 video with telemetry disabled (the default):
// a 2-byte ID, a 2-byte CRC and 160 bytes of payload (80 pixels).
// A Lepton 2 frame, or one Lepton 3 segment, is 60 packets.
#define VOSPI_PACKET_SIZE 164
#define VOSPI_PACKETS_PER_SEGMENT 60
// On a Lepton 3, the segment number is carried in packet 20 only.
#define VOSPI_SEGMENT_NUMBER_PACKET 20

// A discard packet has an ID of the form xFxx.
bool vospiIsDiscard(const uint8_t *packet);

// True when all 164 bytes are zero. A Lepton sends discard packets when it
// has no video, and video packets carry pixel data, so a run of all-zero
// packets means nothing is driving the bus: an SPI device whose chip select
// is not the one the Lepton's CS is wired to usually reads all zeros.
bool vospiIsAllZero(const uint8_t *packet);

// The packet number is the low 12 bits of the ID.
int vospiPacketNumber(const uint8_t *packet);

// The TTT bits (bits 14-12 of the ID). Only meaningful in packet 20 of a
// Lepton 3 segment: 1 to 4 for a valid segment, 0 for an invalid segment
// that must be read out and then discarded.
int vospiSegmentNumber(const uint8_t *packet);

// CRC over the whole packet with x^16 + x^12 + x^5 + 1, where the four most
// significant bits of the ID and the 16 bits of the CRC field count as zero.
uint16_t vospiCrc(const uint8_t *packet);
bool vospiCrcMatches(const uint8_t *packet);

// Collects the packets of one Lepton 2 frame or one Lepton 3 segment.
// The caller reads one packet into nextPacket() and then calls accept().
class VoSPISegmentReader
{
public:
	enum Result {
		Waiting,      // discard packet while waiting for packet 0
		InProgress,   // packet stored, more to come
		LostSync,     // unexpected packet in the middle of a segment
		Restarted,    // packet 0 in the middle of a segment: started over
		CrcError,     // CRC check enabled and the packet failed it
		AllZero,      // all-zero packet: dropped, segment started over
		SegmentDone   // all 60 packets stored in the buffer
	};

	VoSPISegmentReader(uint8_t *buffer, bool lepton3, bool checkCrc);

	uint8_t *nextPacket();
	Result accept();
	void reset();

	// After SegmentDone on a Lepton 3: the segment number read from packet 20.
	int segmentNumber() const;

	// How many all-zero packets in a row accept() has seen, up to and
	// including the last one. Any other packet sets it back to 0.
	unsigned long allZeroPackets() const;

private:
	uint8_t *buffer;
	bool lepton3;
	bool checkCrc;
	int expectedPacket;
	int segment;
	unsigned long allZeroRun;
};

// Decides what to do with each completed Lepton 3 segment so that a frame is
// only shown once segments 1, 2, 3 and 4 have arrived in that order.
class VoSPIFrameAssembler
{
public:
	enum Result {
		InvalidSegment,  // segment number 0: read out, then ignored
		BadSegment,      // segment number out of range or out of order
		Stored,          // keep this segment, frame not complete yet
		FrameComplete    // this was segment 4 of an in-order frame
	};

	VoSPIFrameAssembler();
	Result add(int segmentNumber);
	void reset();

private:
	int nextSegment;
};

#endif
