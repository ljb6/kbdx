include common.mk
include testing.mk

.PHONY: all help build test clean

all: help

help:
	@printf 'Targets:\n'
	@printf '  build  Build the kbdx tool\n'
	@printf '  test   Run tool, core, keyboard, and conformance tests\n'
	@printf '  clean  Remove build outputs\n'

build:
	@${MAKE} -C tools

test:
	@${MAKE} -C tools test
	@${MAKE} -C core test
	@${MAKE} -C keyboards test
	@${MAKE} -C conformance test

clean:
	@${MAKE} -C tools clean
	@${MAKE} -C core clean
	@${MAKE} -C keyboards clean
	@${MAKE} -C conformance clean
	@rm -f version.d *.log
