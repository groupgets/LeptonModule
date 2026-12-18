#ifndef RADIOMETRY_H
#define RADIOMETRY_H

#include <stddef.h>
#include <stdint.h>

/* RAD T-Linear enable state and resolution values, from the FLIR Lepton
 * Software IDD (110-0144-04 Rev 303), sections 4.8.9 and 4.8.10. */
#define RAD_TLINEAR_DISABLED 0
#define RAD_TLINEAR_ENABLED 1
#define RAD_RESOLUTION_0_1 0   /* 0.1 K per count */
#define RAD_RESOLUTION_0_01 1  /* 0.01 K per count */

/* SYS FFC Mode Control object (IDD 4.5.16), decoded from the 16 words the
 * camera sends. */
#define FFC_MODE_WORD_LENGTH 16

struct radiometry_ffc_mode {
	int32_t shutter_mode;          /* LEP_SYS_FFC_SHUTTER_MODE_E */
	int32_t temp_lockout_state;
	int32_t video_freeze_during_ffc;
	int32_t ffc_desired;           /* 0 disabled, 1 enabled */
	uint32_t elapsed_since_last_ffc; /* in milliseconds */
	uint32_t desired_ffc_period;   /* in milliseconds */
	uint32_t explicit_cmd_to_open;
	uint16_t desired_ffc_temp_delta; /* in kelvin x100 */
	uint16_t imminent_delay;       /* in frames */
};

/* Fills m from the 16 words read for the FFC mode object. */
void radiometry_decode_ffc_mode(const uint16_t words[FFC_MODE_WORD_LENGTH],
				struct radiometry_ffc_mode *m);

/* Counts per kelvin for a T-Linear resolution value: 10 or 100, or 0 for an
 * unknown value. */
int radiometry_scale(int resolution);

/* Converts a T-Linear pixel value to degrees Celsius: raw / scale - 273.15. */
double radiometry_celsius(uint16_t raw, int scale);

/* Names for printing. An unknown value returns "UNRECOGNIZED". */
const char *radiometry_enable_name(int enable);
const char *radiometry_resolution_name(int resolution);
const char *radiometry_ffc_mode_name(int mode);
const char *radiometry_shutter_position_name(int position);

/* RAD Spotmeter Value (IDD 4.8.13): mean, max, min and population, one
 * word each. Temperatures use the T-Linear scale. */
#define SPOTMETER_WORD_LENGTH 4

/* Formats the spotmeter words as one line without a newline, in degrees
 * Celsius when scale is 10 or 100, or as raw values when scale is 0. */
void radiometry_format_spot(char *buf, size_t size,
			    const uint16_t words[SPOTMETER_WORD_LENGTH], int scale);

/* A pixel and its location: x is the column and y the row, 0-based from the
 * top left. */
struct radiometry_point {
	int x;
	int y;
	uint16_t value;
};

/* Finds the coldest and hottest pixels of a width x height image whose rows
 * are stride values apart. */
void radiometry_find_min_max(const uint16_t *pixels, int width, int height,
			     int stride, struct radiometry_point *min,
			     struct radiometry_point *max);

/* Maps raw to a gray level from 0 (minval) to 255 (maxval). */
uint8_t radiometry_gray(uint16_t raw, uint16_t minval, uint16_t maxval);

/* 5x7 font: returns 7 rows of 5 bits (bit 4 is the leftmost column) for a
 * digit, '-', '.' or 'C', or NULL for any other character. */
#define GLYPH_WIDTH 5
#define GLYPH_HEIGHT 7
const uint8_t *radiometry_glyph(char c);

/* Formats a marker label: degrees Celsius with two decimals and a 'C' when
 * scale is 10 or 100, or the raw value when scale is 0. */
void radiometry_format_label(char *buf, size_t size, uint16_t raw, int scale);

/* Places a box_w x box_h label box next to a cross centered at (cx, cy):
 * below and to the right, or flipped to the left or above when it would
 * leave the img_w x img_h image. */
void radiometry_label_position(int cx, int cy, int box_w, int box_h,
			       int img_w, int img_h, int *box_x, int *box_y);

/* The PPM image is the frame scaled up this many times. */
#define PPM_SCALE 4

/* Renders the image as 8-bit RGB into rgb, which must hold
 * (width * PPM_SCALE) * (height * PPM_SCALE) * 3 bytes: grayscale from the
 * frame's min (dark) to max (bright), a blue cross and label on the coldest
 * pixel and a red cross and label on the hottest. */
void radiometry_render(const uint16_t *pixels, int width, int height,
		       int stride, int scale, uint8_t *rgb);

#endif
