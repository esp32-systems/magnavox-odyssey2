# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      Makefile
#       Purpose :   Builds and runs the 8048's tests.
#       Date :      1st January 2027
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************

CFLAGS = -O2 -Wall -Werror -Wno-unused-function -DRUNTIME -I../include -I../../../shared/systems/common/include
SOURCES = harness.c ../src/cpu_state.c ../src/cpu_disassemble.c

test: build/harness
	build/harness

build/harness: $(SOURCES) $(wildcard ../include/*.h)
	mkdir -p build
	$(CC) $(CFLAGS) -o $@ $(SOURCES)

clean:
	rm -rf build

.PHONY: test clean
