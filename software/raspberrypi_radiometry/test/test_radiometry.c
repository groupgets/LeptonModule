/*
 * Off-hardware tests for radiometry.c: T-Linear conversions, the names
 * printed for each value, the spotmeter line and the PPM image drawing.
 * Build and run with "make test" from software/raspberrypi_radiometry.
 */

#include <stdio.h>
#include <string.h>
#include "radiometry.h"

static int failures;

#define CHECK(cond) do { \
	if (!(cond)) { \
		printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
		failures++; \
	} \
} while (0)

#define CHECK_NEAR(a, b) CHECK((a) - (b) < 1e-6 && (b) - (a) < 1e-6)

static void test_scale(void)
{
	printf("test_scale\n");
	CHECK(radiometry_scale(RAD_RESOLUTION_0_1) == 10);
	CHECK(radiometry_scale(RAD_RESOLUTION_0_01) == 100);
	CHECK(radiometry_scale(2) == 0);
	CHECK(radiometry_scale(-1) == 0);
}

static void test_celsius_0_01(void)
{
	printf("test_celsius_0_01\n");
	CHECK_NEAR(radiometry_celsius(29315, 100), 20.0);
	CHECK_NEAR(radiometry_celsius(27315, 100), 0.0);
	CHECK_NEAR(radiometry_celsius(31015, 100), 37.0);
	CHECK_NEAR(radiometry_celsius(0, 100), -273.15);
	CHECK_NEAR(radiometry_celsius(65535, 100), 382.2);
}

static void test_celsius_0_1(void)
{
	printf("test_celsius_0_1\n");
	CHECK_NEAR(radiometry_celsius(2932, 10), 20.05);
	CHECK_NEAR(radiometry_celsius(2731, 10), -0.05);
	CHECK_NEAR(radiometry_celsius(3731, 10), 99.95);
	CHECK_NEAR(radiometry_celsius(65535, 10), 6280.35);
}

/* 16 words read from a Lepton 3.5 for the FFC mode object. */
static void test_decode_ffc_mode(void)
{
	const uint16_t words[FFC_MODE_WORD_LENGTH] = {
		1, 0, 0, 0, 1, 0, 0, 0, 3084, 2, 48928, 2, 1, 0, 150, 18
	};
	struct radiometry_ffc_mode m;

	printf("test_decode_ffc_mode\n");
	radiometry_decode_ffc_mode(words, &m);
	CHECK(m.shutter_mode == 1);
	CHECK(m.temp_lockout_state == 0);
	CHECK(m.video_freeze_during_ffc == 1);
	CHECK(m.ffc_desired == 0);
	CHECK(m.elapsed_since_last_ffc == 134156);
	CHECK(m.desired_ffc_period == 180000);
	CHECK(m.explicit_cmd_to_open == 1);
	CHECK(m.desired_ffc_temp_delta == 150);
	CHECK(m.imminent_delay == 18);
}

static void test_format_spot(void)
{
	/* mean, max, min, population */
	const uint16_t words[SPOTMETER_WORD_LENGTH] = {29449, 29460, 29435, 4};
	const uint16_t words_0_1[SPOTMETER_WORD_LENGTH] = {2945, 2946, 2944, 4};
	char buf[96];

	printf("test_format_spot\n");
	radiometry_format_spot(buf, sizeof(buf), words, 100);
	CHECK(strcmp(buf, "Spot: 21.34 °C (min 21.20, max 21.45, 4 pixels)") == 0);
	radiometry_format_spot(buf, sizeof(buf), words_0_1, 10);
	CHECK(strcmp(buf, "Spot: 21.35 °C (min 21.25, max 21.45, 4 pixels)") == 0);
	radiometry_format_spot(buf, sizeof(buf), words, 0);
	CHECK(strcmp(buf, "Spot: 29449 (min 29435, max 29460, 4 pixels)") == 0);
}

/* Small synthetic frame stored with a wider stride, like lepton_frame. */
#define TW 40
#define TH 30
#define TSTRIDE 48
static uint16_t tframe[TH][TSTRIDE];

static void fill_frame(void)
{
	int x;
	int y;

	for (y = 0; y < TH; y++)
		for (x = 0; x < TSTRIDE; x++)
			tframe[y][x] = 29315; /* 20.00 C */
	tframe[5][30] = 26350;  /* -9.65 C, coldest */
	tframe[20][35] = 26350; /* tie, later in row-major order */
	tframe[25][5] = 30713;  /* 33.98 C, hottest */
	tframe[28][38] = 30713; /* tie, later in row-major order */
	tframe[0][45] = 0;      /* outside the width, must be ignored */
}

static void test_find_min_max(void)
{
	struct radiometry_point min;
	struct radiometry_point max;

	printf("test_find_min_max\n");
	fill_frame();
	radiometry_find_min_max(&tframe[0][0], TW, TH, TSTRIDE, &min, &max);
	CHECK(min.x == 30 && min.y == 5 && min.value == 26350);
	CHECK(max.x == 5 && max.y == 25 && max.value == 30713);
}

static void test_gray(void)
{
	printf("test_gray\n");
	CHECK(radiometry_gray(100, 100, 200) == 0);
	CHECK(radiometry_gray(200, 100, 200) == 255);
	CHECK(radiometry_gray(150, 100, 200) == 127);
	CHECK(radiometry_gray(50, 100, 200) == 0);
	CHECK(radiometry_gray(250, 100, 200) == 255);
	CHECK(radiometry_gray(100, 100, 100) == 0);
}

static void test_glyph(void)
{
	const char *ok = "0123456789-.C";
	const uint8_t *g;
	int i;

	printf("test_glyph\n");
	for (i = 0; ok[i]; i++)
		CHECK(radiometry_glyph(ok[i]) != NULL);
	CHECK(radiometry_glyph('A') == NULL);
	CHECK(radiometry_glyph(' ') == NULL);
	CHECK(radiometry_glyph('\0') == NULL);
	g = radiometry_glyph('-');
	CHECK(g[3] == 0x1F && g[0] == 0 && g[6] == 0);
	g = radiometry_glyph('1');
	CHECK(g[6] == 0x0E);
}

static void test_format_label(void)
{
	char buf[16];

	printf("test_format_label\n");
	radiometry_format_label(buf, sizeof(buf), 26350, 100);
	CHECK(strcmp(buf, "-9.65C") == 0);
	radiometry_format_label(buf, sizeof(buf), 30713, 100);
	CHECK(strcmp(buf, "33.98C") == 0);
	radiometry_format_label(buf, sizeof(buf), 2932, 10);
	CHECK(strcmp(buf, "20.05C") == 0);
	radiometry_format_label(buf, sizeof(buf), 8123, 0);
	CHECK(strcmp(buf, "8123") == 0);
}

static void test_label_position(void)
{
	int x;
	int y;

	printf("test_label_position\n");
	/* Room on the right and below */
	radiometry_label_position(100, 100, 50, 18, 640, 480, &x, &y);
	CHECK(x == 104 && y == 104);
	/* Near the right edge: flips to the left */
	radiometry_label_position(620, 100, 50, 18, 640, 480, &x, &y);
	CHECK(x == 566 && y == 104);
	/* Near the bottom edge: flips above */
	radiometry_label_position(100, 470, 50, 18, 640, 480, &x, &y);
	CHECK(x == 104 && y == 448);
	/* Bottom right corner: flips both ways */
	radiometry_label_position(638, 478, 50, 18, 640, 480, &x, &y);
	CHECK(x == 584 && y == 456);
	/* Box wider than the space on either side: kept at the left edge */
	radiometry_label_position(10, 10, 630, 18, 640, 480, &x, &y);
	CHECK(x == 0);
}

static int count_color(const uint8_t *rgb, int n, uint8_t r, uint8_t g, uint8_t b)
{
	int i;
	int count = 0;

	for (i = 0; i < n; i++)
		if (rgb[3 * i] == r && rgb[3 * i + 1] == g && rgb[3 * i + 2] == b)
			count++;
	return count;
}

static void test_render(void)
{
	static uint8_t rgb[TW * PPM_SCALE * TH * PPM_SCALE * 3];
	int w = TW * PPM_SCALE;
	int n = TW * PPM_SCALE * TH * PPM_SCALE;
	const uint8_t *p;

	printf("test_render\n");
	fill_frame();
	radiometry_render(&tframe[0][0], TW, TH, TSTRIDE, 100, rgb);

	/* Background: 20.00 C is between min and max, so mid gray */
	p = &rgb[(0 * w + 0) * 3];
	CHECK(p[0] == radiometry_gray(29315, 26350, 30713) && p[0] == p[1] && p[1] == p[2]);

	/* Cross centers at the middle of each scaled pixel */
	p = &rgb[((5 * 4 + 2) * w + (30 * 4 + 2)) * 3];
	CHECK(p[0] == 0 && p[1] == 0 && p[2] == 255);
	p = &rgb[((25 * 4 + 2) * w + (5 * 4 + 2)) * 3];
	CHECK(p[0] == 255 && p[1] == 0 && p[2] == 0);

	/* Tied pixels later in row-major order get no cross: they keep their
	 * gray level (0 for the coldest, 255 for the hottest). */
	p = &rgb[((20 * 4 + 2) * w + (35 * 4 + 2)) * 3];
	CHECK(p[0] == 0 && p[1] == 0 && p[2] == 0);
	p = &rgb[((28 * 4 + 2) * w + (38 * 4 + 2)) * 3];
	CHECK(p[0] == 255 && p[1] == 255 && p[2] == 255);

	/* Each cross is 2 x 16 pixels in both directions (60 pixels without
	 * the overlap); the labels add text pixels in the same color. */
	CHECK(count_color(rgb, n, 0, 0, 255) > 60);
	CHECK(count_color(rgb, n, 255, 0, 0) > 60);
}

static void test_names(void)
{
	printf("test_names\n");
	CHECK(strcmp(radiometry_enable_name(0), "DISABLED") == 0);
	CHECK(strcmp(radiometry_enable_name(1), "ENABLED") == 0);
	CHECK(strcmp(radiometry_enable_name(2), "UNRECOGNIZED") == 0);

	CHECK(strcmp(radiometry_resolution_name(0), "0.1 K per count") == 0);
	CHECK(strcmp(radiometry_resolution_name(1), "0.01 K per count") == 0);
	CHECK(strcmp(radiometry_resolution_name(2), "UNRECOGNIZED") == 0);

	CHECK(strcmp(radiometry_ffc_mode_name(0), "MANUAL") == 0);
	CHECK(strcmp(radiometry_ffc_mode_name(1), "AUTO") == 0);
	CHECK(strcmp(radiometry_ffc_mode_name(2), "EXTERNAL") == 0);
	CHECK(strcmp(radiometry_ffc_mode_name(3), "UNRECOGNIZED") == 0);

	CHECK(strcmp(radiometry_shutter_position_name(-1), "UNKNOWN") == 0);
	CHECK(strcmp(radiometry_shutter_position_name(0), "IDLE") == 0);
	CHECK(strcmp(radiometry_shutter_position_name(1), "OPEN") == 0);
	CHECK(strcmp(radiometry_shutter_position_name(2), "CLOSED") == 0);
	CHECK(strcmp(radiometry_shutter_position_name(3), "BRAKE_ON") == 0);
	CHECK(strcmp(radiometry_shutter_position_name(4), "UNRECOGNIZED") == 0);
}

int main(void)
{
	test_scale();
	test_celsius_0_01();
	test_celsius_0_1();
	test_decode_ffc_mode();
	test_format_spot();
	test_find_min_max();
	test_gray();
	test_glyph();
	test_format_label();
	test_label_position();
	test_render();
	test_names();

	if (failures) {
		printf("%d check(s) failed\n", failures);
		return 1;
	}
	printf("All tests passed\n");
	return 0;
}
