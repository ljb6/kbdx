include common.mk
include testing.mk

all: build

build:
	@${MAKE} -C tools

test:
	@${MAKE} -C core test
	@${MAKE} -C keyboards test
	@${MAKE} -C conformance test

clean:
	@${MAKE} -C tools clean
	@${MAKE} -C core clean
	@${MAKE} -C keyboards clean
	@${MAKE} -C conformance clean
	@rm -f version.d *.log
