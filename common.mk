# Quiet flag. Set Q= to get verbose output.
Q?=		@
.DEFAULT_GOAL:=	all

# current directory and makefile
CURDIR?=	${.CURDIR}
MKFILE?=	Makefile

# Root directory where this file (common.mk) is located
ROOTDIR_:=	printf '${CURDIR}/%s%s' \
			"${.PARSEDIR}" \
			"$(dir $(lastword $(MAKEFILE_LIST)))"
ROOTDIR=	$(abspath $(shell ${ROOTDIR_}))
ROOTDIR!=	${ROOTDIR_} | xargs readlink -f
COREDIR=	${ROOTDIR}/core
LOCAL=		${ROOTDIR}/deps/local

# Tools
KBDX=		${ROOTDIR}/kbdx
SCHEME=		${LOCAL}/bin/chibi-scheme ${SCMFLAGS} -q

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
BUILD_DEPS!=	find . -maxdepth 1 -name '*.d' || echo
include ${BUILD_DEPS}
