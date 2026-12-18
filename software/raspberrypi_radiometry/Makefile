TARGET = raspberrypi_radiometry
CAPTURE = ../raspberrypi_capture
RPI_LIBS = ../raspberrypi_libs
LEPTONSDK = $(RPI_LIBS)/leptonSDKEmb32PUB
LIBS = -L$(LEPTONSDK)/Debug -lLEPTON_SDK
CC = gcc
CFLAGS = -g -Wall -I. -I$(CAPTURE) -I$(RPI_LIBS)

.PHONY: default all clean test sdk

default: $(TARGET)
all: default

# lepton_frame.c is built from raspberrypi_capture, not copied.
OBJECTS = $(patsubst %.c, %.o, $(wildcard *.c)) lepton_frame.o
HEADERS = $(wildcard *.h) $(CAPTURE)/lepton_frame.h

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

lepton_frame.o: $(CAPTURE)/lepton_frame.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

.PRECIOUS: $(TARGET) $(OBJECTS)

sdk:
	$(MAKE) -C $(LEPTONSDK)

$(TARGET): $(OBJECTS) | sdk
	$(CC) $(OBJECTS) -Wall $(LIBS) -o $@

test: test/test_radiometry
	./test/test_radiometry

test/test_radiometry: test/test_radiometry.c radiometry.c radiometry.h
	$(CC) $(CFLAGS) test/test_radiometry.c radiometry.c -o $@

clean:
	-rm -f *.o
	-rm -f $(TARGET)
	-rm -f test/test_radiometry
