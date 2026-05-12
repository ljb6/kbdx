.POSIX:
.SUFFIXES: _test.o _test

CC=			cc
CFLAGS=			-std=c99 -Wall -Wextra -pedantic
CFLAGS+=		-I.
CFLAGS+=		-DLOG_LEVEL=DEBUG
CFLAGS.objs=		-MMD -MP
CFLAGS.cov=		${CFLAGS} --coverage
LDFLAGS.cov=		${LDFLAGS} --coverage

SRCS.test!=		ls *_test.c
SRCS.test=		${wildcard *_test.c}
BINS.test=		${SRCS.test:S/.c//}
BINS.test=		${SRCS.test:.c=}

DEPS.matrix=		rbuf.o kevent.o debouncer.o
DEPS.binder=		rbuf.o kevent.o keymap.o
DEPS.ps2mouse=		ps2dec.o

DEPS=			$(shell find . -name '*.d')
DEPS!=			touch version.d && find . -name '*.d'

all: ${BINS.test}
	@echo ${BINS.test}

clean:
	rm -rf *.o ${BINS.test}
	@rm -rf *.gcno *.gcda *.gcov *.d

test: ${BINS.test}
	@for t in ${BINS.test}; do \
		printf "[TEST] %s... " $$t; \
		./$$t; \
	done

coverage: clean
	@${MAKE} CFLAGS="${CFLAGS.cov}" LDFLAGS="${LDFLAGS.cov}" all

version.h: version.h.in
	./versionize.sh version.h.in > $@

format:
	@find . -name '*.h' -exec clang-format -i --style=file {} +
	@find . -name '*.c' -exec clang-format -i --style=file {} +

include ${DEPS}

.c.o:
	${CC} ${CFLAGS.objs} ${CFLAGS} -c -o $@ $<

_test.o_test:
	@${MAKE} CFLAGS="${CFLAGS}" LDFLAGS="${LDFLAGS}" \
		$*.o ${DEPS.$*} ${DEPS.$*_test}

	${CC} ${CFLAGS} -o $@ $< ${DEPS.$*} ${DEPS.$*_test} $*.o
