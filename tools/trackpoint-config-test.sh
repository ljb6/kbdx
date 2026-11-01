#!/bin/sh
# Exercise the public CLI and compile its generated motion settings.
set -eu
root=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
kbdx=${KBDX:-$root/kbdx}
compiler=${CC:-cc}
work=$(mktemp -d "${TMPDIR:-/tmp}/kbdx-config.XXXXXX")
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
work=$(CDPATH= cd "$work" && pwd)
# Synthetic inputs exercise absolute output paths; board inputs use relative ones.
config_output=$(printf '%s' "$work/keyboard.h" | sed 's/\\/\\\\/g; s/"/\\"/g')
printf sentinel > "$work/sentinel"

fail() { printf 'FAIL: %s\n' "$*" >&2; exit 1; }
run() {
    if ! "$@" > "$work/cli.log" 2>&1; then
        cat "$work/cli.log" >&2
        fail "command failed: $*"
    fi
}
generate() {
    cat > "$work/test.kbd" <<EOF
(import (scheme base) (kbdx generator))
(keyboard
 (config-h "$config_output")
 (keymap-c "keyboard.c")
 (trackpoint $1)
 (layer base ((0 0) => (KEY A))))
EOF
    cp "$work/sentinel" "$work/keyboard.h"
    for operation in --check --generate; do
        if [ "${2:-valid}" = invalid ]; then
            if "$kbdx" "$work/test.kbd" "$operation" > "$work/cli.log" 2>&1; then
                fail "accepted invalid settings: $1 ($operation)"
            fi
            cmp -s "$work/sentinel" "$work/keyboard.h" || fail 'invalid settings overwrote output'
        else
            run "$kbdx" "$work/test.kbd" "$operation"
        fi
    done
}
contains() { grep -F -q -- "$1" "$work/keyboard.h" || fail "missing setting: $1"; }
absent() {
    if grep -F -q -- "$1" "$work/keyboard.h"; then fail "unexpected setting: $1"; fi
}
twice() {
    count=$(awk -v needle="$1" '
        { line = $0; while ((pos = index(line, needle)) != 0) {
            ++count; line = substr(line, pos + length(needle))
        } }
        END { print count + 0 }
    ' "$work/keyboard.h")
    [ "$count" = 2 ] || fail "expected setting twice: $1 (got $count)"
}
profile() {
    twice ".input_damp = $1"
    absent max_speed
    "$compiler" -std=c11 -Wall -Wextra -Werror \
        "-DEXPECTED_GAIN=$1" "-DSCROLL_SCALE=$2" \
        -I "$root/core" -include "$work/keyboard.h" \
        "$root/tools/tests/trackpoint-profile.c" "$root/core/trackpoint.c" \
        "$root/core/isqrt.c" \
        "$root/core/ps2dec.c" "$root/core/now.c" "$root/core/error.c" \
        -o "$work/profile"
    "$work/profile"
}

generate '(pointer) (scroll)'
twice '.input_damp = 49'
twice '.rise_time_ms = 600'
twice '.fastest_rise_time_ms = 400'
contains '.output_scale = 256'
contains '.output_scale = 8'
absent saturation_start
profile 49 8

generate '(pointer (input-damp 5/18) (rise-time-ms 350) (fastest-rise-time-ms 200) (orientation -1 1))'
contains '.input_damp = 71'
contains '.rise_time_ms = 350'
contains '.orientation = { .x = -1, .y = 1 }'

generate '(pointer (input-damp 1)) (scroll (input-damp 1))'
profile 256 8

# Generate board profiles in isolation; leave working-tree outputs untouched.
for board in minidox ergodox; do
    mkdir "$work/$board"
    cp "$root/keyboards/$board/layout.scm" "$root/keyboards/$board/aliases.scm" "$work/$board/"
    if [ "$board" = minidox ]; then
        keymaps=default; gain=160; scale=4
    else
        keymaps='default custom'; gain=49; scale=8
    fi
    for keymap in $keymaps; do
        cp "$root/keyboards/$board/$keymap.kbd" "$work/$board/"
        run "$kbdx" "$work/$board/$keymap.kbd" --generate
        cp "$work/$board/keyboard.h" "$work/keyboard.h"
        profile "$gain" "$scale"
    done
done

while IFS= read -r field; do
    generate "(pointer $field)" invalid
done <<'EOF'
(recovery-band 1/10)
(recovery-alpha 1/5)
(recovery-beta 1)
(quantization-carry 0)
(input-smoothing-alpha 1/2)
(max-speed 29760)
(max-speed 0)
(max-speed 1)
(max-speed 60001)
(max-speed 4.5)
(rise-time-ms 1)
(rise-time-ms 5001)
(fastest-rise-time-ms -1)
(fastest-rise-time-ms 9)
(fastest-rise-time-ms 601)
(fastest-rise-time-ms 10.5)
(orientation 0 1)
(input-damp 257)
(max-speed 5000) (max-speed 6000)
EOF
generate '(pointer) (pointer)' invalid
generate '(unknown)' invalid
printf 'OK: TrackPoint CLI settings and generated motion profiles\n'
