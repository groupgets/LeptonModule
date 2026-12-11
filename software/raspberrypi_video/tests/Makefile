CXX ?= g++
CXXFLAGS ?= -Wall -Wextra -O2

all: test_vospi
	./test_vospi

test_vospi: test_vospi.cpp ../VoSPI.cpp ../VoSPI.h
	$(CXX) $(CXXFLAGS) -I.. -o $@ test_vospi.cpp ../VoSPI.cpp

clean:
	rm -f test_vospi

.PHONY: all clean
