include ../../common.mk
include ../../testing.mk

.PHONY: all build firmware test size info flash clean

KBD_KEYMAP?=	keyboard

all: build

build firmware:
	@${MAKE} -f Makefile.firmware KBD_KEYMAP="${KBD_KEYMAP}" build

test:
	@${MAKE} -f Makefile.test test

size:
	@${MAKE} -f Makefile.firmware KBD_KEYMAP="${KBD_KEYMAP}" size

info: size

flash:
	@${MAKE} -f Makefile.firmware KBD_KEYMAP="${KBD_KEYMAP}" flash

clean:
	@${MAKE} -f Makefile.firmware KBD_KEYMAP="${KBD_KEYMAP}" clean
	@${MAKE} -f Makefile.test clean
