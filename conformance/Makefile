include ../common.mk
include ../testing.mk

SCMFLAGS+=	-I${CURDIR}

DEPS.binder_ffi= 	${COREDIR}/binder.o
DEPS.binder_ffi+=	${COREDIR}/debouncer.o
DEPS.binder_ffi+=	${COREDIR}/keycodes.o
DEPS.binder_ffi+=	${COREDIR}/keymap.o
DEPS.binder_ffi+=	${COREDIR}/edge.o
DEPS.binder_ffi+=	${COREDIR}/matrix.o
DEPS.binder_ffi+=	${COREDIR}/now.o
DEPS.binder_ffi+=	${COREDIR}/ps2dec.o
DEPS.binder_ffi+=	${COREDIR}/rbuf.o
DEPS.binder_ffi+=	${COREDIR}/error.o

binder_ffi.${SOEXT}: ${DEPS.binder_ffi}

HDRS.binder_ffi=	${COREDIR}/binder.h
HDRS.binder_ffi+=	${COREDIR}/rbuf.h
HDRS.binder_ffi+=	${COREDIR}/edge.h
HDRS.binder_ffi+=	${COREDIR}/intent.h
HDRS.binder_ffi+=	${COREDIR}/now.h
MFLAGS.binder_ffi+=	--include-static

.PHONY: all
all: build

# create a fake binder.h file to trigger the generation of binder_ffi.c
binder.h: ${COREDIR}/binder.h
	$Qtouch $@

.PHONY: build
build: binder_ffi.${SOEXT}

.PHONY: test
test: build validate-model validate-impl inner-check-v0 check
	@${MAKE} -C kbdx/checker test

.PHONY: check
check: build
	@printf '  CONFORM\tbinder impl x model... '
	$Q${SCHEME} conformance-test.scm -- ${CURDIR}/binder_ffi.${SOEXT}
	@printf 'done\n'

.PHONY: validate-impl
validate-impl: build
	@printf 'VALIDATE\tbinder impl... '
	$Q${SCHEME} validate-impl.scm -- ${CURDIR}/binder_ffi.${SOEXT}
	@printf 'done\n'

.PHONY: validate-model
validate-model:
	@printf 'VALIDATE\tbinder model... '
	$Q${SCHEME} validate-model.scm
	@printf 'done\n'

.PHONY: inner-check-v0
inner-check-v0:
	@printf '  CONFORM\tbinder model-v0 x model-v1... '
	$Q${SCHEME} inner-conformance-v0.scm
	@printf 'done\n'

.PHONY: clean
clean:
	$Qrm -rf *_ffi.c *_mock.c *.dylib *.so *.o *.d binder.h
	@${MAKE} -C kbdx/checker clean
