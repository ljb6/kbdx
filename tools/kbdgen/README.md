# kbdgen

Generate keyboard source/config files from a small Scheme DSL.

## Requirements
- `chibi-scheme`

## Usage
- Generate `<input-basename>.c` and `<input-basename>.h` in the current directory:
  - `chibi-scheme tools/kbdgen/kbdgen.scm path/to/keyboard.kbd`

## DSL sketch

Top-level form:

```
(keyboard
  (layer base
    ((0 0) => (KEY A))
    ((1 0) => (TOGGLE fn))
    ((2 0) => (MOMENT fn))
    ((0 1) => (MOD SHIFT))))
```

The input must be a single top-level `(keyboard ...)` form.
Modifiers must use the core-supported names: `CTRL`, `SHIFT`, `ALT`, `SUPER`,
`RIGHT_ALT`.
Keys inside `(KEY ...)` must use bare names such as `A`, `F1`, or
`LEFT_BRACKET`, not `KEY_A` / `KEY_F1`.
