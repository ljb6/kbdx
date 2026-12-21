# Atreus 42 Firmware And Tests

This directory contains firmware, generated keymaps, and host-side tests for a
single-controller Atreus 42 (ATmega32U4: Teensy or Pro Micro).  Its complete
matrix is connected directly to the controller; it has no split-hand transport,
MCP23018, TWI, LED, PS/2 or TrackPoint support.

## Layout

- `Makefile` is the top-level entrypoint.
- `Makefile.firmware` builds the AVR firmware.
- `Makefile.test` builds and runs Atreus 42 host-side tests.
- `layout.scm` contains the Atreus 42 layout template and slot map.
- `both_hands.c` scans the complete direct matrix. Fill in its row and column
  port-bit placeholders before building firmware for a physical keyboard.
- `aliases.scm` contains keyboard-specific key/action aliases.
- `default.kbd` is the default keymap input consumed by `./kbdx` (QWERTY with
  home-row mods).
- `ljb6.kbd` is an alternative Colemak-DH keymap with raise/lower layers,
  selected with `KBD_KEYMAP=ljb6`.

## Common Commands

Check, generate, and inspect the keymap through the public CLI:

```sh
./kbdx keyboards/atreus42/default.kbd --check
./kbdx keyboards/atreus42/default.kbd --generate
./kbdx keyboards/atreus42/default.kbd --info
```

Build firmware through the keyboard Makefile:

```sh
make -C keyboards/atreus42 build
```

Build another keymap by setting `KBD_KEYMAP` (run `make clean` when switching):

```sh
make -C keyboards/atreus42 clean
make -C keyboards/atreus42 KBD_KEYMAP=ljb6 build
```

Upload the firmware to a Teensy with `teensy_loader_cli`:

```sh
make -C keyboards/atreus42 flash
```

Upload the firmware to a Pro Micro (Caterina bootloader) with `avrdude`.
Double-tap RST to GND to enter the bootloader, find the port that appears
(it only exists for about 8 seconds), and pass it as `PORT`:

```sh
ls /dev/cu.usbmodem*
make -C keyboards/atreus42 flash-promicro PORT=/dev/cu.usbmodemXXXX
```

`flash-promicro` flashes the existing `firmware.hex`, so build it first. The
bootloader key (`BTL`) only works on a Teensy; on a Pro Micro use the reset
double-tap instead.

Run Atreus 42 host-side tests:

```sh
make -C keyboards/atreus42 test
```

## Error Reporting

USB debug reports errors through the shared `core/error.h` interface:

```text
error: code=1 count=1 intent buffer overflow [fatal]
```

Lost keyboard edges/intents and initialization failures are fatal. The
firmware sends reports releasing all keys and modifiers,
then stops scanning. Restart the keyboard after correcting the fault.

USB report failures are recoverable and counted while scanning continues.
Counters saturate at 255; repeated errors are reported at the first
observation and powers of two to limit debug traffic.
