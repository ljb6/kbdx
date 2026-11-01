# Ergodox+PS/2 Firmware And Tests

This directory contains the firmware, generated keyboard config, and
keyboard-specific host-side tests for `ergodox`.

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
- `Makefile.test` builds and runs `ergodox` host-side tests.
- `layout.scm` contains the Ergodox+PS/2 layout template and slot map.
- `aliases.scm` contains keyboard-specific key/action aliases.
- `default.kbd` is the default keymap input consumed by `./kbdx`.
- `mcp23018_test.scm` exercises real `mcp23018.c` through Mockoto `twi` mocks
  and chibi-c bindings.
- `left_hand_test.scm` exercises real `left_hand.c` and `mcp23018.c` through
  the same mocked `twi` seam.
- `models/` contains shared Scheme-side models used by the board tests.

## Common Commands

Check, generate, and inspect the keymap through the public CLI:

```sh
./kbdx keyboards/ergodox/default.kbd --check
./kbdx keyboards/ergodox/default.kbd --generate
./kbdx keyboards/ergodox/default.kbd --info
```

Build firmware through the keyboard Makefile:

```sh
make -C keyboards/ergodox build
```

Upload the firmware with `teensy_loader_cli`:

```sh
make -C keyboards/ergodox flash
```

Run `ergodox` host-side tests:

```sh
make -C keyboards/ergodox test
```

## Error Reporting

USB debug reports errors through the shared `core/error.h` interface:

```text
error: code=1 count=1 intent buffer overflow [fatal]
```

Lost keyboard edges/intents and initialization failures are fatal. The
firmware sends reports releasing all keys, modifiers, and mouse buttons,
then stops scanning and flashes LED1/LED3 alternately with LED2. Restart
the keyboard after correcting the fault.

PS/2 errors, USB report failures, and transient left-hand/TWI failures are
recoverable. They are counted while scanning continues. Counters saturate
at 255; repeated errors are reported at the first observation and powers
of two to limit debug traffic. Lost PS/2 bytes discard the damaged stream
and reset its decoder while preserving a held scroll mode. TWI waits time
out after 10 ms instead of hanging the scan loop.
