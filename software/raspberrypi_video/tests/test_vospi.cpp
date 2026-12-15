// Off-hardware checks for the VoSPI packet and segment handling in VoSPI.cpp.
// Feeds synthetic packet streams laid out as described in the FLIR Lepton 3
// datasheet (VoSPI section) and checks what the reader and assembler do.
//
// Build and run: make -C tests

#include <stdio.h>
#include <string.h>
#include <vector>

#include "VoSPI.h"

static int failures = 0;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

typedef std::vector<uint8_t> Packet;

static Packet videoPacket(int packetNumber, int ttt, int segmentTag)
{
	Packet p(VOSPI_PACKET_SIZE, 0);
	p[0] = ((ttt & 0x07) << 4) | ((packetNumber >> 8) & 0x0f);
	p[1] = packetNumber & 0xff;
	// Payload: tag each pixel with its segment and packet so tests can check
	// where a packet ended up. The top bit of the low byte keeps packet 0 of
	// segment tag 0 from being all zeros, as real pixel data is not.
	for (int i = 4; i < VOSPI_PACKET_SIZE; i += 2) {
		p[i] = segmentTag & 0xff;
		p[i + 1] = 0x80 | (packetNumber & 0x7f);
	}
	return p;
}

static Packet discardPacket(uint8_t idLow)
{
	Packet p(VOSPI_PACKET_SIZE, 0xaa);
	p[0] = 0x0f;
	p[1] = idLow;
	return p;
}

// One segment (Lepton 3) or frame (Lepton 2). On a Lepton 3 only packet 20
// carries the segment number in its TTT bits.
static void appendSegment(std::vector<Packet> &stream, int segmentNumber, bool lepton3, int tag)
{
	for (int n = 0; n < VOSPI_PACKETS_PER_SEGMENT; n++) {
		int ttt = (lepton3 && n == VOSPI_SEGMENT_NUMBER_PACKET) ? segmentNumber : 0;
		stream.push_back(videoPacket(n, ttt, tag));
	}
}

static void appendDiscards(std::vector<Packet> &stream, int count)
{
	for (int i = 0; i < count; i++) {
		stream.push_back(discardPacket(0xff));
	}
}

struct RunStats {
	int waiting;
	int inProgress;
	int lostSync;
	int restarted;
	int allZero;
	int segmentsDone;
	int invalidSegments;
	int badSegments;
	int framesComplete;
	std::vector<int> segmentOrder;
};

// Mirrors the read loop in LeptonThread::run(), without SPI and Qt.
static RunStats run(const std::vector<Packet> &stream, bool lepton3)
{
	static uint8_t buffer[VOSPI_PACKET_SIZE * VOSPI_PACKETS_PER_SEGMENT];
	VoSPISegmentReader reader(buffer, lepton3, false);
	VoSPIFrameAssembler assembler;
	RunStats s = RunStats();

	for (size_t i = 0; i < stream.size(); i++) {
		memcpy(reader.nextPacket(), stream[i].data(), VOSPI_PACKET_SIZE);
		switch (reader.accept()) {
		case VoSPISegmentReader::Waiting: s.waiting++; break;
		case VoSPISegmentReader::InProgress: s.inProgress++; break;
		case VoSPISegmentReader::LostSync: s.lostSync++; break;
		case VoSPISegmentReader::Restarted: s.restarted++; break;
		case VoSPISegmentReader::CrcError: break;
		case VoSPISegmentReader::AllZero: s.allZero++; break;
		case VoSPISegmentReader::SegmentDone:
			s.segmentsDone++;
			if (lepton3) {
				s.segmentOrder.push_back(reader.segmentNumber());
				switch (assembler.add(reader.segmentNumber())) {
				case VoSPIFrameAssembler::InvalidSegment: s.invalidSegments++; break;
				case VoSPIFrameAssembler::BadSegment: s.badSegments++; break;
				case VoSPIFrameAssembler::Stored: break;
				case VoSPIFrameAssembler::FrameComplete: s.framesComplete++; break;
				}
			} else {
				s.framesComplete++;
			}
			break;
		}
	}
	return s;
}

static void testPacketHeaderParsing()
{
	Packet p = videoPacket(20, 3, 0);
	CHECK(!vospiIsDiscard(p.data()));
	CHECK(vospiPacketNumber(p.data()) == 20);
	CHECK(vospiSegmentNumber(p.data()) == 3);

	// Bit 15 is not part of the segment number.
	p[0] |= 0x80;
	CHECK(vospiSegmentNumber(p.data()) == 3);

	// The packet number is 12 bits wide, not just the second byte.
	Packet high = videoPacket(0x114, 0, 0);
	CHECK(vospiPacketNumber(high.data()) == 0x114);

	CHECK(vospiIsDiscard(discardPacket(0x00).data()));
	CHECK(vospiIsDiscard(discardPacket(0xff).data()));
}

static void testLepton2Frame()
{
	std::vector<Packet> stream;
	appendDiscards(stream, 5);
	appendSegment(stream, 0, false, 0);
	RunStats s = run(stream, false);
	CHECK(s.waiting == 5);
	CHECK(s.lostSync == 0);
	CHECK(s.framesComplete == 1);
}

// A discard packet whose second ID byte equals the expected packet number
// must not be taken as video data.
static void testDiscardWithMatchingLowByte()
{
	std::vector<Packet> stream;
	stream.push_back(discardPacket(0x00));
	appendSegment(stream, 0, false, 0);
	RunStats s = run(stream, false);
	CHECK(s.waiting == 1);
	CHECK(s.framesComplete == 1);
}

// The Lepton 3 stream order from the datasheet: one unique frame (segments
// 1 to 4) followed by two invalid frames (segment number 0), with discard
// packets between segments. Every segment has to be read out in full.
static void testLepton3SegmentPattern()
{
	std::vector<Packet> stream;
	for (int frame = 0; frame < 3; frame++) {
		const int order[] = {1, 2, 3, 4, 0, 0, 0, 0, 0, 0, 0, 0};
		for (int i = 0; i < 12; i++) {
			appendDiscards(stream, 3);
			appendSegment(stream, order[i], true, frame * 16 + order[i]);
		}
	}
	RunStats s = run(stream, true);
	CHECK(s.lostSync == 0);
	CHECK(s.segmentsDone == 36);
	CHECK(s.invalidSegments == 24);
	CHECK(s.badSegments == 0);
	CHECK(s.framesComplete == 3);
}

// Starting in the middle of the stream: segments 3 and 4 of a frame whose
// start was missed must not be shown as a frame.
static void testLepton3StartMidFrame()
{
	std::vector<Packet> stream;
	appendSegment(stream, 3, true, 0);
	appendSegment(stream, 4, true, 0);
	appendSegment(stream, 1, true, 0);
	appendSegment(stream, 2, true, 0);
	appendSegment(stream, 3, true, 0);
	appendSegment(stream, 4, true, 0);
	RunStats s = run(stream, true);
	CHECK(s.badSegments == 2);
	CHECK(s.framesComplete == 1);
}

// A missing segment drops the frame instead of mixing in an older segment.
static void testLepton3MissingSegment()
{
	std::vector<Packet> stream;
	appendSegment(stream, 1, true, 0);
	appendSegment(stream, 2, true, 0);
	appendSegment(stream, 4, true, 0);
	RunStats s = run(stream, true);
	CHECK(s.badSegments == 1);
	CHECK(s.framesComplete == 0);
}

static void testLostSyncMidSegment()
{
	std::vector<Packet> stream;
	for (int n = 0; n < 10; n++) {
		stream.push_back(videoPacket(n, 0, 0));
	}
	stream.push_back(videoPacket(30, 0, 0));
	appendSegment(stream, 0, false, 0);
	RunStats s = run(stream, false);
	CHECK(s.lostSync == 1);
	CHECK(s.framesComplete == 1);
}

static void testDiscardMidSegment()
{
	std::vector<Packet> stream;
	for (int n = 0; n < 10; n++) {
		stream.push_back(videoPacket(n, 0, 0));
	}
	appendDiscards(stream, 1);
	appendSegment(stream, 0, false, 0);
	RunStats s = run(stream, false);
	CHECK(s.lostSync == 1);
	CHECK(s.framesComplete == 1);
}

// Packet 0 in the middle of a segment starts the segment over and keeps that
// packet, and the buffer ends up holding the new segment.
static void testRestartKeepsPacketZero()
{
	static uint8_t buffer[VOSPI_PACKET_SIZE * VOSPI_PACKETS_PER_SEGMENT];
	VoSPISegmentReader reader(buffer, true, false);
	std::vector<Packet> stream;
	for (int n = 0; n < 10; n++) {
		stream.push_back(videoPacket(n, 0, 7));
	}
	appendSegment(stream, 2, true, 9);

	int restarted = 0, done = 0;
	for (size_t i = 0; i < stream.size(); i++) {
		memcpy(reader.nextPacket(), stream[i].data(), VOSPI_PACKET_SIZE);
		VoSPISegmentReader::Result r = reader.accept();
		if (r == VoSPISegmentReader::Restarted) restarted++;
		if (r == VoSPISegmentReader::SegmentDone) done++;
	}
	CHECK(restarted == 1);
	CHECK(done == 1);
	CHECK(reader.segmentNumber() == 2);
	for (int n = 0; n < VOSPI_PACKETS_PER_SEGMENT; n++) {
		CHECK(vospiPacketNumber(buffer + n * VOSPI_PACKET_SIZE) == n);
		CHECK(buffer[n * VOSPI_PACKET_SIZE + 4] == 9);
	}
}

// The CRC of a known packet, with the expected value computed separately
// as CRC-16 with polynomial 0x1021 and initial value 0 (Python's
// binascii.crc_hqx(data, 0)) over the packet with the top four ID bits and
// the CRC field set to zero.
static void testCrc()
{
	Packet p(VOSPI_PACKET_SIZE, 0);
	p[0] = 0x10;  // TTT = 1
	p[1] = 0x14;  // packet 20
	for (int i = 4; i < VOSPI_PACKET_SIZE; i++) {
		p[i] = i & 0xff;
	}
	CHECK(vospiCrc(p.data()) == 0xc6a0);

	p[2] = 0xc6;
	p[3] = 0xa0;
	CHECK(vospiCrcMatches(p.data()));
	p[100] ^= 0x01;
	CHECK(!vospiCrcMatches(p.data()));
}

static Packet withCrc(Packet p)
{
	uint16_t crc = vospiCrc(p.data());
	p[2] = crc >> 8;
	p[3] = crc & 0xff;
	return p;
}

// With the CRC check on, a corrupted packet ends the segment, and the next
// good segment still comes through.
static void testCrcErrorDropsSegment()
{
	static uint8_t buffer[VOSPI_PACKET_SIZE * VOSPI_PACKETS_PER_SEGMENT];
	VoSPISegmentReader reader(buffer, false, true);
	std::vector<Packet> stream;
	for (int n = 0; n < VOSPI_PACKETS_PER_SEGMENT; n++) {
		Packet p = withCrc(videoPacket(n, 0, 1));
		if (n == 30) {
			p[50] ^= 0x40;
		}
		stream.push_back(p);
	}
	for (int n = 0; n < VOSPI_PACKETS_PER_SEGMENT; n++) {
		stream.push_back(withCrc(videoPacket(n, 0, 2)));
	}

	int crcErrors = 0, done = 0, lost = 0;
	for (size_t i = 0; i < stream.size(); i++) {
		memcpy(reader.nextPacket(), stream[i].data(), VOSPI_PACKET_SIZE);
		VoSPISegmentReader::Result r = reader.accept();
		if (r == VoSPISegmentReader::CrcError) crcErrors++;
		if (r == VoSPISegmentReader::LostSync) lost++;
		if (r == VoSPISegmentReader::SegmentDone) done++;
	}
	CHECK(crcErrors == 1);
	CHECK(lost == 29);  // packets 31 to 59 while waiting for packet 0
	CHECK(done == 1);
	CHECK(buffer[4] == 2);
}

static void appendAllZero(std::vector<Packet> &stream, int count)
{
	for (int i = 0; i < count; i++) {
		stream.push_back(Packet(VOSPI_PACKET_SIZE, 0));
	}
}

static void testAllZeroDetection()
{
	Packet zero(VOSPI_PACKET_SIZE, 0);
	CHECK(vospiIsAllZero(zero.data()));
	CHECK(!vospiIsDiscard(zero.data()));

	// Packet 0 with a zero ID is not all-zero once it carries pixel data,
	// and a single non-zero byte anywhere is enough.
	CHECK(!vospiIsAllZero(videoPacket(0, 0, 1).data()));
	zero[VOSPI_PACKET_SIZE - 1] = 0x01;
	CHECK(!vospiIsAllZero(zero.data()));
}

// A device that reads only zeros (CS wired to the other chip select) used to
// parse every packet as packet 0 and log "Packet 0 in the middle of a
// segment" for each one. Now each one is reported as AllZero, never as a
// segment, and the reader counts the run.
static void testAllZeroStream()
{
	std::vector<Packet> stream;
	appendAllZero(stream, 3000);
	RunStats s = run(stream, true);
	CHECK(s.allZero == 3000);
	CHECK(s.restarted == 0);
	CHECK(s.inProgress == 0);
	CHECK(s.segmentsDone == 0);

	static uint8_t buffer[VOSPI_PACKET_SIZE * VOSPI_PACKETS_PER_SEGMENT];
	VoSPISegmentReader reader(buffer, true, false);
	for (unsigned long i = 1; i <= 3000; i++) {
		memcpy(reader.nextPacket(), stream[0].data(), VOSPI_PACKET_SIZE);
		CHECK(reader.accept() == VoSPISegmentReader::AllZero);
		CHECK(reader.allZeroPackets() == i);
	}

	// Any other packet, even a discard, ends the run.
	memcpy(reader.nextPacket(), discardPacket(0xff).data(), VOSPI_PACKET_SIZE);
	CHECK(reader.accept() == VoSPISegmentReader::Waiting);
	CHECK(reader.allZeroPackets() == 0);
}

// The CRC check would not catch an all-zero packet (its zero CRC field
// matches), so it has to be caught before.
static void testAllZeroWithCrcCheck()
{
	static uint8_t buffer[VOSPI_PACKET_SIZE * VOSPI_PACKETS_PER_SEGMENT];
	VoSPISegmentReader reader(buffer, false, true);
	Packet zero(VOSPI_PACKET_SIZE, 0);
	CHECK(vospiCrcMatches(zero.data()));
	memcpy(reader.nextPacket(), zero.data(), VOSPI_PACKET_SIZE);
	CHECK(reader.accept() == VoSPISegmentReader::AllZero);
}

// Zeros in the middle of a segment drop that segment, and the camera's next
// segment still comes through.
static void testAllZeroMidSegment()
{
	std::vector<Packet> stream;
	for (int n = 0; n < 10; n++) {
		stream.push_back(videoPacket(n, 0, 0));
	}
	appendAllZero(stream, 5);
	appendDiscards(stream, 2);
	appendSegment(stream, 0, false, 0);
	RunStats s = run(stream, false);
	CHECK(s.allZero == 5);
	CHECK(s.restarted == 0);
	CHECK(s.lostSync == 0);
	CHECK(s.framesComplete == 1);
}

int main()
{
	testPacketHeaderParsing();
	testLepton2Frame();
	testDiscardWithMatchingLowByte();
	testLepton3SegmentPattern();
	testLepton3StartMidFrame();
	testLepton3MissingSegment();
	testLostSyncMidSegment();
	testDiscardMidSegment();
	testRestartKeepsPacketZero();
	testCrc();
	testCrcErrorDropsSegment();
	testAllZeroDetection();
	testAllZeroStream();
	testAllZeroWithCrcCheck();
	testAllZeroMidSegment();

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("All VoSPI checks passed\n");
	return 0;
}
