include ../../common.mk
include ../../testing.mk

SCMFLAGS+=	-I${CURDIR}/..
LIB=		${CURDIR}/../binder_ffi.${SOEXT}

.PHONY: testcheck validate-impl validate-model
all: test

test: validate-model validate-impl check

check:
	@printf '  CONFORM\tbinder impl x model... '
	$Q${SCHEME} conformance-test.scm -- ${LIB}
	@printf 'done\n'

validate-impl:
	@printf 'VALIDDATE\tbinder impl... '
	$Q${SCHEME} validate-impl.scm -- ${LIB}
	@printf 'done\n'

validate-model:
	@printf 'VALIDATE\tbinder impl... '
	$Q${SCHEME} validate-model.scm
	@printf 'done\n'
