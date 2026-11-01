#!/bin/sh

if [ "$#" -ne 2 ]; then
	printf 'usage: %s MOCKOTO CLANG\n' "$0" >&2
	exit 2
fi

mockoto=$1
clang=$2

[ -x "$mockoto" ] || exit 1
"$mockoto" --help >/dev/null 2>&1 || exit 1
"$clang" -print-resource-dir >/dev/null 2>&1 || exit 1
