include ../common.mk
include ../testing.mk

.PHONY: all help build firmware test size info flash clean

all: help

help:
	@printf 'Keyboard targets:\n'
	@printf '  build     Build keyboard firmware\n'
	@printf '  firmware  Build keyboard firmware\n'
	@printf '  test      Run keyboard tests\n'
	@printf '  size      Show firmware size\n'
	@printf '  info      Show firmware info\n'
	@printf '  flash     Flash keyboard firmware\n'
	@printf '  clean     Remove keyboard build outputs\n'

build firmware:
	@${MAKE} -C ergodox build

test:
	@${MAKE} -C ergodox test

size:
	@${MAKE} -C ergodox size

info:
	@${MAKE} -C ergodox info

flash:
	@${MAKE} -C ergodox flash

clean:
	@${MAKE} -C ergodox clean
