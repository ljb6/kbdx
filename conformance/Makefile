include ../common.mk
include ../testing.mk

DEPS.binder_ffi= 	${COREDIR}/binder.o
DEPS.binder_ffi+=	${COREDIR}/debouncer.o
DEPS.binder_ffi+=	${COREDIR}/keycodes.o
DEPS.binder_ffi+=	${COREDIR}/keymap.o
DEPS.binder_ffi+=	${COREDIR}/kevent.o
DEPS.binder_ffi+=	${COREDIR}/matrix.o
DEPS.binder_ffi+=	${COREDIR}/now.o
DEPS.binder_ffi+=	${COREDIR}/ps2dec.o
DEPS.binder_ffi+=	${COREDIR}/rbuf.o

HDRS.binder_ffi=	${COREDIR}/binder.h
HDRS.binder_ffi+=	${COREDIR}/rbuf.h
HDRS.binder_ffi+=	${COREDIR}/kevent.h
HDRS.binder_ffi+=	${COREDIR}/intent.h
MFLAGS.binder_ffi+=	--include-static

.PHONY: all
all: build

# create a fake binder.h file to trigger the generation of binder_ffi.c
binder.h: ${COREDIR}/binder.h
	$Qtouch $@

.PHONY: build
build: binder_ffi.${SOEXT}

.PHONY: test
test: build
	@${MAKE} -C kbdx/checker test
	@${MAKE} -C binder test

.PHONY: clean
clean:
	$Qrm -rf *_ffi.c *_mock.c *.dylib *.so *.o *.d binder.h
	@${MAKE} -C kbdx/checker clean
