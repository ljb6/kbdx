# Ergodox Firmware And Tests

This directory contains the Ergodox firmware, generated keyboard config, and
Ergodox-specific host-side tests.

Use it for board-specific behavior that does not belong in `core/`, including:

- scan and wiring assumptions
- generated keyboard config checks
- board-specific actions
- hardware-boundary tests using mocks or fakes

Generic reusable unit tests stay in `core/`.

## Layout

- `Makefile` is the top-level entrypoint.
- `Makefile.firmware` builds the AVR firmware.
- `Makefile.test` builds and runs Ergodox host-side tests.
- `keyboard.kbd` is the keymap input consumed by `./kbdx`.
- `mcp23018_test.scm` exercises real `mcp23018.c` through Mockoto `twi` mocks
  and chibi-c bindings.
- `left_hand_test.scm` exercises real `left_hand.c` and `mcp23018.c` through
  the same mocked `twi` seam.
- `models/` contains shared Scheme-side models used by the board tests.

Generated host-side test artifacts are written in this directory, for example:

- `twi_mock.c`, `twi_mock.h`
- `*_ffi.c`
- `*_ffi.dylib` or `*_ffi.so`
- `*.log`

## Common Commands

Check, generate, and inspect the Ergodox keymap through the public CLI:

```sh
./kbdx keyboards/ergodox/keyboard.kbd --check
./kbdx keyboards/ergodox/keyboard.kbd --generate
./kbdx keyboards/ergodox/keyboard.kbd --info
```

Build firmware through the keyboard Makefile:

```sh
make -C keyboards/ergodox build
```

or through `./kbdx`, which generates first:

```sh
./kbdx keyboards/ergodox/keyboard.kbd --build
```

Run Ergodox host-side tests:

```sh
make -C keyboards/ergodox test
```

Run only the host-side build/test path directly:

```sh
make -C keyboards/ergodox -f Makefile.test test
```

Build one boundary-test FFI library directly:

```sh
make -C keyboards/ergodox -f Makefile.test mcp23018_ffi.dylib
make -C keyboards/ergodox -f Makefile.test left_hand_ffi.dylib
```
