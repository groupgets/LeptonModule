/*
 * Off-hardware tests for lepton_frame.c: feeds synthetic VoSPI packets
 * through the assembler and checks the resulting image.
 * Build and run with "make test" from software/raspberrypi_capture.
 */

#include <stdio.h>
#include <string.h>
#include "lepton_frame.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

/* Pixel value unique to its position and to the frame's tag, so both the
 * layout and stale data from an earlier frame can be detected. */
static uint16_t pixel_value(int tag, int row, int col)
{
	return (uint16_t)((row * LEPTON_MAX_WIDTH + col + tag * 20000) & 0xffff);
}

/* Builds a video packet. ttt goes in the top bits of the ID. Pixel i of
 * the packet holds pixel_value(tag, row, col). */
static void make_packet(uint8_t *pkt, int ttt, int number, int tag, int row, int col)
{
	int i;
	uint16_t v;

	memset(pkt, 0, VOSPI_PACKET_SIZE);
	pkt[0] = (uint8_t)(((ttt & 0x07) << 4) | ((number >> 8) & 0x0f));
	pkt[1] = (uint8_t)(number & 0xff);
	pkt[2] = 0xab; /* CRC, not checked */
	pkt[3] = 0xcd;
	for (i = 0; i < VOSPI_PACKET_PIXELS; i++) {
		v = pixel_value(tag, row, col + i);
		pkt[2 * i + 4] = v >> 8;
		pkt[2 * i + 5] = v & 0xff;
	}
}

static void make_discard(uint8_t *pkt)
{
	memset(pkt, 0x5a, VOSPI_PACKET_SIZE);
	pkt[0] = 0x0f; /* ID xFxx */
	pkt[1] = 0x37;
}

static enum lepton_feed_result feed_discards(struct lepton_frame *f, int n)
{
	uint8_t pkt[VOSPI_PACKET_SIZE];
	enum lepton_feed_result r = LEPTON_PACKET_DISCARD;
	int i;

	make_discard(pkt);
	for (i = 0; i < n; i++)
		r = lepton_frame_feed(f, pkt);
	return r;
}

/* Feeds a Lepton 2 frame, packets first..last. Returns the last result. */
static enum lepton_feed_result feed_l2(struct lepton_frame *f, int tag, int first, int last)
{
	uint8_t pkt[VOSPI_PACKET_SIZE];
	enum lepton_feed_result r = LEPTON_PACKET_STORED;
	int p;

	for (p = first; p <= last; p++) {
		make_packet(pkt, 0, p, tag, p, 0);
		r = lepton_frame_feed(f, pkt);
	}
	return r;
}

/* Feeds a Lepton 3 segment, skipping packet "skip" (-1 for none). The TTT
 * bits are set to junk on packets other than 20, which the datasheet says
 * to ignore. Returns the result of the last packet. */
static enum lepton_feed_result feed_l3_segment(struct lepton_frame *f, int segment,
					       int tag, int skip)
{
	uint8_t pkt[VOSPI_PACKET_SIZE];
	enum lepton_feed_result r = LEPTON_PACKET_STORED;
	int p;
	int image_segment = (segment >= 1 && segment <= 4) ? segment : 1;
	int row;

	for (p = 0; p < VOSPI_PACKETS_PER_SEGMENT; p++) {
		if (p == skip)
			continue;
		row = (image_segment - 1) * 30 + p / 2;
		make_packet(pkt, p == 20 ? segment : (p * 3) & 0x07, p, tag,
			    row, (p % 2) * 80);
		r = lepton_frame_feed(f, pkt);
	}
	return r;
}

static int image_matches(const struct lepton_frame *f, int tag)
{
	int r;
	int c;

	for (r = 0; r < f->height; r++)
		for (c = 0; c < f->width; c++)
			if (f->image[r][c] != pixel_value(tag, r, c))
				return 0;
	return 1;
}

static void test_init(void)
{
	static struct lepton_frame f;

	printf("init\n");
	CHECK(lepton_frame_init(&f, 2) == 0);
	CHECK(f.width == 80 && f.height == 60);
	CHECK(lepton_frame_init(&f, 3) == 0);
	CHECK(f.width == 160 && f.height == 120);
	CHECK(lepton_frame_init(&f, 1) == -1);
	CHECK(lepton_frame_init(&f, 4) == -1);
}

static void test_l2_basic(void)
{
	static struct lepton_frame f;

	printf("lepton 2: discard packets then one frame\n");
	lepton_frame_init(&f, 2);
	CHECK(feed_discards(&f, 25) == LEPTON_PACKET_DISCARD);
	CHECK(feed_l2(&f, 1, 0, 58) == LEPTON_PACKET_STORED);
	CHECK(feed_l2(&f, 1, 59, 59) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 1));
}

static void test_l2_discard_inside_frame(void)
{
	static struct lepton_frame f;

	printf("lepton 2: discard packets between lines are ignored\n");
	lepton_frame_init(&f, 2);
	feed_l2(&f, 2, 0, 29);
	feed_discards(&f, 3);
	CHECK(feed_l2(&f, 2, 30, 59) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 2));
}

static void test_l2_lost_packet(void)
{
	static struct lepton_frame f;
	uint8_t pkt[VOSPI_PACKET_SIZE];

	printf("lepton 2: lost packet resynchronizes on the next packet 0\n");
	lepton_frame_init(&f, 2);
	feed_l2(&f, 1, 0, 10);
	make_packet(pkt, 0, 12, 1, 12, 0);
	CHECK(lepton_frame_feed(&f, pkt) == LEPTON_PACKET_OUT_OF_SEQUENCE);
	/* The rest of the broken frame must not complete it. */
	CHECK(feed_l2(&f, 1, 13, 59) == LEPTON_PACKET_OUT_OF_SEQUENCE);
	CHECK(feed_l2(&f, 3, 0, 59) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 3));
}

static void test_l2_restart(void)
{
	static struct lepton_frame f;

	printf("lepton 2: packet 0 mid-frame restarts the frame\n");
	lepton_frame_init(&f, 2);
	CHECK(feed_l2(&f, 1, 0, 30) == LEPTON_PACKET_STORED);
	CHECK(feed_l2(&f, 2, 0, 59) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 2));
}

static void test_l2_telemetry_packet(void)
{
	static struct lepton_frame f;
	uint8_t pkt[VOSPI_PACKET_SIZE];

	printf("lepton 2: packet number 60 is out of sequence\n");
	lepton_frame_init(&f, 2);
	make_packet(pkt, 0, 60, 1, 0, 0);
	CHECK(lepton_frame_feed(&f, pkt) == LEPTON_PACKET_OUT_OF_SEQUENCE);
}

static void test_l3_basic(void)
{
	static struct lepton_frame f;
	int s;

	printf("lepton 3: segments 1-4 with discard packets between\n");
	lepton_frame_init(&f, 3);
	feed_discards(&f, 40);
	for (s = 1; s <= 3; s++) {
		CHECK(feed_l3_segment(&f, s, 1, -1) == LEPTON_PACKET_STORED);
		feed_discards(&f, 5);
	}
	CHECK(feed_l3_segment(&f, 4, 1, -1) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 1));
}

static void test_l3_invalid_segments(void)
{
	static struct lepton_frame f;
	int s;

	printf("lepton 3: segment number 0 is dropped\n");
	lepton_frame_init(&f, 3);
	/* Datasheet pattern: 1,2,3,4 then eight zeros, then 1,2,3,4. */
	for (s = 0; s < 8; s++)
		CHECK(feed_l3_segment(&f, 0, 9, -1) == LEPTON_SEGMENT_DROPPED);
	for (s = 1; s <= 4; s++)
		feed_l3_segment(&f, s, 2, -1);
	CHECK(image_matches(&f, 2));

	printf("lepton 3: invalid segment mid-frame drops the frame\n");
	lepton_frame_init(&f, 3);
	feed_l3_segment(&f, 1, 3, -1);
	feed_l3_segment(&f, 2, 3, -1);
	CHECK(feed_l3_segment(&f, 0, 3, -1) == LEPTON_SEGMENT_DROPPED);
	CHECK(feed_l3_segment(&f, 3, 3, -1) == LEPTON_SEGMENT_DROPPED);
	CHECK(feed_l3_segment(&f, 4, 3, -1) == LEPTON_SEGMENT_DROPPED);
	for (s = 1; s <= 4; s++)
		feed_l3_segment(&f, s, 4, -1);
	CHECK(image_matches(&f, 4));

	printf("lepton 3: segment numbers 5-7 are dropped\n");
	lepton_frame_init(&f, 3);
	CHECK(feed_l3_segment(&f, 5, 3, -1) == LEPTON_SEGMENT_DROPPED);
	CHECK(feed_l3_segment(&f, 7, 3, -1) == LEPTON_SEGMENT_DROPPED);
}

static void test_l3_out_of_order(void)
{
	static struct lepton_frame f;
	int s;

	printf("lepton 3: starting mid-frame waits for segment 1\n");
	lepton_frame_init(&f, 3);
	CHECK(feed_l3_segment(&f, 3, 1, -1) == LEPTON_SEGMENT_DROPPED);
	CHECK(feed_l3_segment(&f, 4, 1, -1) == LEPTON_SEGMENT_DROPPED);
	for (s = 1; s <= 3; s++)
		CHECK(feed_l3_segment(&f, s, 2, -1) == LEPTON_PACKET_STORED);
	CHECK(feed_l3_segment(&f, 4, 2, -1) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 2));

	printf("lepton 3: skipped segment drops the frame\n");
	lepton_frame_init(&f, 3);
	feed_l3_segment(&f, 1, 1, -1);
	feed_l3_segment(&f, 2, 1, -1);
	CHECK(feed_l3_segment(&f, 4, 1, -1) == LEPTON_SEGMENT_DROPPED);
	CHECK(feed_l3_segment(&f, 3, 1, -1) == LEPTON_SEGMENT_DROPPED);
	for (s = 1; s <= 4; s++)
		feed_l3_segment(&f, s, 3, -1);
	CHECK(image_matches(&f, 3));

	printf("lepton 3: segment 1 mid-frame restarts the frame\n");
	lepton_frame_init(&f, 3);
	feed_l3_segment(&f, 1, 1, -1);
	feed_l3_segment(&f, 2, 1, -1);
	CHECK(feed_l3_segment(&f, 1, 2, -1) == LEPTON_PACKET_STORED);
	feed_l3_segment(&f, 2, 2, -1);
	feed_l3_segment(&f, 3, 2, -1);
	CHECK(feed_l3_segment(&f, 4, 2, -1) == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 2));
}

static void test_l3_lost_packet(void)
{
	static struct lepton_frame f;
	int s;

	printf("lepton 3: lost packet in segment 2 drops the frame\n");
	lepton_frame_init(&f, 3);
	feed_l3_segment(&f, 1, 1, -1);
	CHECK(feed_l3_segment(&f, 2, 1, 30) == LEPTON_PACKET_OUT_OF_SEQUENCE);
	CHECK(feed_l3_segment(&f, 3, 1, -1) == LEPTON_SEGMENT_DROPPED);
	CHECK(feed_l3_segment(&f, 4, 1, -1) == LEPTON_SEGMENT_DROPPED);
	for (s = 1; s <= 4; s++)
		feed_l3_segment(&f, s, 5, -1);
	CHECK(image_matches(&f, 5));

	printf("lepton 3: lost packet 20 (segment number) drops the segment\n");
	lepton_frame_init(&f, 3);
	CHECK(feed_l3_segment(&f, 1, 1, 20) == LEPTON_PACKET_OUT_OF_SEQUENCE);
	CHECK(feed_l3_segment(&f, 2, 1, -1) == LEPTON_SEGMENT_DROPPED);
}

static void test_l2_ignores_segment_bits(void)
{
	static struct lepton_frame f;
	uint8_t pkt[VOSPI_PACKET_SIZE];
	enum lepton_feed_result r = LEPTON_PACKET_STORED;
	int p;

	printf("lepton 2: TTT bits do not affect assembly\n");
	lepton_frame_init(&f, 2);
	for (p = 0; p < 60; p++) {
		make_packet(pkt, 3, p, 1, p, 0);
		r = lepton_frame_feed(&f, pkt);
	}
	CHECK(r == LEPTON_FRAME_COMPLETE);
	CHECK(image_matches(&f, 1));
}

int main(void)
{
	test_init();
	test_l2_basic();
	test_l2_discard_inside_frame();
	test_l2_lost_packet();
	test_l2_restart();
	test_l2_telemetry_packet();
	test_l2_ignores_segment_bits();
	test_l3_basic();
	test_l3_invalid_segments();
	test_l3_out_of_order();
	test_l3_lost_packet();

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("All checks passed\n");
	return 0;
}
