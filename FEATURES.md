# Keyboard Firmware Feature Matrix

This is a planning inventory, not a roadmap commitment. It compares `kbdx`
against feature families found in ZMK and QMK so we can later decide what is
worth adding.

Legend:

- `yes`: available as a normal feature.
- `partial`: some useful pieces exist, but not the full feature family.
- `custom`: possible through user code, not a first-class declarative feature.
- `no`: not currently supported.
- `n/a`: not applicable to that firmware style.

## Summary Matrix

| Feature | kbdx | ZMK | QMK | Notes |
| --- | --- | --- | --- | --- |
| Key press/release | yes | yes | yes | Basic HID keyboard output. |
| Modifiers | yes | yes | yes | `kbdx` has `MOD` bindings and modifier intents. |
| Media / consumer keys | partial | yes | yes | `kbdx` has some HID media keycodes, but not a full consumer/system catalog. |
| Layers | yes | yes | yes | `kbdx` has active layer stack by highest active layer. |
| Transparent binding | partial | yes | yes | Model/generator has transparent concepts; C keymap currently uses zero/none semantics plus lookup behavior. |
| None / no-op binding | yes | yes | yes | `EMPTY` / no binding / no-op style behavior exists. |
| Momentary layer | yes | yes | yes | `kbdx` has internal momentary layer action. |
| Toggle layer | yes | yes | yes | `kbdx` has internal toggle layer action. |
| To layer / exclusive layer | no | yes | yes | Enable target layer and disable other non-default layers. |
| Default layer switch | no | partial | yes | ZMK has layer behaviors and settings patterns; QMK has `DF`. |
| Layer locking | no | yes | custom | ZMK supports locking for layer behaviors. |
| Conditional / tri-layer | no | yes | yes | Activate a layer when a set of layers is active. |
| Hold-tap / dual-role | partial | yes | yes | `kbdx` has core tap-hold; policy knobs are still minimal. |
| Mod-tap | partial | yes | yes | Expressible as tap-hold with modifier hold, but needs generator polish and tuning. |
| Layer-tap | partial | yes | yes | Expressible as tap-hold with momentary-layer hold. |
| Tap-hold interrupt policies | partial | yes | yes | `kbdx` currently has one policy; ZMK/QMK expose more knobs. |
| Positional hold-tap | no | yes | custom | Useful for home-row mods. |
| Quick tap / tap-then-hold behavior | no | yes | yes | Miryoku QMK disables double-tap-hold repeat with `QUICK_TAP_TERM=0`. |
| Retro tap | no | yes | yes | Tap on release after a hold with no interruption. |
| Hold while undecided | no | yes | custom | Hold behavior is pressed immediately while decision is pending. |
| Tap dance / tap-tap | no | yes | yes | One tap vs two taps vs more. |
| Combos / chords | no | yes | yes | Multiple key positions within timeout trigger a binding. |
| Sticky key / one-shot modifier | no | yes | yes | Modifier stays active for the next key. |
| Sticky layer / one-shot layer | no | yes | yes | Layer stays active for the next key. |
| Key toggle / key lock | no | yes | yes | Toggle a key press until toggled/released by other means. |
| Caps Word | no | yes | yes | Caps until a non-word key is pressed. |
| Key repeat | no | yes | yes | Repeat the last keycode/usage. |
| Auto Shift | no | no | yes | QMK feature; Miryoku QMK uses it for non-alpha shifted behavior. |
| Mod morph / key override | no | yes | yes | Behavior changes when modifiers are held. |
| Grave Escape | no | yes | yes | Special case of mod morph / custom key override. |
| Macros | no | yes | yes | Sequence of press/tap/release actions with timing. |
| Parameterized macros | no | yes | custom | ZMK supports up to two behavior parameters. |
| Unicode input helpers | no | custom | yes | QMK has Unicode features; ZMK usually uses macros/host methods. |
| Mouse buttons | partial | yes | yes | `kbdx` has mouse-button action plumbing for PS/2 use. |
| Mouse movement keys | no | yes | yes | Keyboard-driven relative pointer movement. |
| Mouse scroll keys | partial | yes | yes | `kbdx` has PS/2 scroll mode plumbing, not general scroll behavior. |
| Pointing device input | partial | yes | yes | `kbdx` has PS/2 mouse decoder for Ergodox. |
| Sensor / encoder rotation | no | yes | yes | ZMK has sensor rotation behaviors; QMK has encoder hooks. |
| Bluetooth profile control | no | yes | no | ZMK-specific BLE behavior family. |
| Output selection USB/BLE | no | yes | no | ZMK-specific endpoint selection. |
| Reset / bootloader binding | no | yes | yes | Useful for firmware maintenance. |
| RGB underglow / backlight behaviors | no | yes | yes | Board/device feature, not core binder semantics. |
| External power / soft off | no | yes | partial | ZMK has battery-oriented power behaviors. |
| Runtime keymap editing | no | yes | partial | ZMK Studio / VIA/Vial-like class of features. |
| Declarative layout generator | yes | partial | partial | `kbdx` has Scheme/string-template generator; ZMK uses devicetree. |
| Alias catalogs for string layouts | yes | n/a | n/a | `kbdx`-specific layout authoring feature. |
| Conformance model checking | yes | no | no | `kbdx`-specific testing approach here. |

## Core Key Output

### Key Press / Release

Basic binding from a physical key position to a HID keyboard keycode. This is
the foundation of all keymaps.

`kbdx` status: implemented as `KEY` / `BINDING_KEY`.

### Modifiers

Modifier bindings emit modifier press/release intents such as Ctrl, Shift, Alt,
Super, and right-side variants.

`kbdx` status: implemented as `MOD` / `BINDING_MOD`.

### Media And Consumer Keys

Consumer/media usages include volume, playback, brightness, and application
controls. ZMK and QMK expose broad keycode catalogs. `kbdx` has some media
keycodes, but the catalog and output path should be reviewed before calling this
complete.

## Layer Features

### Layers

Layers let the same physical key resolve differently depending on active layer
state. ZMK and QMK scan active layers by priority. `kbdx` tracks active layers
through a bitmask and resolves through the highest active layer.

### Transparent

A transparent binding passes lookup to a lower active layer. In ZMK this is
`&trans`; in QMK this is `KC_TRNS` / `_______`.

`kbdx` has transparent concepts in the Scheme model and generator, but the C
keymap semantics should be made explicit before relying on it as a user-facing
feature.

### None / No-op

A no-op binding intentionally consumes the key and emits nothing. This differs
from transparent lookup.

### Momentary Layer

Enable a layer while the key is held. `kbdx` has this as an internal action.

### Toggle Layer

Toggle a layer on/off. `kbdx` has this as an internal action.

### To Layer / Exclusive Layer

Enable one layer and disable other non-default layers. This is useful for moving
between persistent modes.

`kbdx` status: missing.

### Default Layer Switch

Change the base/default layer. QMK has `DF(layer)`. This is useful for QWERTY /
Colemak / game-mode base switching.

`kbdx` status: missing.

### Layer Locking

Prevent a momentary layer release from deactivating a layer that was explicitly
locked by a toggle/to behavior. ZMK supports this on layer behaviors.

`kbdx` status: missing.

### Conditional Layers

Activate a layer when a set of other layers is active. The common case is
Lower + Raise => Adjust.

`kbdx` status: missing.

## Tap-Hold And Dual-Role Features

### Hold-Tap

A key has one behavior when tapped and another when held. This is the generic
primitive behind mod-tap and layer-tap.

`kbdx` status: core support exists, including timeout, hold-on-interrupt, action
tap/hold sides, and conformance coverage. Missing pieces are mostly policy
configuration and generator ergonomics.

### Mod-Tap

Tap sends a normal key; hold sends a modifier. This is the basis for home-row
mods.

`kbdx` status: expressible as tap-hold, but should probably get a first-class
authoring helper.

### Layer-Tap

Tap sends a key; hold activates a layer. This is a common thumb-key behavior.

`kbdx` status: expressible as tap-hold with momentary layer hold.

### Tap-Hold Policy Knobs

ZMK and QMK both expose knobs for resolving ambiguous tap-hold traces. Important
families:

- tapping term per behavior/key,
- interrupt flavor,
- quick tap / tap-then-hold behavior,
- prior idle requirement,
- positional hold-trigger key positions,
- hold trigger on release,
- retro tap,
- hold while undecided.

`kbdx` status: minimal. The current behavior is intentionally small and
conformance-tested, but it is not yet a full home-row-mod tuning system.

### Positional Hold-Tap

Only allow hold behavior when the interrupting key is in a configured position
set. This is especially useful for bilateral home-row mods: same-hand rolls
become taps; cross-hand chords become holds.

`kbdx` status: missing.

### Hold While Undecided

Press the hold behavior immediately, then undo/transition if the key resolves
as a tap. This matters for modifier + mouse interactions and some low-latency
modifier use cases.

`kbdx` status: missing.

### Retro Tap

If a hold-tap key is held past the tapping term and released without any other
key involvement, emit the tap behavior. This can make solo holds less surprising
for home-row mods.

`kbdx` status: missing.

## Multi-Tap And Chording

### Tap Dance / Tap-Tap

Choose behavior by tap count: one tap, two taps, three taps, etc. ZMK and QMK
resolve tap-dance on timeout or interruption.

`kbdx` status: missing.

### Combos / Chords

Press a set of key positions within a timeout to trigger a behavior. Advanced
forms include layer restrictions, overlapping combos, slow release, and combos
that invoke arbitrary behaviors.

`kbdx` status: missing.

## Sticky / One-Shot Features

### Sticky Key / One-Shot Modifier

Tap a modifier, then apply it to the next key. Holding it can still behave as a
normal modifier.

`kbdx` status: missing.

### Sticky Layer / One-Shot Layer

Tap a layer key, then apply the layer to the next key. This is useful for small
keyboards and can be combined with sticky modifiers.

`kbdx` status: missing.

## Morphing And Override Features

### Mod Morph / Key Override

Change the key behavior depending on currently held modifiers. Examples:
Backspace normally, Delete with Shift; Escape normally, Grave with Shift/GUI.

`kbdx` status: missing.

### Grave Escape

A common special case: Escape normally, Grave when Shift or GUI is held.

`kbdx` status: missing as a built-in; possible later as a mod-morph instance.

## Macro And Sequence Features

### Macros

Run a sequence of behavior events. Useful details include press/tap/release
modes, wait times, tap times, and pause-until-release.

`kbdx` status: missing.

### Parameterized Macros

Define a macro once and pass parameters from the keymap binding.

`kbdx` status: missing.

### Unicode Helpers

Host-specific input sequences for Unicode characters.

`kbdx` status: missing. This may belong above the core binder as a keyboard or
host-specific action rather than a core binding.

## Word / Repeat Features

### Caps Word

Activate shifted output for word characters and deactivate automatically on a
non-word key.

`kbdx` status: missing.

### Key Repeat

Repeat the last keycode or usage.

`kbdx` status: missing.

### Auto Shift

Holding a key beyond a timeout emits the shifted version of that key. QMK has a
feature for this. ZMK does not have the same first-class feature in its behavior
overview.

`kbdx` status: missing.

### Key Toggle / Key Lock

Toggle a key press until explicitly toggled off or released by another path.

`kbdx` status: missing.

## Mouse, Pointing, And Sensor Features

### Mouse Buttons

Emit mouse button press/release.

`kbdx` status: partial. There is action plumbing for mouse buttons in the
Ergodox firmware.

### Mouse Movement Keys

Keyboard bindings that emit relative pointer movement.

`kbdx` status: missing.

### Mouse Scroll Keys

Keyboard bindings that emit scroll events.

`kbdx` status: partial. The Ergodox firmware has PS/2 mouse scroll-mode logic,
but the core binding vocabulary does not yet expose general scroll intents.

### Pointing Device Input

Support a physical pointing device such as a PS/2 mouse/trackpoint.

`kbdx` status: partial. There is a PS/2 decoder and Ergodox integration.

### Sensor / Encoder Rotation

Map encoder rotation to behaviors.

`kbdx` status: missing.

## Device And Host Features

### Reset / Bootloader

Bindings to reset the keyboard or enter bootloader.

`kbdx` status: missing.

### Bluetooth Profile Control

Switch, clear, or disconnect BLE profiles.

`kbdx` status: not applicable until/unless BLE is supported.

### Output Selection

Choose USB vs BLE output.

`kbdx` status: not applicable until/unless multiple host outputs exist.

### Lighting / Power

RGB, backlight, external power, and soft-off behaviors.

`kbdx` status: missing and board-specific.

## Tooling And Runtime Features

### Runtime Keymap Editing

ZMK Studio and VIA/Vial-like systems allow changing keymaps without rebuilding
firmware.

`kbdx` status: missing. This is a large architectural feature.

### Declarative Layout Generation

Generate firmware keymap/config code from a higher-level keymap file.

`kbdx` status: implemented through the Scheme-based `kbdx` tool and string
layout templates.

### Alias Catalogs

Short labels or Unicode labels for string-based layouts.

`kbdx` status: implemented in the generator tooling.

### Conformance Model Checking

Run generated input traces through both the C implementation and a high-level
model.

`kbdx` status: implemented for binder/tap-hold conformance. This is not a ZMK
or QMK user feature; it is a project testing feature.

## References

- ZMK behavior overview: https://zmk.dev/docs/keymaps/behaviors
- ZMK hold-tap behavior: https://zmk.dev/docs/keymaps/behaviors/hold-tap
- ZMK tap-dance behavior: https://zmk.dev/docs/keymaps/behaviors/tap-dance
- ZMK combos: https://zmk.dev/docs/keymaps/combos
- ZMK macro behavior: https://zmk.dev/docs/keymaps/behaviors/macros
- ZMK conditional layers: https://zmk.dev/docs/keymaps/conditional-layers
- ZMK mouse emulation: https://zmk.dev/docs/keymaps/behaviors/mouse-emulation
- QMK tap dance: https://docs.qmk.fm/features/tap_dance
- QMK combos: https://docs.qmk.fm/features/combo
- QMK tap-hold options: https://docs.qmk.fm/tap_hold
- QMK one-shot keys: https://develop-docs.qmk.fm/one_shot_keys
- Miryoku: https://github.com/manna-harbour/miryoku
