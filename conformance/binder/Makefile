CURDIR?=	${.CURDIR}
ROOTDIR=	${CURDIR}/../..
SCMPKGS=	${CURDIR}/..
SCHEME=		${ROOTDIR}/deps/local/bin/chibi-scheme
MODULE_PATH=	${ROOTDIR}/deps/local/share/chibi:${ROOTDIR}/deps/local/lib/chibi:${SCMPKGS}

UNAME=		$(shell uname)
UNAME!=		uname
DSOEXT_=	if [ '${UNAME}' = "Darwin" ]; \
		then echo "dylib"; \
		else echo so; fi
DSOEXT=		$(shell ${DSOEXT_})
DSOEXT!=	${DSOEXT_}
LIB=		${CURDIR}/../.build/core-binder.${DSOEXT}

.PHONY: all check validate-impl validate-model
all: check validate-impl validate-model

check:
	env CHIBI_MODULE_PATH=${MODULE_PATH} \
		${SCHEME} conformance-test.scm -- ${LIB}

validate-impl:
	env CHIBI_MODULE_PATH=${MODULE_PATH} \
		${SCHEME} validate-impl.scm -- ${LIB}

validate-model:
	env CHIBI_MODULE_PATH=${MODULE_PATH} \
		${SCHEME} validate-model.scm
