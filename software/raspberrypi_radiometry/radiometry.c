/*
 * Conversions, names and image drawing for the values raspberrypi_radiometry
 * reads from the Lepton. Kept free of I2C and SPI calls so "make test" can
 * check them without a camera.
 */

#include <stdio.h>
#include <string.h>
#include "radiometry.h"
#include "leptonSDKEmb32PUB/LEPTON_SDK.h"
#include "leptonSDKEmb32PUB/LEPTON_SYS.h"

int radiometry_scale(int resolution)
{
	if (resolution == RAD_RESOLUTION_0_1)
		return 10;
	if (resolution == RAD_RESOLUTION_0_01)
		return 100;
	return 0;
}

/* A 32-bit value sent as two words, least significant word first. */
static uint32_t word_pair(const uint16_t *w)
{
	return (uint32_t)w[0] | ((uint32_t)w[1] << 16);
}

/* The camera sends every field up to and including explicitCmdToOpen as 32
 * bits (words 0 to 13), then the two 16-bit fields. The bundled SDK's
 * LEP_SYS_FFC_SHUTTER_MODE_OBJ_T declares explicitCmdToOpen as a 1-byte
 * LEP_BOOL, which does not match, so the words are decoded here by offset. */
void radiometry_decode_ffc_mode(const uint16_t words[FFC_MODE_WORD_LENGTH],
				struct radiometry_ffc_mode *m)
{
	m->shutter_mode = (int32_t)word_pair(&words[0]);
	m->temp_lockout_state = (int32_t)word_pair(&words[2]);
	m->video_freeze_during_ffc = (int32_t)word_pair(&words[4]);
	m->ffc_desired = (int32_t)word_pair(&words[6]);
	m->elapsed_since_last_ffc = word_pair(&words[8]);
	m->desired_ffc_period = word_pair(&words[10]);
	m->explicit_cmd_to_open = word_pair(&words[12]);
	m->desired_ffc_temp_delta = words[14];
	m->imminent_delay = words[15];
}

double radiometry_celsius(uint16_t raw, int scale)
{
	return (double)raw / scale - 273.15;
}

const char *radiometry_enable_name(int enable)
{
	switch (enable) {
	case RAD_TLINEAR_DISABLED: return "DISABLED";
	case RAD_TLINEAR_ENABLED: return "ENABLED";
	default: return "UNRECOGNIZED";
	}
}

const char *radiometry_resolution_name(int resolution)
{
	switch (resolution) {
	case RAD_RESOLUTION_0_1: return "0.1 K per count";
	case RAD_RESOLUTION_0_01: return "0.01 K per count";
	default: return "UNRECOGNIZED";
	}
}

const char *radiometry_ffc_mode_name(int mode)
{
	switch (mode) {
	case LEP_SYS_FFC_SHUTTER_MODE_MANUAL: return "MANUAL";
	case LEP_SYS_FFC_SHUTTER_MODE_AUTO: return "AUTO";
	case LEP_SYS_FFC_SHUTTER_MODE_EXTERNAL: return "EXTERNAL";
	default: return "UNRECOGNIZED";
	}
}

const char *radiometry_shutter_position_name(int position)
{
	switch (position) {
	case LEP_SYS_SHUTTER_POSITION_UNKNOWN: return "UNKNOWN";
	case LEP_SYS_SHUTTER_POSITION_IDLE: return "IDLE";
	case LEP_SYS_SHUTTER_POSITION_OPEN: return "OPEN";
	case LEP_SYS_SHUTTER_POSITION_CLOSED: return "CLOSED";
	case LEP_SYS_SHUTTER_POSITION_BRAKE_ON: return "BRAKE_ON";
	default: return "UNRECOGNIZED";
	}
}

void radiometry_format_spot(char *buf, size_t size,
			    const uint16_t words[SPOTMETER_WORD_LENGTH], int scale)
{
	if (scale)
		snprintf(buf, size, "Spot: %.2f °C (min %.2f, max %.2f, %u pixels)",
			 radiometry_celsius(words[0], scale),
			 radiometry_celsius(words[2], scale),
			 radiometry_celsius(words[1], scale), words[3]);
	else
		snprintf(buf, size, "Spot: %u (min %u, max %u, %u pixels)",
			 words[0], words[2], words[1], words[3]);
}

/* When several pixels share the minimum or maximum value, the first one in
 * row-major order (top row first, left to right) is used. */
void radiometry_find_min_max(const uint16_t *pixels, int width, int height,
			     int stride, struct radiometry_point *min,
			     struct radiometry_point *max)
{
	int x;
	int y;
	uint16_t v;

	min->x = max->x = 0;
	min->y = max->y = 0;
	min->value = max->value = pixels[0];
	for (y = 0; y < height; y++) {
		for (x = 0; x < width; x++) {
			v = pixels[y * stride + x];
			if (v < min->value) {
				min->x = x;
				min->y = y;
				min->value = v;
			}
			if (v > max->value) {
				max->x = x;
				max->y = y;
				max->value = v;
			}
		}
	}
}

uint8_t radiometry_gray(uint16_t raw, uint16_t minval, uint16_t maxval)
{
	if (maxval <= minval || raw <= minval)
		return 0;
	if (raw >= maxval)
		return 255;
	return (uint8_t)((uint32_t)(raw - minval) * 255 / (maxval - minval));
}

static const char glyph_chars[] = "0123456789-.C";
static const uint8_t glyphs[][GLYPH_HEIGHT] = {
	{0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, /* 0 */
	{0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, /* 1 */
	{0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, /* 2 */
	{0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, /* 3 */
	{0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, /* 4 */
	{0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, /* 5 */
	{0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, /* 6 */
	{0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, /* 7 */
	{0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, /* 8 */
	{0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, /* 9 */
	{0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, /* - */
	{0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, /* . */
	{0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, /* C */
};

const uint8_t *radiometry_glyph(char c)
{
	const char *p;

	if (c == '\0')
		return NULL;
	p = strchr(glyph_chars, c);
	return p ? glyphs[p - glyph_chars] : NULL;
}

void radiometry_format_label(char *buf, size_t size, uint16_t raw, int scale)
{
	if (scale)
		snprintf(buf, size, "%.2fC", radiometry_celsius(raw, scale));
	else
		snprintf(buf, size, "%u", raw);
}

/* Cross and label sizes in image pixels. */
#define CROSS_ARM 8         /* arm length from the center */
#define LABEL_GAP 4         /* from the cross center to the label box */
#define FONT_SCALE 2        /* each font pixel is 2x2 image pixels */
#define CHAR_SPACING 2      /* between characters */
#define LABEL_PADDING 2     /* black border around the text */

void radiometry_label_position(int cx, int cy, int box_w, int box_h,
			       int img_w, int img_h, int *box_x, int *box_y)
{
	*box_x = cx + LABEL_GAP;
	if (*box_x + box_w > img_w)
		*box_x = cx - LABEL_GAP - box_w;
	if (*box_x < 0)
		*box_x = 0;

	*box_y = cy + LABEL_GAP;
	if (*box_y + box_h > img_h)
		*box_y = cy - LABEL_GAP - box_h;
	if (*box_y < 0)
		*box_y = 0;
}

static void put_pixel(uint8_t *rgb, int img_w, int img_h, int x, int y,
		      const uint8_t color[3])
{
	uint8_t *p;

	if (x < 0 || y < 0 || x >= img_w || y >= img_h)
		return;
	p = &rgb[(y * img_w + x) * 3];
	p[0] = color[0];
	p[1] = color[1];
	p[2] = color[2];
}

/* Draws a cross two pixels thick, centered between the middle pixels of the
 * point's scaled block. Parts outside the image are clipped. */
static void draw_cross(uint8_t *rgb, int img_w, int img_h, int cx, int cy,
		       const uint8_t color[3])
{
	int i;

	for (i = -CROSS_ARM; i < CROSS_ARM; i++) {
		put_pixel(rgb, img_w, img_h, cx + i, cy - 1, color);
		put_pixel(rgb, img_w, img_h, cx + i, cy, color);
		put_pixel(rgb, img_w, img_h, cx - 1, cy + i, color);
		put_pixel(rgb, img_w, img_h, cx, cy + i, color);
	}
}

static void draw_label(uint8_t *rgb, int img_w, int img_h, int cx, int cy,
		       const char *text, const uint8_t color[3])
{
	static const uint8_t black[3] = {0, 0, 0};
	int n = (int)strlen(text);
	int char_w = GLYPH_WIDTH * FONT_SCALE + CHAR_SPACING;
	int box_w = n * char_w - CHAR_SPACING + 2 * LABEL_PADDING;
	int box_h = GLYPH_HEIGHT * FONT_SCALE + 2 * LABEL_PADDING;
	int bx;
	int by;
	int i;
	int x;
	int y;
	const uint8_t *g;

	radiometry_label_position(cx, cy, box_w, box_h, img_w, img_h, &bx, &by);
	for (y = 0; y < box_h; y++)
		for (x = 0; x < box_w; x++)
			put_pixel(rgb, img_w, img_h, bx + x, by + y, black);

	for (i = 0; i < n; i++) {
		g = radiometry_glyph(text[i]);
		if (g == NULL)
			continue;
		for (y = 0; y < GLYPH_HEIGHT * FONT_SCALE; y++)
			for (x = 0; x < GLYPH_WIDTH * FONT_SCALE; x++)
				if (g[y / FONT_SCALE] & (0x10 >> (x / FONT_SCALE)))
					put_pixel(rgb, img_w, img_h,
						  bx + LABEL_PADDING + i * char_w + x,
						  by + LABEL_PADDING + y, color);
	}
}

void radiometry_render(const uint16_t *pixels, int width, int height,
		       int stride, int scale, uint8_t *rgb)
{
	static const uint8_t blue[3] = {0, 0, 255};
	static const uint8_t red[3] = {255, 0, 0};
	struct radiometry_point min;
	struct radiometry_point max;
	int img_w = width * PPM_SCALE;
	int img_h = height * PPM_SCALE;
	int x;
	int y;
	uint8_t g;
	uint8_t *p;
	char label[16];

	radiometry_find_min_max(pixels, width, height, stride, &min, &max);

	/* Nearest neighbour: each frame pixel becomes a PPM_SCALE square. */
	for (y = 0; y < img_h; y++) {
		for (x = 0; x < img_w; x++) {
			g = radiometry_gray(pixels[(y / PPM_SCALE) * stride + x / PPM_SCALE],
					    min.value, max.value);
			p = &rgb[(y * img_w + x) * 3];
			p[0] = p[1] = p[2] = g;
		}
	}

	draw_cross(rgb, img_w, img_h, min.x * PPM_SCALE + PPM_SCALE / 2,
		   min.y * PPM_SCALE + PPM_SCALE / 2, blue);
	draw_cross(rgb, img_w, img_h, max.x * PPM_SCALE + PPM_SCALE / 2,
		   max.y * PPM_SCALE + PPM_SCALE / 2, red);

	radiometry_format_label(label, sizeof(label), min.value, scale);
	draw_label(rgb, img_w, img_h, min.x * PPM_SCALE + PPM_SCALE / 2,
		   min.y * PPM_SCALE + PPM_SCALE / 2, label, blue);
	radiometry_format_label(label, sizeof(label), max.value, scale);
	draw_label(rgb, img_w, img_h, max.x * PPM_SCALE + PPM_SCALE / 2,
		   max.y * PPM_SCALE + PPM_SCALE / 2, label, red);
}
