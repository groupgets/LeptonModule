/*
Copyright (c) 2014, Pure Engineering LLC
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright notice, this
  list of conditions and the following disclaimer.

* Redistributions in binary form must reproduce the above copyright notice,
  this list of conditions and the following disclaimer in the documentation
  and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
*/

#include <stdint.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <time.h>
#include <sys/ioctl.h>
#include <linux/types.h>
#include <linux/spi/spidev.h>
#include <limits.h>
#include "lepton_frame.h"

/* Give up when no complete frame arrives within this many seconds. */
#define CAPTURE_TIMEOUT_S 10

static void pabort(const char *s)
{
	perror(s);
	abort();
}

static const char *device = "/dev/spidev0.1";
static uint8_t mode;
static uint8_t bits = 8;
static uint32_t speed = 16000000;
static uint16_t delay;

static uint8_t lepton_frame_packet[VOSPI_PACKET_SIZE];
static struct lepton_frame frame;

static void save_pgm_file(void)
{
	int i;
	int j;
	unsigned int maxval = 0;
	unsigned int minval = UINT_MAX;
	char image_name[32];
	int image_index = 0;

	do {
		sprintf(image_name, "IMG_%.4d.pgm", image_index);
		image_index += 1;
		if (image_index > 9999) 
		{
			image_index = 0;
			break;
		}

	} while (access(image_name, F_OK) == 0);

	FILE *f = fopen(image_name, "w");
	if (f == NULL)
	{
		printf("Error opening file!\n");
		exit(1);
	}

	printf("Calculating min/max values for proper scaling...\n");
	for(i=0;i<frame.height;i++)
	{
		for(j=0;j<frame.width;j++)
		{
			if (frame.image[i][j] > maxval) {
				maxval = frame.image[i][j];
			}
			if (frame.image[i][j] < minval) {
				minval = frame.image[i][j];
			}
		}
	}
	printf("maxval = %u\n",maxval);
	printf("minval = %u\n",minval);
	
	/* PGM needs a maximum value of at least 1, even for a uniform image. */
	fprintf(f,"P2\n%d %d\n%u\n",frame.width,frame.height,
		maxval > minval ? maxval-minval : 1);
	for(i=0;i<frame.height;i++)
	{
		for(j=0;j<frame.width;j++)
		{
			fprintf(f,"%u ", frame.image[i][j] - minval);
		}
		fprintf(f,"\n");
	}
	fprintf(f,"\n\n");

	fclose(f);
	printf("Saved %s (%dx%d)\n", image_name, frame.width, frame.height);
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

static void print_usage(const char *cmdname)
{
	printf("Usage: %s [OPTION]...\n"
	       "Grabs one frame from the Lepton and saves it as IMG_nnnn.pgm\n"
	       " -h      display this help and exit\n"
	       " -d dev  SPI device [default: /dev/spidev0.1]\n"
	       " -tl x   select type of Lepton\n"
	       "           2 : Lepton 2.x, 80x60 [default]\n"
	       "           3 : Lepton 3.x, 160x120\n"
	       "", cmdname);
}

int main(int argc, char *argv[])
{
	int ret = 0;
	int fd;
	int i;
	int lepton_type = 2;
	time_t start;
	enum lepton_feed_result result;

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
		else {
			print_usage(argv[0]);
			return 1;
		}
	}

	lepton_frame_init(&frame, lepton_type);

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

	printf("spi device: %s\n", device);
	printf("spi mode: %d\n", mode);
	printf("bits per word: %d\n", bits);
	printf("max speed: %d Hz (%d KHz)\n", speed, speed/1000);
	printf("lepton type: %d (%dx%d)\n", lepton_type, frame.width, frame.height);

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

	save_pgm_file();

	return 0;
}
