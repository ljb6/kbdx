include ../common.mk
include ../testing.mk

CFLAGS=			-std=c11 -Wall -Wextra -pedantic
CFLAGS+=		-I.
CFLAGS+=		-DLOG_LEVEL=DEBUG
CFLAGS.cov=		${CFLAGS} --coverage
LDFLAGS.cov=		${LDFLAGS} --coverage

SRCS.test=		$(wildcard *_test.c)
SRCS.test!=		ls *_test.c
BINS.test=		${SRCS.test:S/.c//}
BINS.test=		${SRCS.test:.c=}

DEPS.matrix=		rbuf.o edge.o debouncer.o error.o
DEPS.binder=		rbuf.o edge.o keymap.o now.o error.o
DEPS.trackpoint=		isqrt.o ps2dec.o now.o error.o

# These tests must relink when a runtime object changes.
binder_test: binder_test.o binder.o ${DEPS.binder}
matrix_test: matrix_test.o matrix.o ${DEPS.matrix}
error_test: error_test.o error.o
isqrt_test: isqrt_test.o isqrt.o

# Relink tests when the runtime changes, even if the test source is unchanged.
trackpoint_test: trackpoint_test.o trackpoint.o ${DEPS.trackpoint}
trackpoint_timing_test: trackpoint_timing_test.o trackpoint.o ${DEPS.trackpoint}
	@printf '    BUILD\t$@... '
	$Q${CC} ${LDFLAGS} -o $@ trackpoint_timing_test.o trackpoint.o ${DEPS.trackpoint} -lm
	@printf 'done\n'

all: version.h ${BINS.test}
	@echo ${BINS.test}

clean:
	rm -rf *.o  *.dylib *.so ${BINS.test} *_ffi.c
	@rm -rf *.gcno *.gcda *.gcov *.d version.h

test: version.h ${BINS.test}
	$Qset -e; for t in ${BINS.test}; do \
		printf "[TEST] %s... " $$t; \
		./$$t; \
	done

coverage: clean
	@${MAKE} CFLAGS="${CFLAGS.cov}" LDFLAGS="${LDFLAGS.cov}" all

version.h: version.h.in ../.versionize.sh
	@sh ../.versionize.sh -r version.h.in > $@

format:
	@find . -name '*.h' -exec clang-format -i --style=file {} +
	@find . -name '*.c' -exec clang-format -i --style=file {} +
