# Default compiler flags
CC=		cc
CLANG=		clang
CFLAGS.objs+=	-I${COREDIR}
CFLAGS.objs+=	-fPIC
CFLAGS.objs+=	-MMD -MP
CHIBI_CFLAGS=	$(shell pkg-config --cflags chibi-scheme 2>/dev/null || printf -- '-I%s/include' '${LOCAL}')
CHIBI_CFLAGS!=	pkg-config --cflags chibi-scheme 2>/dev/null || printf -- '-I%s/include' '${LOCAL}'
CHIBI_LIBS=	$(shell pkg-config --libs chibi-scheme 2>/dev/null || printf -- '-L%s/lib -lchibi-scheme' '${LOCAL}')
CHIBI_LIBS!=	pkg-config --libs chibi-scheme 2>/dev/null || printf -- '-L%s/lib -lchibi-scheme' '${LOCAL}'
LDFLAGS.ffi+=	${SHARED}
CFLAGS.ffi+=	-I. ${CHIBI_CFLAGS}
CFLAGS.ffi+=	-Wno-unused-parameter
LDFLAGS.ffi+=	${CHIBI_LIBS}

# Mockoto tool and flags
MOCKOTO=	${LOCAL}/bin/mockoto
MOCKOTO_READY=	${ROOTDIR}/tools/mockoto-ready.sh

.PHONY: all
all:

.SUFFIXES:
.SUFFIXES: .h .c .o
.SUFFIXES: _test.c _test.o _test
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

_test.c_test:
	@${MAKE} -s CFLAGS="${CFLAGS}" LDFLAGS="${LDFLAGS}" -f ${MKFILE} \
		Q=$Q ${DEPS.$*} ${DEPS.$*_test} $*.o $@.o

	@printf '    BUILD\t$@... '
	$Q${CC} ${LDFLAGS} -o $@ $@.o ${DEPS.$*} ${DEPS.$*_test} $*.o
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
		${CFLAGS.ffi} -resource-dir "$$(${CLANG} -print-resource-dir)" > "$@"
	@printf 'done\n'

.h_mock.h:
	@printf '     MOCK\t$@... '
	$Q${MOCKOTO} --mode h $< -- \
		${CFLAGS.ffi} -resource-dir "$$(${CLANG} -print-resource-dir)" > "$@"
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
		${CFLAGS.ffi} -resource-dir "$$(${CLANG} -print-resource-dir)" > "$@"
	@printf 'done\n'

_ffi.c_ffi.${SOEXT}:
	@${MAKE} CFLAGS="${CFLAGS.ffi}" LDFLAGS="${LDFLAGS}" -f ${MKFILE} \
		Q=$Q ${DEPS.$*_ffi} $*_ffi.o

	@printf '     LINK\t$@... '
	$Q${CC} ${LDFLAGS.ffi} -o $@ $*_ffi.o ${DEPS.$*_ffi}
	@printf 'done\n'

# ------------------------------------------------------------------------------
# Safe guard that does nothing
#
.PHONY: nop
nop:
