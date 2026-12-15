
TARGET = raspberrypi_capture
LIBS = -lm
CC = gcc
CFLAGS = -g -Wall

.PHONY: default all clean test

default: $(TARGET)
all: default

OBJECTS = $(patsubst %.c, %.o, $(wildcard *.c))
HEADERS = $(wildcard *.h)

%.o: %.c $(HEADERS)
	$(CC) $(CFLAGS) -c $< -o $@

.PRECIOUS: $(TARGET) $(OBJECTS)

$(TARGET): $(OBJECTS)
	$(CC) $(OBJECTS) -Wall $(LIBS) -o $@

test: test/test_lepton_frame
	./test/test_lepton_frame

test/test_lepton_frame: test/test_lepton_frame.c lepton_frame.c lepton_frame.h
	$(CC) $(CFLAGS) -I. test/test_lepton_frame.c lepton_frame.c -o $@

clean:
	-rm -f *.o
	-rm -f $(TARGET)
	-rm -f test/test_lepton_frame

