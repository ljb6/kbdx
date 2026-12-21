include ../../common.mk
include ../../testing.mk

.PHONY: all build firmware test size info flash flash-promicro clean

KBD_KEYMAP?=	default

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

flash-promicro:
	@${MAKE} -f Makefile.firmware KBD_KEYMAP="${KBD_KEYMAP}" PORT="${PORT}" flash-promicro

clean:
	@${MAKE} -f Makefile.firmware KBD_KEYMAP="${KBD_KEYMAP}" clean
	@${MAKE} -f Makefile.test clean
