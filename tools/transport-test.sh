#!/bin/sh
# Compile the real board drivers against host register fixtures.
set -eu
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
compiler=${CC:-cc}
work=$(mktemp -d "${TMPDIR:-/tmp}/kbdx-transport.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
for board in ergodox minidox; do
    set --
    if [ "$board" = ergodox ]; then
        set -- -DTEST_TWI "$root/keyboards/$board/twi.c"
    fi
    "$compiler" -std=c11 -O2 -Wall -Wextra -Werror -DF_CPU=16000000UL \
        -I "$root/tools/tests/include" -I "$root/keyboards/$board" -I "$root/core" \
        "$root/tools/tests/transport.c" "$root/keyboards/$board/ps2.c" \
        "$root/core/rbuf.c" "$root/core/error.c" "$@" -o "$work/test"
    "$work/test"
    printf 'OK: %s transport errors and recovery\n' "$board"
done
