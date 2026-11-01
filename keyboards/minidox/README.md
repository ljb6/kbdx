# Minidox Firmware And Tests

This directory contains firmware, generated keymaps, and host-side tests for a
single-controller Minidox.  Its complete matrix is connected directly to the
Teensy; it has no split-hand transport, MCP23018, TWI, or LED support.

## Layout

- `Makefile` is the top-level entrypoint.
- `Makefile.firmware` builds the AVR firmware.
- `Makefile.test` builds and runs Minidox host-side tests.
- `layout.scm` contains the Minidox layout template and slot map.
- `both_hands.c` scans the complete direct matrix. Fill in its row and column
  port-bit placeholders before building firmware for a physical keyboard.
- `aliases.scm` contains keyboard-specific key/action aliases.
- `default.kbd` is the default keymap input consumed by `./kbdx`.

## Common Commands

Check, generate, and inspect the keymap through the public CLI:

```sh
./kbdx keyboards/minidox/default.kbd --check
./kbdx keyboards/minidox/default.kbd --generate
./kbdx keyboards/minidox/default.kbd --info
```

Build firmware through the keyboard Makefile:

```sh
make -C keyboards/minidox build
```

Upload the firmware with `teensy_loader_cli`:

```sh
make -C keyboards/minidox flash
```

Run Minidox host-side tests:

```sh
make -C keyboards/minidox test
```

## Error Reporting

USB debug reports errors through the shared `core/error.h` interface:

```text
error: code=1 count=1 intent buffer overflow [fatal]
```

Lost keyboard edges/intents and initialization failures are fatal. The
firmware sends reports releasing all keys, modifiers, and mouse buttons,
then stops scanning. Restart the keyboard after correcting the fault.

PS/2 errors and USB report failures are recoverable and counted while
scanning continues. Counters saturate at 255; repeated errors are reported
at the first observation and powers of two to limit debug traffic. Lost
PS/2 bytes discard the damaged stream and reset its decoder while
preserving a held scroll mode.
