/*
 * Assembles Lepton VoSPI packets into a frame.
 *
 * Packet layout (Raw14, telemetry disabled): the 2-byte ID is a zero bit,
 * three TTT bits and a 12-bit packet number. An ID of the form xFxx marks a
 * discard packet. Lepton 2.x sends a frame as packets 0 to 59, one 80-pixel
 * line each. Lepton 3.x sends a frame as four segments of packets 0 to 59;
 * each packet is half a 160-pixel line, and the TTT bits of packet 20 hold
 * the segment number (1 to 4, or 0 for an invalid segment).
 */

#include <string.h>
#include "lepton_frame.h"

int lepton_frame_init(struct lepton_frame *f, int lepton_type)
{
	memset(f, 0, sizeof(*f));
	if (lepton_type == 2) {
		f->width = 80;
		f->height = 60;
	} else if (lepton_type == 3) {
		f->width = 160;
		f->height = 120;
	} else {
		return -1;
	}
	f->lepton_type = lepton_type;
	f->next_segment = 1;
	return 0;
}

static void store_segment(struct lepton_frame *f, int segment)
{
	int p;
	int row;
	int col;

	for (p = 0; p < VOSPI_PACKETS_PER_SEGMENT; p++) {
		if (f->lepton_type == 3) {
			row = (segment - 1) * (VOSPI_PACKETS_PER_SEGMENT / 2) + p / 2;
			col = (p % 2) * VOSPI_PACKET_PIXELS;
		} else {
			row = p;
			col = 0;
		}
		memcpy(&f->image[row][col], f->packets[p], sizeof(f->packets[p]));
	}
}

enum lepton_feed_result lepton_frame_feed(struct lepton_frame *f, const uint8_t *packet)
{
	int number;
	int i;

	if ((packet[0] & 0x0f) == 0x0f)
		return LEPTON_PACKET_DISCARD;

	number = ((packet[0] & 0x0f) << 8) | packet[1];

	/* Packet 0 always starts a new segment, even before the current one
	 * ended. Any other unexpected number means a packet was lost: wait for
	 * the next packet 0. */
	if (number != f->next_packet && number != 0) {
		f->next_packet = 0;
		return LEPTON_PACKET_OUT_OF_SEQUENCE;
	}

	/* A segment only completes after packets 0 to 59 in order, so packet 20
	 * of the same segment always sets this before it is read below. */
	if (number == 20)
		f->segment = (packet[0] >> 4) & 0x07;

	for (i = 0; i < VOSPI_PACKET_PIXELS; i++)
		f->packets[number][i] = (packet[2 * i + 4] << 8) | packet[2 * i + 5];

	f->next_packet = number + 1;
	if (f->next_packet < VOSPI_PACKETS_PER_SEGMENT)
		return LEPTON_PACKET_STORED;

	/* All 60 packets of a segment (Lepton 3) or frame (Lepton 2) read. */
	f->next_packet = 0;

	if (f->lepton_type == 2) {
		store_segment(f, 1);
		return LEPTON_FRAME_COMPLETE;
	}

	if (f->segment == 1)
		f->next_segment = 1;
	if (f->segment < 1 || f->segment > 4 || f->segment != f->next_segment) {
		/* Invalid segment, or a segment of a frame whose start was missed. */
		f->next_segment = 1;
		return LEPTON_SEGMENT_DROPPED;
	}

	store_segment(f, f->segment);
	if (f->segment == 4) {
		f->next_segment = 1;
		return LEPTON_FRAME_COMPLETE;
	}
	f->next_segment = f->segment + 1;
	return LEPTON_PACKET_STORED;
}
