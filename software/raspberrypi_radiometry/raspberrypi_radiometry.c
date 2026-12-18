/*
 * Reads the Lepton's radiometry and FFC settings over I2C (CCI), captures
 * one frame over SPI and prints the minimum, maximum and center pixel
 * temperatures. Optionally runs an FFC first and saves the frame as CSV or
 * as a PPM image. With -spot it prints the spotmeter once a second instead
 * of capturing a frame.
 */

#include <stdint.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <linux/types.h>
#include <linux/spi/spidev.h>
#include "lepton_frame.h"
#include "radiometry.h"
#include "leptonSDKEmb32PUB/LEPTON_SDK.h"
#include "leptonSDKEmb32PUB/LEPTON_SYS.h"
#include "leptonSDKEmb32PUB/LEPTON_Types.h"

/* Give up when no complete frame arrives within this many seconds. */
#define CAPTURE_TIMEOUT_S 10

/* The bundled SDK has no RAD module, so the T-Linear attributes are read
 * with LEP_GetAttribute and their raw command IDs. FLIR Lepton Software IDD
 * (110-0144-04 Rev 303): RAD module 0x0E00 (4.8.9), T-Linear enable base
 * 0xC0 (4.8.9), T-Linear resolution base 0xC4 (4.8.10), plus the OEM/RAD
 * protection bit 0x4000 (4.3.2). Both are 32-bit enums, 2 words long. */
#define RAD_CID_TLINEAR_ENABLE_STATE 0x4EC0
#define RAD_CID_TLINEAR_RESOLUTION 0x4EC4
#define RAD_ENUM_WORD_LENGTH 2

/* SYS FFC Mode Control get: SYS module 0x0200 + base 0x3C (IDD 4.5.16).
 * Read with LEP_GetAttribute instead of LEP_GetSysFfcShutterModeObj, whose
 * struct does not match the camera's layout (see radiometry.c). */
#define SYS_CID_FFC_SHUTTER_MODE_OBJ 0x023C

/* RAD Spotmeter ROI get, base 0xCC (IDD 4.8.12): startRow, startCol, endRow,
 * endCol, one word each. RAD Spotmeter Value get, base 0xD0 (IDD 4.8.13).
 * Both include the RAD module 0x0E00 and the protection bit 0x4000. */
#define RAD_CID_SPOTMETER_ROI 0x4ECC
#define RAD_SPOTMETER_ROI_WORD_LENGTH 4
#define RAD_CID_SPOTMETER_VALUE 0x4ED0

static void pabort(const char *s)
{
	perror(s);
	abort();
}

static const char *device = "/dev/spidev0.0";
static uint8_t mode;
static uint8_t bits = 8;
static uint32_t speed = 16000000;
static uint16_t delay;

static uint8_t lepton_frame_packet[VOSPI_PACKET_SIZE];
static struct lepton_frame frame;

static LEP_CAMERA_PORT_DESC_T port;

/* Frame size scaled up for the PPM image: 640x480 for a Lepton 3.x. */
static uint8_t ppm_rgb[LEPTON_MAX_WIDTH * PPM_SCALE * LEPTON_MAX_HEIGHT * PPM_SCALE * 3];

static volatile sig_atomic_t stop;

static void handle_sigint(int sig)
{
	(void)sig;
	stop = 1;
}

/* Prints an error for a failed CCI command. Returns 1 on failure. */
static int cci_failed(LEP_RESULT result, const char *what)
{
	if (result == LEP_OK)
		return 0;
	fprintf(stderr, "Can't %s over I2C (LEP_RESULT %d)\n", what, (int)result);
	return 1;
}

/* Prints the status block. Sets *scale to 10 or 100 when T-Linear is
 * enabled and its resolution was read, or to 0 otherwise. Returns the
 * number of failed reads. */
static int print_status(int *scale)
{
	LEP_RESULT result;
	LEP_UINT32 tlinear_enable = 0;
	LEP_UINT32 tlinear_resolution = 0;
	uint16_t ffc_words[FFC_MODE_WORD_LENGTH];
	struct radiometry_ffc_mode ffc;
	LEP_SYS_SHUTTER_POSITION_E shutter;
	LEP_SYS_FPA_TEMPERATURE_CELCIUS_T fpa;
	LEP_SYS_AUX_TEMPERATURE_CELCIUS_T aux;
	int errors = 0;
	int enable_ok;
	int resolution_ok;

	*scale = 0;

	result = LEP_GetAttribute(&port, (LEP_COMMAND_ID)RAD_CID_TLINEAR_ENABLE_STATE,
				  (LEP_ATTRIBUTE_T_PTR)&tlinear_enable, RAD_ENUM_WORD_LENGTH);
	enable_ok = !cci_failed(result, "read the T-Linear enable state");
	errors += !enable_ok;
	if (enable_ok)
		printf("T-Linear: %s (%u)\n",
		       radiometry_enable_name(tlinear_enable), tlinear_enable);

	result = LEP_GetAttribute(&port, (LEP_COMMAND_ID)RAD_CID_TLINEAR_RESOLUTION,
				  (LEP_ATTRIBUTE_T_PTR)&tlinear_resolution, RAD_ENUM_WORD_LENGTH);
	resolution_ok = !cci_failed(result, "read the T-Linear resolution");
	errors += !resolution_ok;
	if (resolution_ok)
		printf("T-Linear resolution: %s (%u)\n",
		       radiometry_resolution_name(tlinear_resolution), tlinear_resolution);

	if (enable_ok && resolution_ok && tlinear_enable == RAD_TLINEAR_ENABLED)
		*scale = radiometry_scale(tlinear_resolution);

	result = LEP_GetAttribute(&port, (LEP_COMMAND_ID)SYS_CID_FFC_SHUTTER_MODE_OBJ,
				  (LEP_ATTRIBUTE_T_PTR)ffc_words, FFC_MODE_WORD_LENGTH);
	if (cci_failed(result, "read the FFC mode")) {
		errors++;
	} else {
		radiometry_decode_ffc_mode(ffc_words, &ffc);
		printf("FFC mode: %s (%d)\n",
		       radiometry_ffc_mode_name(ffc.shutter_mode), (int)ffc.shutter_mode);
		printf("FFC desired: %s (%d)\n",
		       radiometry_enable_name(ffc.ffc_desired), (int)ffc.ffc_desired);
		printf("Time since last FFC: %u ms\n", (unsigned int)ffc.elapsed_since_last_ffc);
		printf("Desired FFC period: %u ms\n", (unsigned int)ffc.desired_ffc_period);
		/* desired_ffc_temp_delta is in kelvin x100 */
		printf("Desired FFC temperature delta: %.2f K\n",
		       ffc.desired_ffc_temp_delta / 100.0);
	}

	result = LEP_GetSysShutterPosition(&port, &shutter);
	if (cci_failed(result, "read the shutter position")) {
		errors++;
	} else {
		printf("Shutter position: %s (%d)\n",
		       radiometry_shutter_position_name(shutter), (int)shutter);
	}

	result = LEP_GetSysFpaTemperatureCelcius(&port, &fpa);
	if (cci_failed(result, "read the FPA temperature"))
		errors++;
	else
		printf("FPA temperature: %.2f °C\n", fpa);

	result = LEP_GetSysAuxTemperatureCelcius(&port, &aux);
	if (cci_failed(result, "read the AUX temperature"))
		errors++;
	else
		printf("AUX temperature: %.2f °C\n", aux);

	return errors;
}

static void transfer(int fd)
{
	int ret;
	uint8_t tx[VOSPI_PACKET_SIZE] = {0, };
	struct spi_ioc_transfer tr = {
		.tx_buf = (unsigned long)tx,
		.rx_buf = (unsigned long)lepton_frame_packet,
		.len = VOSPI_PACKET_SIZE,
		.delay_usecs = delay,
		.speed_hz = speed,
		.bits_per_word = bits,
	};

	ret = ioctl(fd, SPI_IOC_MESSAGE(1), &tr);
	if (ret < 1)
		pabort("can't send spi message");
}

/* Reads packets until frame holds a complete image. Returns 0, or 1 on a
 * timeout. */
static int capture_frame(void)
{
	int ret;
	int fd;
	time_t start;
	enum lepton_feed_result result;

	fd = open(device, O_RDWR);
	if (fd < 0)
	{
		pabort("can't open device");
	}

	ret = ioctl(fd, SPI_IOC_WR_MODE, &mode);
	if (ret == -1)
	{
		pabort("can't set spi mode");
	}

	ret = ioctl(fd, SPI_IOC_RD_MODE, &mode);
	if (ret == -1)
	{
		pabort("can't get spi mode");
	}

	ret = ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &bits);
	if (ret == -1)
	{
		pabort("can't set bits per word");
	}

	ret = ioctl(fd, SPI_IOC_RD_BITS_PER_WORD, &bits);
	if (ret == -1)
	{
		pabort("can't get bits per word");
	}

	ret = ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed);
	if (ret == -1)
	{
		pabort("can't set max speed hz");
	}

	ret = ioctl(fd, SPI_IOC_RD_MAX_SPEED_HZ, &speed);
	if (ret == -1)
	{
		pabort("can't get max speed hz");
	}

	start = time(NULL);
	do {
		if (time(NULL) - start >= CAPTURE_TIMEOUT_S) {
			fprintf(stderr, "No complete frame within %d seconds. "
				"Check the wiring, the SPI device and the -tl setting.\n",
				CAPTURE_TIMEOUT_S);
			close(fd);
			return 1;
		}
		transfer(fd);
		result = lepton_frame_feed(&frame, lepton_frame_packet);
		if (result == LEPTON_PACKET_OUT_OF_SEQUENCE) {
			/* Lost sync: keep /CS deasserted for more than 185 ms so
			 * the Lepton restarts the stream. */
			usleep(200000);
		}
	} while (result != LEPTON_FRAME_COMPLETE);

	close(fd);
	return 0;
}

/* Prints a pixel as degrees Celsius when scale is 10 or 100, or as raw
 * counts when scale is 0, without a newline. */
static void print_pixel(const char *label, uint16_t raw, int scale)
{
	if (scale)
		printf("%s: %.2f °C (raw %u)", label, radiometry_celsius(raw, scale), raw);
	else
		printf("%s: %u", label, raw);
}

static void print_point(const char *label, const struct radiometry_point *p, int scale)
{
	print_pixel(label, p->value, scale);
	printf(" at x %d, y %d\n", p->x, p->y);
}

static void print_raw_note(void)
{
	printf("Raw counts, not temperatures: T-Linear is disabled or its "
	       "settings could not be read.\n");
}

static void print_frame_stats(int scale)
{
	struct radiometry_point min;
	struct radiometry_point max;

	radiometry_find_min_max(&frame.image[0][0], frame.width, frame.height,
				LEPTON_MAX_WIDTH, &min, &max);

	if (!scale)
		print_raw_note();
	print_point("Min", &min, scale);
	print_point("Max", &max, scale);
	print_pixel("Center", frame.image[frame.height / 2][frame.width / 2], scale);
	printf("\n");
}

/* Writes the frame as a binary PPM (P6) image, PPM_SCALE times the frame
 * size. Returns 0, or 1 when the file can't be written. */
static int save_ppm(const char *path, int scale)
{
	int img_w = frame.width * PPM_SCALE;
	int img_h = frame.height * PPM_SCALE;
	size_t size = (size_t)img_w * img_h * 3;
	FILE *f;

	radiometry_render(&frame.image[0][0], frame.width, frame.height,
			  LEPTON_MAX_WIDTH, scale, ppm_rgb);

	f = fopen(path, "wb");
	if (f == NULL) {
		perror(path);
		return 1;
	}
	fprintf(f, "P6\n%d %d\n255\n", img_w, img_h);
	if (fwrite(ppm_rgb, 1, size, f) != size) {
		perror(path);
		fclose(f);
		return 1;
	}
	if (fclose(f) != 0) {
		perror(path);
		return 1;
	}
	printf("Saved %s (%dx%d)\n", path, img_w, img_h);
	return 0;
}

/* Prints the spotmeter ROI once, then the spotmeter value once a second
 * until Ctrl-C. Uses I2C only. Returns the number of failed reads. */
static int run_spotmeter(int scale)
{
	LEP_RESULT result;
	uint16_t roi[RAD_SPOTMETER_ROI_WORD_LENGTH];
	uint16_t spot[SPOTMETER_WORD_LENGTH];
	char line[96];
	int errors = 0;

	result = LEP_GetAttribute(&port, (LEP_COMMAND_ID)RAD_CID_SPOTMETER_ROI,
				  (LEP_ATTRIBUTE_T_PTR)roi, RAD_SPOTMETER_ROI_WORD_LENGTH);
	if (cci_failed(result, "read the spotmeter ROI"))
		errors++;
	else
		printf("Spotmeter ROI: rows %u to %u, columns %u to %u\n",
		       roi[0], roi[2], roi[1], roi[3]);

	if (!scale)
		print_raw_note();

	signal(SIGINT, handle_sigint);
	while (!stop) {
		result = LEP_GetAttribute(&port, (LEP_COMMAND_ID)RAD_CID_SPOTMETER_VALUE,
					  (LEP_ATTRIBUTE_T_PTR)spot, SPOTMETER_WORD_LENGTH);
		if (cci_failed(result, "read the spotmeter value")) {
			errors++;
		} else {
			radiometry_format_spot(line, sizeof(line), spot, scale);
			printf("%s\n", line);
		}
		fflush(stdout);
		sleep(1);
	}
	return errors;
}

/* Writes the frame as CSV, one image row per line. Returns 0, or 1 when the
 * file can't be written. */
static int save_csv(const char *path, int scale)
{
	int i;
	int j;
	FILE *f = fopen(path, "w");

	if (f == NULL) {
		perror(path);
		return 1;
	}
	for (i = 0; i < frame.height; i++) {
		for (j = 0; j < frame.width; j++) {
			if (j > 0)
				fputc(',', f);
			if (scale)
				fprintf(f, "%.2f", radiometry_celsius(frame.image[i][j], scale));
			else
				fprintf(f, "%u", frame.image[i][j]);
		}
		fputc('\n', f);
	}
	if (fclose(f) != 0) {
		perror(path);
		return 1;
	}
	printf("Saved %s (%dx%d, %s)\n", path, frame.width, frame.height,
	       scale ? "°C" : "raw counts");
	return 0;
}

static void print_usage(const char *cmdname)
{
	printf("Usage: %s [OPTION]...\n"
	       "Prints the Lepton's radiometry and FFC status, grabs one frame and\n"
	       "prints its min, max and center temperatures\n"
	       " -h      display this help and exit\n"
	       " -d dev  SPI device [default: /dev/spidev0.0]\n"
	       " -tl x   select type of Lepton\n"
	       "           2 : Lepton 2.x, 80x60\n"
	       "           3 : Lepton 3.x, 160x120 [default]\n"
	       " -ffc    run a flat field correction (FFC) before the capture\n"
	       " -o file save the frame as CSV, one image row per line\n"
	       " -p file save the frame as a PPM image with the coldest and\n"
	       "         hottest pixels marked\n"
	       " -spot   print the spotmeter once a second until Ctrl-C, without\n"
	       "         capturing a frame (I2C only, no SPI)\n"
	       "", cmdname);
}

int main(int argc, char *argv[])
{
	int i;
	int lepton_type = 3;
	int run_ffc = 0;
	const char *csv_path = NULL;
	const char *ppm_path = NULL;
	int spot = 0;
	int scale;
	int errors;
	LEP_RESULT result;

	for (i = 1; i < argc; i++) {
		if (strcmp(argv[i], "-h") == 0) {
			print_usage(argv[0]);
			return 0;
		}
		else if ((strcmp(argv[i], "-d") == 0) && (i + 1 != argc)) {
			device = argv[i + 1];
			i++;
		}
		else if ((strcmp(argv[i], "-tl") == 0) && (i + 1 != argc)) {
			lepton_type = atoi(argv[i + 1]);
			if ((lepton_type != 2) && (lepton_type != 3)) {
				fprintf(stderr, "-tl must be 2 or 3\n");
				return 1;
			}
			i++;
		}
		else if (strcmp(argv[i], "-ffc") == 0) {
			run_ffc = 1;
		}
		else if ((strcmp(argv[i], "-o") == 0) && (i + 1 != argc)) {
			csv_path = argv[i + 1];
			i++;
		}
		else if ((strcmp(argv[i], "-p") == 0) && (i + 1 != argc)) {
			ppm_path = argv[i + 1];
			i++;
		}
		else if (strcmp(argv[i], "-spot") == 0) {
			spot = 1;
		}
		else {
			print_usage(argv[0]);
			return 1;
		}
	}

	if (spot && (csv_path || ppm_path)) {
		fprintf(stderr, "-spot cannot be combined with -o or -p\n");
		print_usage(argv[0]);
		return 1;
	}

	lepton_frame_init(&frame, lepton_type);

	/* I2C port 1 (/dev/i2c-1) at 400 kHz, as in raspberrypi_video */
	result = LEP_OpenPort(1, LEP_CCI_TWI, 400, &port);
	if (result != LEP_OK) {
		fprintf(stderr, "Can't open /dev/i2c-1 (LEP_RESULT %d). Enable I2C with "
			"sudo raspi-config (Interface Options > I2C) and reboot.\n",
			(int)result);
		return 1;
	}

	errors = print_status(&scale);
	if (errors)
		fprintf(stderr, "%d I2C read(s) failed. Check the I2C wiring (SDA, SCL) "
			"and that I2C is enabled.\n", errors);

	if (run_ffc) {
		printf("Running FFC...\n");
		/* LEP_RunSysFFCNormalization polls LEP_GetSysFFCStatus until the
		 * camera no longer reports busy, so it returns after the FFC. */
		result = LEP_RunSysFFCNormalization(&port);
		if (cci_failed(result, "run the FFC"))
			errors++;
		else
			printf("FFC done\n");
	}

	if (spot) {
		errors += run_spotmeter(scale);
		return errors ? 1 : 0;
	}

	printf("spi device: %s\n", device);
	printf("lepton type: %d (%dx%d)\n", lepton_type, frame.width, frame.height);

	if (capture_frame())
		return 1;

	print_frame_stats(scale);

	if (csv_path && save_csv(csv_path, scale))
		return 1;

	if (ppm_path && save_ppm(ppm_path, scale))
		return 1;

	return errors ? 1 : 0;
}
