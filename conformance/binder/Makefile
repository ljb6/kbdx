include ../../common.mk
include ../../testing.mk

SCMFLAGS+=	-I${CURDIR}/..
LIB=		${CURDIR}/../binder_ffi.${SOEXT}

.PHONY: testcheck validate-impl validate-model inner-check-v0
all: test

test: validate-model validate-impl inner-check-v0 check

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

inner-check-v0:
	@printf '  CONFORM\tbinder model-v0 x model-v1... '
	$Q${SCHEME} inner-conformance-v0.scm
	@printf 'done\n'
