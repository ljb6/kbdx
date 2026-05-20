# Quiet flag. Set Q= to get verbose output.
Q?=		@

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

# Default compiler flags
CC=		cc
CLANG=		clang
CFLAGS.objs+=	-I${COREDIR}
CFLAGS.objs+=	-fPIC
CFLAGS.objs+=	-MMD -MP

# Tools
MOCKOTO=	${LOCAL}/bin/mockoto
SCHEME=		${LOCAL}/bin/chibi-scheme -q
KBDGEN=		${ROOTDIR}/tools/kbdgen/kbdgen.scm
KBDX=		${ROOTDIR}/kbdx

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
LDFLAGS.ffi+=	${SHARED}

# Flags for CFLAGS when building/generating FFI and mocks
CFLAGS.ffi+=	-I. -I${LOCAL}/include
CFLAGS.ffi+=	-Wno-unused-parameter
LDFLAGS.ffi+=	-L${LOCAL}/lib

RESOURCE_DIR_=	${CLANG} -print-resource-dir
RESOURCE_DIR=	$(shell ${RESOURCE_DIR_})
RESOURCE_DIR!=	${RESOURCE_DIR_}

# ------------------------------------------------------------------------------
# Dependency based on -MMD -MP
# ------------------------------------------------------------------------------
DEPS=		$(shell find . -name '*.d')
DEPS!=		touch version.d && find . -name '*.d'
include ${DEPS}

# ------------------------------------------------------------------------------
# General build rules
# ------------------------------------------------------------------------------
.PHONY: all
all:

.SUFFIXES:
.SUFFIXES: .h .c .o
.SUFFIXES: _test.o _test
.SUFFIXES: _test.scm _ffi.c _ffi.dylib _ffi.so _mock.c _mock.h _mock.o

.c.o:
	@printf '  COMPILE\t$@... '
	$Q${CC} ${CFLAGS.objs} ${CFLAGS.ffi} ${CFLAGS} -c -o $@ $<
	@printf 'done\n'

# ------------------------------------------------------------------------------
# _test.c -> _test
#
# ASSUME: %.o target exists when %_test
#
# Flags:
# - DEPS.*
# - DEPS.*_test
# - LDFLAGS
#
_test.o_test:
	@${MAKE} -s CFLAGS="${CFLAGS}" LDFLAGS="${LDFLAGS}" -f ${MKFILE} \
		Q=$Q ${DEPS.$*} ${DEPS.$*_test} $*.o

	@printf '    BUILD\t$@... '
	$Q${CC} ${LDFLAGS} -o $@ $< ${DEPS.$*} ${DEPS.$*_test} $*.o
	@printf 'done\n'

# ------------------------------------------------------------------------------
# .h -> _mock.c -> _mock.o
# .h -> _mock.h
#
# Mockoto flags:
# - CFLAGS.ffi
# - RESOURCE_DIR
#
.h_mock.c:
	@printf '     MOCK\t$@... '
	$Q${MOCKOTO} --mode c $< -- \
		${CFLAGS.ffi} -resource-dir "${RESOURCE_DIR}" > "$@"
	@printf 'done\n'

.h_mock.h:
	@printf '     MOCK\t$@... '
	$Q${MOCKOTO} --mode h $< -- \
		${CFLAGS.ffi} -resource-dir "${RESOURCE_DIR}" > "$@"
	@printf 'done\n'

# ------------------------------------------------------------------------------
# .h -> _ffi.c -> _ffi.o -> _ffi.SOEXT
#
# Mockoto flags:
# - HDRS.*_ffi: additional headers for mockoto (optional)
# - MFLAGS.*_ffi: mockoto options
# - CFLAGS.ffi
# - RESOURCE_DIR
#
# Link-time flags:
# - DEPS.*_ffi
# - LDFLAGS.ffi
#
# Note: If .h doesn't exist, simply touch the .h file and fill the HDRS variable
# with the necessary headers.
#
.h_ffi.c:
	@# Ensure HDRS exist. Target nop is safeguard in case HDRS empty
	@${MAKE} -s CFLAGS="${CFLAGS.ffi}" LDFLAGS="${LDFLAGS}" -f ${MKFILE} \
		Q=$Q ${HDRS.$*_ffi} nop

	@printf '      FFI\t$@... '
	$Q${MOCKOTO} ${MFLAGS.$*_ffi} --mode chibi-c $< ${HDRS.$*_ffi} -- \
		${CFLAGS.ffi} -resource-dir "${RESOURCE_DIR}" > "$@"
	@printf 'done\n'

_ffi.c_ffi.${SOEXT}:
	@${MAKE} CFLAGS="${CFLAGS.ffi}" LDFLAGS="${LDFLAGS}" -f ${MKFILE} \
		Q=$Q ${DEPS.$*_ffi} $*_ffi.o

	@printf '     LINK\t$@... '
	$Q${CC} ${LDFLAGS.ffi} -o $@ $*_ffi.o ${DEPS.$*_ffi} -lchibi-scheme
	@printf 'done\n'

# ------------------------------------------------------------------------------
# Safe guard that does nothing
#
.PHONY: nop
nop:
