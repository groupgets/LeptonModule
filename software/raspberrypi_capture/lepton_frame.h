#ifndef LEPTON_FRAME_H
#define LEPTON_FRAME_H

#include <stdint.h>

/* One VoSPI packet in Raw14 mode with telemetry disabled: 4 header bytes
 * (2-byte ID, 2-byte CRC) and 80 pixels of 2 bytes each. */
#define VOSPI_PACKET_SIZE 164
#define VOSPI_PACKET_PIXELS 80
#define VOSPI_PACKETS_PER_SEGMENT 60

#define LEPTON_MAX_WIDTH 160
#define LEPTON_MAX_HEIGHT 120

enum lepton_feed_result {
	LEPTON_PACKET_DISCARD,  /* discard packet, ignored */
	LEPTON_PACKET_OUT_OF_SEQUENCE, /* unexpected packet number, segment restarted */
	LEPTON_PACKET_STORED,   /* packet stored, frame not complete yet */
	LEPTON_SEGMENT_DROPPED, /* segment complete but invalid or out of order */
	LEPTON_FRAME_COMPLETE   /* image[] holds a full frame */
};

struct lepton_frame {
	int lepton_type;        /* 2 or 3 */
	int width;              /* 80 or 160 */
	int height;             /* 60 or 120 */
	int next_packet;        /* packet number expected next in this segment */
	int segment;            /* segment number read from packet 20 (Lepton 3) */
	int next_segment;       /* segment number expected next (Lepton 3) */
	uint16_t packets[VOSPI_PACKETS_PER_SEGMENT][VOSPI_PACKET_PIXELS];
	uint16_t image[LEPTON_MAX_HEIGHT][LEPTON_MAX_WIDTH];
};

/* lepton_type is 2 (80x60) or 3 (160x120). Returns 0, or -1 for any other type. */
int lepton_frame_init(struct lepton_frame *f, int lepton_type);

/* Feed one VOSPI_PACKET_SIZE-byte packet in the order it was read. */
enum lepton_feed_result lepton_frame_feed(struct lepton_frame *f, const uint8_t *packet);

#endif
