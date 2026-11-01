include ../common.mk

CHIBI_MODDIR=	${LOCAL}/share/chibi
KBDX_SRCDIR=	lib/kbdx
KBDX_MODDIR=	${CHIBI_MODDIR}/kbdx
KBDX_SCRIPT=	${ROOTDIR}/kbdx

.PHONY: all deps install install-libs install-script test clean
all: install

deps:
	@if [ -x "${LOCAL}/bin/chibi-scheme" ]; then \
		printf '  CHIBI\t%s\n' "${LOCAL}/bin/chibi-scheme"; \
	elif command -v chibi-scheme >/dev/null 2>&1; then \
		printf '  CHIBI\t%s\n' "$$(command -v chibi-scheme)"; \
	else \
		${MAKE} -C ${ROOTDIR}/deps install-chibi; \
	fi

install: deps install-libs install-script

install-libs:
	@printf '  INSTALL\t${KBDX_MODDIR}... '
	@mkdir -p "${KBDX_MODDIR}"
	@find "${KBDX_SRCDIR}" -type f \( -name '*.scm' -o -name '*.sld' \) | \
	while read src; do \
		rel=$${src#${KBDX_SRCDIR}/}; \
		dst="${KBDX_MODDIR}/$${rel}"; \
		mkdir -p "$$(dirname "$${dst}")"; \
		install -m 644 "$${src}" "$${dst}"; \
	done
	@printf 'done\n'

install-script:
	@printf '  INSTALL\t${KBDX_SCRIPT}... '
	@install -m 755 cli/kbdx.in "${KBDX_SCRIPT}"
	@printf 'done\n'

test: install
	KBDX="${KBDX}" sh trackpoint-config-test.sh
	sh transport-test.sh

clean:
	@rm -rf "${KBDX_MODDIR}" "${KBDX_SCRIPT}"
