CURDIR?=	${.CURDIR}
ROOTDIR=	${CURDIR}/../..
DEPS_LOCAL=	${ROOTDIR}/deps/local
SCMPKGS=	${CURDIR}/..
SCHEME=		${DEPS_LOCAL}/bin/chibi-scheme
MODULE_PATH=	${DEPS_LOCAL}/share/chibi:${DEPS_LOCAL}/lib/chibi:${SCMPKGS}

UNAME=		$(shell uname)
UNAME!=		uname
DSOEXT_=	if [ '${UNAME}' = "Darwin" ]; \
		then echo "dylib"; \
		else echo so; fi
DSOEXT=		$(shell ${DSOEXT_})
DSOEXT!=	${DSOEXT_}
LIB=		${CURDIR}/../build/core-binder.${DSOEXT}

.PHONY: testcheck validate-impl validate-model
test: validate-model validate-impl check

check:
	@printf '[CNFCHECK] binder impl x model... '
	@env CHIBI_MODULE_PATH=${MODULE_PATH} \
		${SCHEME} conformance-test.scm -- ${LIB}
	@printf 'done\n'

validate-impl:
	@printf '[VALIDATE] binder impl... '
	@env CHIBI_MODULE_PATH=${MODULE_PATH} \
		${SCHEME} validate-impl.scm -- ${LIB}
	@printf 'done\n'

validate-model:
	@printf '[VALIDATE] binder impl... '
	@env CHIBI_MODULE_PATH=${MODULE_PATH} \
		${SCHEME} validate-model.scm
	@printf 'done\n'
