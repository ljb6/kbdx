ROOTDIR=	../..

CFLAGS= 	-Wall -Werror -Os
CFLAGS+=	-mmcu=atmega32u4
CFLAGS+=	--param=min-pagesize=0
CFLAGS+=	-DF_CPU=16000000UL
CFLAGS+=	-DLOG_LEVEL=DEBUG
CFLAGS+=	-I.
CFLAGS+=	-I${ROOTDIR}/core
CFLAGS+=	-I${ROOTDIR}/deps/pjrc
AVR_SIZE=	avr-size
KBDGEN=		${ROOTDIR}/tools/kbdgen/kbdgen.scm

SRCS=		main.c
SRCS+=		actions.c
SRCS+=		clock.c
SRCS+=		stats.c
SRCS+=		right_hand.c
SRCS+=		left_hand.c
SRCS+=		mcp23018.c
SRCS+=		led.c
SRCS+=		ps2.c
SRCS+=		twi.c
SRCS+=		keyboard.c
SRCS+=		${ROOTDIR}/core/ps2mouse.c
SRCS+=		${ROOTDIR}/core/kevent.c
SRCS+=		${ROOTDIR}/core/rbuf.c
SRCS+=		${ROOTDIR}/core/now.c
SRCS+=		${ROOTDIR}/core/debouncer.c
SRCS+=		${ROOTDIR}/core/keycodes.c
SRCS+=		${ROOTDIR}/core/matrix.c
SRCS+=		${ROOTDIR}/core/ps2dec.c
SRCS+=		${ROOTDIR}/core/binder.c
SRCS+=		${ROOTDIR}/deps/pjrc/usb.c

all: build

build: firmware.hex

test:
	@${MAKE} -C test test

keyboard.c keyboard.h: keyboard.kbd ${KBDGEN}
	${KBDGEN} keyboard.kbd

main.elf: ${SRCS} keyboard.h
	avr-gcc ${CFLAGS} ${LDFLAGS} -o main.elf ${SRCS}

firmware.hex: main.elf
	avr-objcopy -O ihex main.elf firmware.hex

size: main.elf
	@${AVR_SIZE} -A main.elf

flash: firmware.hex
	teensy_loader_cli -mmcu=atmega32u4 -w firmware.hex

clean:
	rm -rf *.hex *.elf *.o keyboard.c keyboard.h

.PHONY: all build test size flash clean
