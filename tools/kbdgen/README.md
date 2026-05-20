# kbdgen

Generate keyboard source/config files from a small Scheme DSL.

## Requirements
- `chibi-scheme`

## Usage
- Show command-line help:
  - `chibi-scheme -I tools/kbdgen tools/kbdgen/kbdgen.scm --help`
- Generate `<input-basename>.c` and `<input-basename>.h` in the current directory:
  - `chibi-scheme -I tools/kbdgen -I path/to/keyboard-dir tools/kbdgen/kbdgen.scm path/to/keyboard.kbd`
- List binding forms and aliases:
  - `chibi-scheme -I tools/kbdgen tools/kbdgen/kbdgen.scm --list`
- List binding forms and their accepted key/modifier arguments:
  - `chibi-scheme -I tools/kbdgen tools/kbdgen/kbdgen.scm --list-bindings`
- List string aliases:
  - `chibi-scheme -I tools/kbdgen tools/kbdgen/kbdgen.scm --list-aliases`
- List only key names or modifier names:
  - `chibi-scheme -I tools/kbdgen tools/kbdgen/kbdgen.scm --list-keys`
  - `chibi-scheme -I tools/kbdgen tools/kbdgen/kbdgen.scm --list-modifiers`
- List the same information after loading a keyboard file, including aliases
  registered by that file:
  - `chibi-scheme -I tools/kbdgen -I path/to/keyboard-dir tools/kbdgen/kbdgen.scm --input path/to/keyboard.kbd --list`
  - `chibi-scheme -I tools/kbdgen -I path/to/keyboard-dir tools/kbdgen/kbdgen.scm path/to/keyboard.kbd --list`

## DSL sketch

Top-level form:

```
(import (scheme base)
        (kbdx generator))

(keyboard
  (layer base
    ((0 0) => (KEY A))
    ((1 0) => (TOGGLE fn))
    ((2 0) => (MOMENT fn))
    ((0 1) => (MOD SHIFT))))
```

The input must import `(kbdx generator)` and evaluate one top-level
`(keyboard ...)` form.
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

(define my-template
"┌──┐
│AA│
└──┘")

(define my-mapping '((AA 0 0)))
(define my-layer (layout-parser my-template my-mapping))

(keyboard
  (my-layer base
"┌──┐
│ /│
└──┘"))
```

A template is a string where every consecutive `[A-Za-z0-9]` run is a slot name
and every other character is a fixed stone. User layout strings must match the
stones exactly. Text inside slot positions is read as alias text;
spaces inside slots are padding, not `KEY_SPACE`. Import `(kbdx aliases short)`
to use `SPC`, or import `(kbdx aliases symbols)` to use `⎵`.

If a slot appears more than once, the layout may define an alias in any one
occurrence, or multiple occurrences with the same alias. Conflicting aliases
abort generation. Escaped `\\` and `\"` aliases consume two visual positions so
source diagrams stay aligned.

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
