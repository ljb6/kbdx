include ../common.mk
include ../testing.mk

CFLAGS=			-std=c99 -Wall -Wextra -pedantic
CFLAGS+=		-I.
CFLAGS+=		-DLOG_LEVEL=DEBUG
CFLAGS.cov=		${CFLAGS} --coverage
LDFLAGS.cov=		${LDFLAGS} --coverage

SRCS.test=		$(wildcard *_test.c)
SRCS.test!=		ls *_test.c
BINS.test=		${SRCS.test:S/.c//}
BINS.test=		${SRCS.test:.c=}

SCMS.test=		$(wildcard *_test.scm)
SCMS.test!=		ls *_test.scm
LIBS.test=		${SCMS.test:S/_test.scm/_ffi.${SOEXT}/}
LIBS.test=		${SCMS.test:_test.scm=_ffi.${SOEXT}}

DEPS.matrix=		rbuf.o edge.o debouncer.o
DEPS.binder=		rbuf.o edge.o keymap.o
DEPS.ps2mouse=		ps2dec.o
DEPS.ps2mouse_ffi=	ps2mouse.o ps2dec.o

all: version.h ${BINS.test} ${LIBS.test}
	@echo ${BINS.test} ${LIBS.test}

clean:
	rm -rf *.o  *.dylib *.so ${BINS.test} *_ffi.c
	@rm -rf *.gcno *.gcda *.gcov *.d version.h

test: version.h ${BINS.test} ${LIBS.test}
	$Qfor t in ${BINS.test}; do \
		printf "[TEST] %s... " $$t; \
		./$$t; \
	done
	$Qfor t in ${SCMS.test}; do \
		lib="$$(basename $$t _test.scm)_ffi.${SOEXT}"; \
		printf "[TEST] %s... " "$$t"; \
		${SCHEME} "./$$t" "$$lib"; \
	done

coverage: clean
	@${MAKE} CFLAGS="${CFLAGS.cov}" LDFLAGS="${LDFLAGS.cov}" all

version.h: version.h.in ../.versionize.sh
	@sh ../.versionize.sh -r version.h.in > $@

format:
	@find . -name '*.h' -exec clang-format -i --style=file {} +
	@find . -name '*.c' -exec clang-format -i --style=file {} +

# Relink the arithmetic test whenever its implementation changes.
isqrt_test: isqrt_test.o isqrt.o
