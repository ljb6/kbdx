include ../../../common.mk
include ../../../testing.mk

SCMFLAGS+=	-I${CURDIR}/../..
TESTS=		../event-test.scm ../adapter/binder-test.scm

.PHONY: test
all: test

test: ${TESTS}
	@set -e; for t in ${TESTS}; do \
		echo "==> $$t"; \
		${SCHEME} $$t; \
	done

.PHONY: clean
clean:
	@rm -f *.log
