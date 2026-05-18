CURDIR?=	${.CURDIR}
ROOTDIR=	${CURDIR}/..

CLANG?=		clang

DEPS_LOCAL=	${ROOTDIR}/deps/local
CORE_DIR=	${ROOTDIR}/core
BINDER_DIR=	${CURDIR}/binder

MOCKOTO=	${DEPS_LOCAL}/bin/mockoto
RESOURCE_DIR_=	${CLANG} -print-resource-dir
RESOURCE_DIR=	$(shell ${RESOURCE_DIR_})
RESOURCE_DIR!=	${RESOURCE_DIR_}

SCHEME=		${DEPS_LOCAL}/bin/chibi-scheme
SCHEME_ENV=	CHIBI_MODULE_PATH=".:..:${DEPS_LOCAL}/share/chibi:${DEPS_LOCAL}/lib/chibi"
BUILD_DIR=	build
CHIBI_C=	${BUILD_DIR}/core-binder.bindings.c

UNAME_=		uname
UNAME=		$(shell ${UNAME_})
UNAME!=		${UNAME_}
DSOEXT_=	if [ '${UNAME}' = "Darwin" ]; then echo dylib; else echo so; fi
DSOEXT=		$(shell ${DSOEXT_})
DSOEXT!=	${DSOEXT_}
CHIBI_DSO=	${BUILD_DIR}/core-binder.${DSOEXT}

CPPFLAGS=	-I${ROOTDIR} \
		-I${CORE_DIR} \
		-I${DEPS_LOCAL}/include
LDFLAGS=	-L${DEPS_LOCAL}/lib

SDKROOT_=	if command -v xcrun >/dev/null 2>&1; then \
		xcrun --show-sdk-path | xargs -n 1 printf '\-isysroot %s'; \
		else echo ""; fi
SDKROOT=	$(shell ${SDKROOT_})
SDKROOT!=	${SDKROOT_}
CPPFLAGS+=	${SDKROOT}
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


BINDER_SOURCES= 	${CORE_DIR}/binder.c \
			${CORE_DIR}/debouncer.c \
			${CORE_DIR}/keycodes.c \
			${CORE_DIR}/keymap.c \
			${CORE_DIR}/kevent.c \
			${CORE_DIR}/matrix.c \
			${CORE_DIR}/now.c \
			${CORE_DIR}/ps2dec.c \
			${CORE_DIR}/rbuf.c

BINDER_HEADERS=		${CORE_DIR}/rbuf.h \
			${CORE_DIR}/kevent.h \
			${CORE_DIR}/intent.h \
			${CORE_DIR}/binder.h \
			${CORE_DIR}/kidx.h \
			${CURDIR}/helper.h

${BUILD_DIR}:
	@mkdir -p $@

${CHIBI_C}: ${BINDER_HEADERS} ${BUILD_DIR}
	@printf '[GENERATE] $@... '
	@${MOCKOTO} --include-static --mode chibi-c ${BINDER_HEADERS} -- \
		${CPPFLAGS} -resource-dir "${RESOURCE_DIR}" > $@
	@printf 'done\n'

${CHIBI_DSO}: ${CHIBI_C}
	@printf '[COMPILE] $@... '
	@${CLANG} ${SHARED} ${PICFLAGS} ${CPPFLAGS} ${LDFLAGS} -o $@ \
		${CHIBI_C} ${CURDIR}/helper.c ${BINDER_SOURCES} \
		-lchibi-scheme
	@printf 'done\n'

.PHONY: ffi-lib
ffi-lib: ${CHIBI_DSO}

.PHONY: test
test: ffi-lib
	@${MAKE} -C kbdx/checker test
	@${MAKE} -C binder test

.PHONY: clean
clean:
	@printf '[CLEAN] ${CURDIR}... '
	@rm -rf ${BUILD_DIR}
	@printf 'done\n'

