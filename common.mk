# Quiet flag. Set Q= to get verbose output.
Q?=		@
.DEFAULT_GOAL:=	all

# current directory and makefile
CURDIR?=	${.CURDIR}
MKFILE?=	Makefile

# Root directory where this file (common.mk) is located
ROOTDIR_=	set -- "${.PARSEDIR}" "$(dir $(lastword $(MAKEFILE_LIST)))"; \
		if [ -n "$$1" ]; then cd "$$1"; else cd "$$2"; fi; pwd
ROOTDIR:=	$(shell ${ROOTDIR_})
ROOTDIR!=	${ROOTDIR_}
COREDIR=	${ROOTDIR}/core
LOCAL=		${ROOTDIR}/deps/local

# Tools
KBDX=		${ROOTDIR}/kbdx
SCMFLAGS+=	-I${ROOTDIR}/deps/tmc
SCHEME_BIN_=	if [ -x '${LOCAL}/bin/chibi-scheme' ]; \
		then printf '${LOCAL}/bin/chibi-scheme'; \
		else command -v chibi-scheme; fi
SCHEME_BIN=	$(shell ${SCHEME_BIN_})
SCHEME_BIN!=	${SCHEME_BIN_}
SCHEME=		${SCHEME_BIN} ${SCMFLAGS}

# Platform specific configuration
UNAME=		$(shell uname)
UNAME!=		uname

# Shared library extension (.so or .dylib)
SOEXT_=		if [ '${UNAME}' = "Darwin" ]; \
		then echo dylib; \
		else echo so; fi
SOEXT=		$(shell ${SOEXT_})
SOEXT!=		${SOEXT_}

# Shared library compiler flag (-dynamiclib or -shared)
SHARED_=	if [ '${UNAME}' = "Darwin" ]; \
		then printf ' -dynamiclib'; \
		else printf ' -shared'; fi
SHARED=		$(shell ${SHARED_})
SHARED!=	${SHARED_}

# ------------------------------------------------------------------------------
# Dependency based on -MMD -MP
# ------------------------------------------------------------------------------
BUILD_DEPS=	$(shell find . -maxdepth 1 -name '*.d')
BUILD_DEPS!=	touch deps.d && find . -maxdepth 1 -name '*.d'
include ${BUILD_DEPS}
