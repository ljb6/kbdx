# kbdx

Coordinate keyboard keymaps: validate, format, list bindings, generate source
files, and delegate firmware commands.

## Requirements
- `make`

Run `make -C tools` from the repository root to build local Chibi, install the
`(kbdx ...)` Scheme libraries into `deps/local/share/chibi`, and create the
root `./kbdx` wrapper.

Listing, checking, formatting, and generation use the local Chibi runtime.
Firmware commands such as `--build` and `--flash` also require the keyboard's
firmware toolchain.

## Source Layout

- `tools/cli/` contains command entrypoints, including the root wrapper source
  and the Scheme CLI driver.
- `tools/lib/` contains reusable `(kbdx ...)` Scheme libraries installed into
  Chibi's module path.
- `tools/examples/` contains example keymap inputs.
- `tools/tests/` contains C test programs and host register fixtures. The shell
  runners `trackpoint-config-test.sh` and `transport-test.sh` compile and run
  them with `make -C tools test`. Configuration checks exercise the public CLI
  and generate board profiles in temporary directories. These tests require a
  host C compiler and use the existing Chibi runtime; Python is not required.

## Usage
- Global commands:
  - `./kbdx --help`
  - `./kbdx --version`
  - `./kbdx --list`
  - `./kbdx --list-bindings`
  - `./kbdx --list-aliases`
  - `./kbdx --list-keys`
  - `./kbdx --list-modifiers`
- List binding forms and aliases after loading a keyboard keymap:
  - `./kbdx path/to/keyboard.kbd --list`
- List string aliases after loading a keyboard keymap:
  - `./kbdx path/to/keyboard.kbd --list-aliases`
- Check a keyboard keymap without writing generated files:
  - `./kbdx path/to/keyboard.kbd --check`
- Format template-backed layout strings in place:
  - `./kbdx path/to/keyboard.kbd --format`
- Pretty-print the whole Scheme keymap file in place:
  - `./kbdx path/to/keyboard.kbd --indent`
- Generate outputs for a keyboard keymap:
  - `./kbdx path/to/keyboard.kbd --generate`
- Query, build, flash, or clean firmware for a keyboard keymap:
  - `./kbdx path/to/keyboard.kbd --info`
  - `./kbdx path/to/keyboard.kbd --build`
  - `./kbdx path/to/keyboard.kbd --build --flash`
  - `./kbdx path/to/keyboard.kbd --clean`

## Keyboard Makefile interface

When `./kbdx` receives a build-related command, it delegates to the selected
keyboard directory's `Makefile`. Keyboard Makefiles should expose these targets:

```
build
flash
info
clean
```

The selected keymap is passed as `KBD_KEYMAP`, without the `.kbd` suffix:

```
make -C path/to/keyboard KBD_KEYMAP=KEYMAP build
make -C path/to/keyboard KBD_KEYMAP=KEYMAP flash
make -C path/to/keyboard KBD_KEYMAP=KEYMAP info
make -C path/to/keyboard KBD_KEYMAP=KEYMAP clean
```

`./kbdx INPUT.kbd --build` and `./kbdx INPUT.kbd --flash` run `--generate`
before calling the Makefile target. `--info` is intentionally keyboard-defined;
for example, a keyboard may report firmware size, pin assignments, or other
implementation-specific details.

## Shared Makefiles

Every first-party Makefile includes both shared files:

```
include path/to/common.mk
include path/to/testing.mk
```

`common.mk` defines project paths, local tool paths, platform variables,
`KBDX`, `SCHEME`, and generated dependency-file inclusion. `testing.mk`
defines C build flags, Mockoto/FFI flags, and suffix rules used by tests and
host-side helper builds.

## DSL sketch

Top-level form:

```
(import (scheme base)
        (kbdx generator))

(keyboard
  (keymap-c "keyboard.c")
  (config-h "keyboard.h")
  (layer base
    ((0 0) => (KEY A))
    ((1 0) => (TOGGLE fn))
    ((2 0) => (MOMENT fn))
    ((0 1) => (MOD SHIFT))))
```

The input must import `(kbdx generator)` and evaluate one top-level
`(keyboard ...)` form.
`(keymap-c "path.c")` and `(config-h "path.h")` are optional. When omitted,
`--generate` defaults to `<input-basename>.c` and `<input-basename>.h`.
Modifiers must use the core-supported names: `CTRL`, `SHIFT`, `ALT`, `SUPER`,
`RIGHT_ALT`.
Keys inside `(KEY ...)` must use bare names such as `A`, `F1`, or
`LEFT_BRACKET`, not `KEY_A` / `KEY_F1`.

## Binding forms

A layer entry maps one key position to one binding form:

```
((col row) => BINDING-FORM)
```

The generator understands these binding forms:

```
(EMPTY) or _             no binding
(KEY key-name)           key press/release
(MOD modifier-name)      modifier press/release
(TOGGLE layer-name)      toggle layer
(MOMENT layer-name)      activate layer while held
(TAP-HOLD tap hold ms)   tap binding, or hold binding after timeout
(TAP-HOLD color tap hold ms)
                         colored tap-hold; same color composes as hold
(ACT function-name arg)  custom firmware action
```

`(EMPTY)` or `_` leaves the position empty.

`(KEY key-name)` emits a keycode. `key-name` must be a symbol such as `A`,
`F1`, `SLASH`, or `LEFT_BRACKET`. Use bare key names, not `KEY_A` /
`KEY_F1`.

`(MOD modifier-name)` emits a modifier key. `modifier-name` must be one of
`CTRL`, `SHIFT`, `ALT`, `SUPER`, or `RIGHT_ALT`.

`(TOGGLE layer-name)` toggles a layer. `layer-name` is user-defined: it must
name another layer in the same keyboard definition. Layer names may be symbols,
such as `fn`, or non-negative integers, such as `1`.

`(MOMENT layer-name)` activates a layer while held. It uses the same
`layer-name` rules as `(TOGGLE ...)`.

`(TAP-HOLD color tap hold ms)` delays a key decision until release, timeout, or
another key press. Release before timeout emits the tap binding as down/up.
Timeout emits the hold binding until release. Ordinary-key interruption is
declared by `(key-colors ...)` and `(tap-hold-interruptions ...)` in the
keyboard description. For example, `(key-colors (0 0 6) (1 7 13))` assigns
color `0` to columns 0–6 and color `1` to columns 7–13; each interruption rule
has the form `(tap|hold pending-tap-hold-color-class ordinary-key-color-class)`.
Color classes may be exact colors or `even`/`odd`, so `(hold even odd)` means an
opposite-hand ordinary key promotes every pending even-color TAP-HOLD to hold.
Each matrix frame is first inspected as a chord: a TAP-HOLD that was already
pending before the frame is promoted before bindings for the frame's new presses
are latched. Thus a layer-hold can select the layer binding for a newly pressed
key. Two TAP-HOLDs first pressed in the same frame are peers, so neither is
promoted by the other. Same-color non-white TAP-HOLDs hold together once every
pending key has reached `TAP_HOLD_COMPOSE_GRACE_MS` (default `120`). The
compatibility form `(TAP-HOLD tap hold ms)` uses white.

Within a frame, all releases are resolved in their reported order before the
hold and press phases. Therefore, a pending TAP-HOLD released in the same scan
as an opposite-hand press emits its tap; the press cannot retroactively promote
that released key to hold.

For modifier TAP-HOLDs, an ordinary-key HOLD interruption has a separate
`TAP_HOLD_OPPOSITE_HAND_GRACE_MS` grace (default `100` ms). An opposite-hand
key pressed before that grace taps the modifier key first; at or after the
grace it resolves the modifier key as hold. Layer TAP-HOLDs remain immediate.

After a tap, re-pressing the same tap-hold key within
`TAP_HOLD_REPRESS_MS` (default `100`) applies its tap binding for the entire
new press, bypassing tap-hold resolution. This allows a tap followed by a quick
press-and-hold to use the host's normal key repeat, such as Backspace repeat
for a Backspace/layer-tap key. Set `TAP_HOLD_REPRESS_MS` to `0` to disable
this behavior.

`(ACT function-name arg)` emits a custom firmware action. `function-name` is
user-defined: it must be a symbol naming a C action function visible from the
generated keymap. `arg` must be a non-negative integer.

String aliases are higher-level syntax. They are resolved into these binding
forms before code generation.

## Layout templates

Import `(kbdx layout)` to define template-backed layer forms directly in a
keyboard file:

```
(import (scheme base)
        (kbdx generator)
        (kbdx layout))

(define my-template "
┌──┐
│AA│
└──┘")

(define my-mapping '((AA 0 0)))
(define my-layer (layout-parser my-template my-mapping))

(keyboard
  (my-layer base "
┌──┐
│ /│
└──┘"))
```

A template is a string where every consecutive `[A-Za-z0-9]` run is a slot name
and every other character is a fixed stone. User layout strings must match the
stones exactly. Text inside slot positions is read as alias text;
spaces inside slots are padding, not `KEY_SPACE`. Import `(kbdx aliases short)`
to use `SPC`, or import `(kbdx aliases symbols)` to use `⎵`.

If a slot appears more than once, the layout may define an alias in one
occurrence, or in multiple occurrences with the same alias. Conflicting aliases
abort generation. `--format` only rewrites occurrences where the alias was
present; it does not copy that alias into other occurrences of the same slot.
Escaped `\\` and `\"` aliases consume two visual positions so source diagrams
stay aligned.

Inside layout strings, `/`, `'`, `.`, `,`, and similar key aliases are plain
characters. Only Scheme string escapes, such as `\\` and `\"`, need special
handling.

## Aliases

Import `(kbdx aliases)` when a keyboard file wants local string aliases:

```
(import (scheme base)
        (kbdx generator)
        (kbdx layout)
        (kbdx aliases))

(define inf-binding '(ACT action_print_config 0))
(define-alias ∞ inf-binding)

(define my-layer (layout-parser my-template my-mapping alias->binding))
```

`define-alias` treats its first argument as alias text, so `∞` above registers
the string `"∞"`. The binding expression is evaluated normally. An alias may
resolve to a binding form or to another alias name.

Standard alias groups can also be imported for aliases that lower to portable
`KEY` or `MOD` binding forms:

```
(import (scheme base)
        (kbdx generator)
        (kbdx layout)
        (kbdx aliases)
        (kbdx aliases short)
        (kbdx aliases navigation)
        (kbdx aliases symbols))
```

`(kbdx aliases short)` provides aliases such as `SPC`, `BSL`, `QUO`, `PGU`,
and `PGD`.

`(kbdx aliases navigation)` provides aliases such as `←`, `→`, `↑`, `↓`,
`⇞`, `⇟`, `⇱`, and `⇲`.

`(kbdx aliases symbols)` provides aliases such as `⎋`, `⌫`, `⌦`, `↵`, `⎵`,
`⇥`, `⌃`, `⇧`, `⌥`, `⌘`, and `⎇`.

The standard alias groups do not define aliases that lower to `(ACT ...)`.
Action aliases depend on keyboard firmware functions, so define them in the
keyboard file or in a keyboard-specific library.

## TAP-HOLD conformance

`conformance/kbdx/model/v2.scm` is the active declarative TAP-HOLD
specification.  `make -C conformance test` compares it with the C binder using
bounded, replayable traces for white interruption, color composition, timeout,
quick re-press, and 16-bit clock wraparound.  The older v0/v1 comparison stays
as a compatibility check for the ordinary-key subset.

## TrackPoint motion settings

The firmware uses counts per packet. Below saturation, output is the raw
movement multiplied by the lever compensation gain. At saturation entry,
the estimate starts at `124 * gain`; continued saturation makes it rise toward
124. Both keyboards share a circular vector limit of **124 counts per packet**
before pointer/scroll output scaling. There is no packet-rate assumption or
counts-per-second ceiling.

```scheme
(trackpoint
  (pointer (input-damp 5/26)
           (orientation 1 1)
           (rise-time-ms 600)
           (fastest-rise-time-ms 400)
           (quantization-scale 1))
  (scroll (input-damp 5/26)
          (orientation -1 1)
          (rise-time-ms 600)
          (fastest-rise-time-ms 400)
          (quantization-scale 1/32)))
```

`input-damp` is output counts per input count, rounded to Q8. Coefficients
accept ratios from 0 to 1, or legacy Q8 integers from 2 to 256. Each
orientation component is ±1. The supplied keymaps compensate the lever
length with `gain = 5 / length-mm`:

| Keyboard | Lever | Input gain | Scroll output scale |
| --- | --- | --- | --- |
| MiniDox default | 8 mm | 5/8 (160/256) | 1/64 |
| ErgoDox default and custom | 26 mm | 5/26 (49/256) | 1/32 |

Elapsed milliseconds control the rise, not the amount emitted per packet.
`rise-time-ms` is the normal time to close 90% of the gap to 124
(10–5,000 ms, default 600). Recent rising readings can choose a faster rate.
`fastest-rise-time-ms` limits that boost (default 400), so a flat approach
closes 90% in about 600 ms and a steep approach in about 400 ms. A nonzero
fastest time must be between 10 and `rise-time-ms`; 0 leaves history uncapped.
The rate is selected at saturation entry. In ideal arithmetic:

```text
fraction = 1 - 10^(-elapsed-ms / selected-rise-ms)
estimate += fraction * (124 - estimate)
```

The firmware approximates this curve with integer 1 ms steps and fractional
carry. It emits the resulting estimate once per received packet, including
packets with the same timestamp (which do not advance the rise). More packets
produce more movement, just as for the original 5 mm reference; the estimate
at a given elapsed time is independent of how a continuing interval is split.
The output vector is limited before mode scaling and retains fractional
movement afterward. Integer reports can shift fractions between packets.

Each received PS/2 byte is timestamped before queueing. Up to five unsaturated
packet values within 40 ms guide the history fit. The first packet starts at
the scaled reading without inventing an interval. A gap of at least 100 ms
expires continuation; silence generates no motion. Release or reversal
immediately returns to the measured value or starts the opposite estimate.
Mode changes and invalid packets clear accumulated motion. Transport resync
also discards partial packets while preserving a held scroll mode.

Keymaps that omit individual settings inherit gain `5/26`, rise times
`600`/`400` ms, pointer scale `1`, and scroll scale `1/32`. Keymaps with no
TrackPoint form use the matching core fallback. MiniDox explicitly uses its
8 mm gain and smaller scroll scale. Its `③⇕` binding enables scrolling
immediately on press and restores pointing on release.

The old `max-speed`, `recovery-band`, `recovery-alpha`, `recovery-beta`,
`input-smoothing-alpha`, and `quantization-carry` fields are rejected by
`--check` and `--generate`. Remove `max-speed`: the shared ceiling is fixed at
124 counts per packet. Use the rise times to control saturation buildup;
fractional carry is always enabled.

Validation:

```sh
make -C core test
make -C tools test
make -C keyboards/ergodox build test
make -C keyboards/minidox build test
```

`make -C core test` includes `core/trackpoint_timing_test.c`, which compares the
firmware's elapsed-time saturation rise against a floating-point oracle.
The core test suite is entirely C. Scheme binder conformance checks run
separately with `make -C conformance test`.
