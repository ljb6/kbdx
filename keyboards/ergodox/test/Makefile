CURDIR?=	${.CURDIR}
ROOTDIR=	${CURDIR}/../../..
FIRMWARE_DIR=	${ROOTDIR}/keyboards/ergodox
CORE_DIR=	${ROOTDIR}/core
BUILD_DIR=	${CURDIR}/build
DEPS_LOCAL=	${ROOTDIR}/deps/local

CC?=		cc
CLANG?=		clang
SCHEME=		${DEPS_LOCAL}/bin/chibi-scheme
MOCKOTO=	${DEPS_LOCAL}/bin/mockoto
RESOURCE_DIR_=	${CLANG} -print-resource-dir
RESOURCE_DIR=	$(shell ${RESOURCE_DIR_})
RESOURCE_DIR!=	${RESOURCE_DIR_}

# Default to the repo-local dependency install managed by `make -C deps all`.
CHIBI_INCLUDE_DIR=	${DEPS_LOCAL}/include
CHIBI_LIB_DIR=		${DEPS_LOCAL}/lib
CHIBI_MODULE_PATH=	${DEPS_LOCAL}/share/chibi:${DEPS_LOCAL}/lib/chibi

CPPFLAGS=	-I${BUILD_DIR} \
		-I${FIRMWARE_DIR} \
		-I${CORE_DIR} \
		-I${CURDIR}/include \
		-I${CHIBI_INCLUDE_DIR}

LDFLAGS=	-L${CHIBI_LIB_DIR}



UNAME=		$(shell uname)
UNAME!=		uname
DSOEXT_=	if [ '${UNAME}' = "Darwin" ]; \
		then echo "dylib"; \
		else echo so; fi
DSOEXT=		$(shell ${DSOEXT_})
DSOEXT!=	${DSOEXT_}
SHARED_=	if [ '${UNAME}' = "Darwin" ]; \
		then printf '\-dynamiclib'; \
		else printf '\-shared'; fi
SHARED=		$(shell ${SHARED_})
SHARED!=	${SHARED_}
PICFLAGS_=	if [ '${UNAME}' = "Darwin" ]; \
		then printf ''; \
		else printf '\-fPIC'; fi
PICFLAGS=	$(shell ${PICFLAGS_})
PICFLAGS!=	${PICFLAGS_}

MCP_DSO=		${BUILD_DIR}/mcp23018-harness.${DSOEXT}
LEFT_HAND_DSO=		${BUILD_DIR}/left-hand-harness.${DSOEXT}
TWI_MOCK_C=		${BUILD_DIR}/twi_mock.c
TWI_MOCK_H=		${BUILD_DIR}/twi_mock.h
MCP_BINDINGS_C=		${BUILD_DIR}/mcp23018.bindings.c
LEFT_HAND_BINDINGS_C=	${BUILD_DIR}/left-hand.bindings.c
KEYBOARD_STAMP=		${BUILD_DIR}/keyboard.stamp

all: test

test: mcp23018 left-hand

mcp23018: ${MCP_DSO}
	CHIBI_MODULE_PATH="${CHIBI_MODULE_PATH}" \
	${SCHEME} ./mcp23018-test.scm "${MCP_DSO}"

left-hand: ${LEFT_HAND_DSO}
	CHIBI_MODULE_PATH="${CHIBI_MODULE_PATH}" \
	${SCHEME} ./left-hand-test.scm "${LEFT_HAND_DSO}"

ffi: mcp23018

${BUILD_DIR}:
	mkdir -p "${BUILD_DIR}"

${KEYBOARD_STAMP}: ${ROOTDIR}/tools/kbdgen/kbdgen.scm
${KEYBOARD_STAMP}: ${FIRMWARE_DIR}/keyboard.kbd ${BUILD_DIR}
	${MAKE} -C "${FIRMWARE_DIR}" keyboard.c keyboard.h
	touch "$@"

${TWI_MOCK_C}: ${FIRMWARE_DIR}/twi.h ${BUILD_DIR}
	"${MOCKOTO}" --mode c \
	  "${FIRMWARE_DIR}/twi.h" -- \
	  -I "${FIRMWARE_DIR}" \
	  -resource-dir "${RESOURCE_DIR}" \
	  > "$@"

${TWI_MOCK_H}: ${FIRMWARE_DIR}/twi.h ${BUILD_DIR}
	"${MOCKOTO}" --mode h \
	  "${FIRMWARE_DIR}/twi.h" -- \
	  ${CPPFLAGS} -resource-dir "${RESOURCE_DIR}" \
	  > "$@"

${MCP_BINDINGS_C}: ${TWI_MOCK_H} ${FIRMWARE_DIR}/mcp23018.h ${BUILD_DIR}
	"${MOCKOTO}" --mode chibi-c \
	  "${TWI_MOCK_H}" \
	  "${FIRMWARE_DIR}/mcp23018.h" -- \
	  ${CPPFLAGS} -resource-dir "${RESOURCE_DIR}" \
	  > "$@"

${LEFT_HAND_BINDINGS_C}: ${TWI_MOCK_H} ${FIRMWARE_DIR}/left_hand.h ${FIRMWARE_DIR}/mcp23018.h ${BUILD_DIR}
	"${MOCKOTO}" --mode chibi-c \
	  "${TWI_MOCK_H}" \
	  "${FIRMWARE_DIR}/left_hand.h" \
	  "${FIRMWARE_DIR}/mcp23018.h" -- \
	  ${CPPFLAGS} -resource-dir "${RESOURCE_DIR}" \
	  > "$@"

${MCP_DSO}: ${MCP_BINDINGS_C} ${TWI_MOCK_C} ${FIRMWARE_DIR}/mcp23018.c ${KEYBOARD_STAMP}
	${CC} ${SHARED} ${PICFLAGS} ${CPPFLAGS} ${LDFLAGS} -o "$@" \
	  "${MCP_BINDINGS_C}" \
	  "${TWI_MOCK_C}" \
	  "${FIRMWARE_DIR}/mcp23018.c" \
	  -lchibi-scheme

${LEFT_HAND_DSO}: ${LEFT_HAND_BINDINGS_C} ${TWI_MOCK_C} ${FIRMWARE_DIR}/left_hand.c ${FIRMWARE_DIR}/mcp23018.c ${KEYBOARD_STAMP}
	${CC} ${SHARED} ${PICFLAGS} ${CPPFLAGS} ${LDFLAGS} -o "$@" \
	  "${LEFT_HAND_BINDINGS_C}" \
	  "${TWI_MOCK_C}" \
	  "${FIRMWARE_DIR}/left_hand.c" \
	  "${FIRMWARE_DIR}/mcp23018.c" \
	  -lchibi-scheme

clean:
	rm -rf "${BUILD_DIR}" mcp23018.log left-hand.log

.PHONY: all test mcp23018 left-hand ffi clean
