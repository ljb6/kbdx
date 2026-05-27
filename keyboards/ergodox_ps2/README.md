# Ergodox+PS/2 Firmware And Tests

This directory contains the firmware, generated keyboard config, and
keyboard-specific host-side tests for `ergodox_ps2`.

This is a modified stock Ergodox. It is a hardware variant with a
PS/2 mouse module wired into the controller. The important non-standard
differences are:

- `PD2` is reserved for the PS/2 USART path.
- `PD5` is used with `PD2` for the PS/2 mouse connection.
- the matrix uses `PD4` where the default Ergodox wiring would otherwise use
  `PD2`.
- the firmware includes PS/2 mouse transport, packet decoding, etc.

To use this, cut the matrix trace that normally connects to PD2, then solder a
jumper from that trace to PD4. Connect the DAT and CLK pins of the PS/2 module
to PD2 and PD5 respectively.

## Layout

- `Makefile` is the top-level entrypoint.
- `Makefile.firmware` builds the AVR firmware.
- `Makefile.test` builds and runs `ergodox_ps2` host-side tests.
- `keyboard.kbd` is the keymap input consumed by `./kbdx`.
- `mcp23018_test.scm` exercises real `mcp23018.c` through Mockoto `twi` mocks
  and chibi-c bindings.
- `left_hand_test.scm` exercises real `left_hand.c` and `mcp23018.c` through
  the same mocked `twi` seam.
- `models/` contains shared Scheme-side models used by the board tests.

## Common Commands

Check, generate, and inspect the keymap through the public CLI:

```sh
./kbdx keyboards/ergodox_ps2/keyboard.kbd --check
./kbdx keyboards/ergodox_ps2/keyboard.kbd --generate
./kbdx keyboards/ergodox_ps2/keyboard.kbd --info
```

Build firmware through the keyboard Makefile:

```sh
make -C keyboards/ergodox_ps2 build
```

Upload the firmware with `teensy_loader_cli`:

```sh
make -C keyboards/ergodox_ps2 flash
```

Run `ergodox_ps2` host-side tests:

```sh
make -C keyboards/ergodox_ps2 test
```
