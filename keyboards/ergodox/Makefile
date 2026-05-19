.PHONY: all build firmware test size flash clean

all: build

build firmware:
	@${MAKE} -f Makefile.firmware build

test:
	@${MAKE} -f Makefile.test test

size:
	@${MAKE} -f Makefile.firmware size

flash:
	@${MAKE} -f Makefile.firmware flash

clean:
	@${MAKE} -f Makefile.firmware clean
	@${MAKE} -f Makefile.test clean
