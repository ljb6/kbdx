CFLAGS= 	-Wall -Werror -Os
CFLAGS+=	-mmcu=atmega32u4
CFLAGS+=	--param=min-pagesize=0
CFLAGS+=	-DF_CPU=16000000UL
CFLAGS+=	-DLOG_LEVEL=DEBUG
CFLAGS+=	-I.
CFLAGS+=	-I../../core
CFLAGS+=	-I../../deps/pjrc
AVR_SIZE=	avr-size

SRCS=		main.c
SRCS+=		actions.c
SRCS+=		clock.c
SRCS+=		stats.c
SRCS+=		right_hand.c
SRCS+=		left_hand.c
SRCS+=		mcp23018.c
SRCS+=		mouse.c
SRCS+=		led.c
SRCS+=		ps2.c
SRCS+=		twi.c
SRCS+=		ergodox.c
SRCS+=		../../core/kevent.c
SRCS+=		../../core/rbuf.c
SRCS+=		../../core/now.c
SRCS+=		../../core/debouncer.c
SRCS+=		../../core/keycodes.c
SRCS+=		../../core/matrix.c
SRCS+=		../../core/ps2dec.c
SRCS+=		../../core/binder.c
SRCS+=		../../deps/pjrc/usb.c

build: firmware.hex

main.elf: ${SRCS}
	avr-gcc ${CFLAGS} ${LDFLAGS} -o main.elf ${SRCS}

firmware.hex: main.elf
	avr-objcopy -O ihex main.elf firmware.hex

size: main.elf
	@${AVR_SIZE} -A main.elf

flash: firmware.hex
	teensy_loader_cli -mmcu=atmega32u4 -w firmware.hex

clean:
	rm -rf *.hex *.elf *.o
