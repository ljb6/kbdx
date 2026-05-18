CURDIR?=	${.CURDIR}
PREFIX=		${CURDIR}/local

CHIBI_DIR=	chibi-scheme
MOCKOTO_DIR=	mockoto
TMC_DIR=	tmc

CHIBI_MODDIR=	${PREFIX}/share/chibi
TMC_TOP_FILES=	${TMC_DIR}/tmc.sld ${TMC_DIR}/tmc.scm
TMC_LIB_FILES!=	find ${TMC_DIR}/tmc -type f \
		\( -name '*.scm' -o -name '*.sld' \) | sort

.PHONY: all install-chibi install-mockoto install-tmc clean
all: install-chibi install-mockoto install-tmc

install-chibi:
	gmake -C ${CHIBI_DIR} PREFIX="${PREFIX}" install

install-mockoto:
	cmake -S ${MOCKOTO_DIR} -B ${MOCKOTO_DIR}/build \
		-DCMAKE_INSTALL_PREFIX="${PREFIX}"
	cmake --build ${MOCKOTO_DIR}/build -j4
	cmake --install ${MOCKOTO_DIR}/build

install-tmc:
	mkdir -p "${CHIBI_MODDIR}/tmc"
	install -m 644 ${TMC_TOP_FILES} "${CHIBI_MODDIR}"
	install -m 644 ${TMC_LIB_FILES} "${CHIBI_MODDIR}/tmc"

clean:
	rm -rf "${PREFIX}"
	rm -rf ${MOCKOTO_DIR}/build
	gmake -C ${CHIBI_DIR} clean
