# Temporary Miryoku Support Plan

This is a temporary planning note. It is not a commitment to implement Miryoku
now.

Goal: identify what `kbdx` would need in order to support a faithful
Miryoku-style layout.

Miryoku is an ergonomic, minimal, orthogonal, universal layout with
implementations for QMK, ZMK, KMonad, KMK, Babel, and Oryx. The important part
for `kbdx` is not copying one firmware implementation, but supporting the
behavioral primitives that make the layout work.

## Current Assessment

`kbdx` is close enough to express a rough Miryoku-like keymap, but not yet close
enough for faithful support.

Already present or mostly present:

- generated keymaps from Scheme/string templates,
- named layers,
- key and modifier bindings,
- actions,
- momentary and toggle layers,
- transparent/no-op concepts in the model/generator,
- core tap-hold support,
- per-tap-hold timeout,
- action tap/hold sides,
- conformance checks for tap-hold timing and interruption,
- PS/2 mouse plumbing for the current Ergodox.

Main missing pieces:

- richer hold-tap policy for home-row mods,
- more layers / layer-count plumbing,
- first-class mod-tap and layer-tap authoring helpers,
- mouse movement/scroll/button intents in the generic core vocabulary,
- Auto Shift or an equivalent shifted-symbol strategy,
- optional thumb combos if we want Miryoku variants that use them,
- a generator-side Miryoku layout data model.

## Miryoku Feature Requirements

| Requirement | kbdx status | Blocking? | Notes |
| --- | --- | --- | --- |
| 36-key ortho logical layout mapped to physical keyboard | partial | yes | Layout templates can do this, but Miryoku-specific mapping data is not present. |
| Many layers, around 10 in common Miryoku descriptions | partial | yes | `KEYMAP_LAYERS` defaults to 4; generator/core build must support the needed count. |
| Home-row mods | partial | yes | Needs robust mod-tap and policy tuning. |
| Thumb layer-taps | partial | yes | Expressible as tap-hold with momentary layer hold. |
| Per-key tapping term | partial | maybe | Tap-hold has timeout per binding; needs ergonomic generator syntax. |
| Ignore mod-tap interrupt / typing-roll protection | no | yes | Miryoku QMK uses `IGNORE_MOD_TAP_INTERRUPT`; `kbdx` currently has a simpler policy. |
| Quick tap term behavior | no | maybe | Miryoku QMK sets `QUICK_TAP_TERM 0`; need decide equivalent semantics. |
| Positional / bilateral hold-tap | no | maybe | Not necessarily required for classic Miryoku QMK, but important for robust HRM variants. |
| Same-hand mods on sublayers | partial | yes | Requires enough layer entries and reliable mod/layer ordering. |
| Transparent/no-op semantics | partial | yes | Must be explicit and tested in generated C keymap. |
| Mouse layer | partial | yes | Need generic mouse button/move/scroll intents, not only Ergodox PS/2 side effects. |
| Media layer | partial | yes | Need complete enough HID/media keycode catalog and output path. |
| Navigation layer | yes | yes | Basic keycodes are present. |
| Number/symbol/function/button layers | partial | yes | Mostly keycode catalog and layer-count work. |
| Auto Shift | no | maybe | Miryoku QMK enables Auto Shift for non-alpha shifted behavior. Could instead encode shifted symbols differently. |
| Combos | no | optional | Miryoku core is commonly listed without combos; thumb-combo variants exist. |
| Tap dance | no | no | Not required for core Miryoku. |
| Sticky keys/layers | no | no | Not required for core Miryoku, but useful for variants. |
| Conditional layers | no | no | Not required for core Miryoku. |
| Runtime keymap editing | no | no | Not required. |

## Proposed Implementation Phases

### Phase 0: Decide Scope

Choose which target means "Miryoku support":

1. **Miryoku-inspired layout**
   Implement a hand-written layout with Miryoku-style home-row mods and layers.
   This is the smallest useful target.

2. **Faithful Miryoku keymap**
   Match Miryoku's layer set and behavior choices closely enough that a Miryoku
   user would recognize it.

3. **Miryoku generator/import path**
   Consume Miryoku/Babel-style data or maintain a compatible table format.

Recommended first target: **faithful hand-written Miryoku keymap for Ergodox or
Minidox**, without building a full Miryoku import system yet.

### Phase 1: Finish Tap-Hold As A User Feature

Core tap-hold exists, but Miryoku needs tap-hold to be comfortable enough for
home-row mods.

Tasks:

- Add or document first-class generator forms:
  - `(MOD-TAP MOD KEY TIMEOUT)`
  - `(LAYER-TAP LAYER KEY TIMEOUT)`
  - or keep generic `(TAP-HOLD tap hold timeout)` if that is preferred.
- Make sure layer names and modifier names work cleanly in these forms.
- Document exact tap-hold semantics:
  - tap on release before timeout,
  - hold on timeout,
  - hold on interrupt,
  - release behavior after held,
  - nested tap-hold unsupported if that remains the rule.
- Add conformance examples for Miryoku-like home-row mod traces.

Open design decision:

- Should `kbdx` keep one tap-hold policy or expose multiple policies?

For Miryoku, the most relevant missing policy is typing-roll protection. The
current hold-on-any-interrupt behavior may be too eager for home-row mods.

### Phase 2: Add Hold-Tap Policy Knobs Needed For HRMs

Miryoku-style home-row mods are where firmware behavior matters most.

Candidate policies:

- **Ignore mod-tap interrupt**
  A quick roll into another alpha should not accidentally become a modifier.

- **Prior idle requirement**
  Only allow hold behavior if the previous non-mod key was sufficiently long
  ago. This reduces accidental mods during fast typing.

- **Positional / bilateral hold-tap**
  Hold only when the interrupting key is on the opposite hand or in an allowlist.

- **Quick tap term**
  Define behavior for tap-then-hold. Miryoku QMK sets quick tap term to zero,
  disabling double-tap-hold auto-repeat for mod-tap/layer-tap keys.

Recommended path:

1. Add one explicit policy object/field to tap-hold.
2. Start with two policies:
   - current policy, for simple tap-hold,
   - Miryoku/home-row policy.
3. Extend the conformance model before extending the C binder.

### Phase 3: Increase Layer Capacity And Make Layer Semantics Explicit

Miryoku uses many layers. Keymap generation must support that without ad hoc
changes.

Tasks:

- Raise or configure `KEYMAP_LAYERS` for the target keyboard.
- Ensure generated `config.h` can set layer count.
- Ensure layer names can be numeric or symbolic.
- Confirm transparent vs no-op behavior in generated C, not only the Scheme
  model.
- Add a small conformance layout with more than four layers to catch layer-index
  assumptions.

Likely needed layers:

- Base
- Nav
- Mouse
- Media
- Num
- Sym
- Fun
- Button
- possibly extra alpha/layout layers depending on variant

### Phase 4: Mouse And Media Output Vocabulary

Miryoku includes mouse/media layers in common implementations.

Tasks:

- Extend `intent_kind` or add a separate output stream for:
  - mouse buttons,
  - mouse movement,
  - mouse scroll,
  - consumer/media usages.
- Decide whether mouse output belongs in generic core or keyboard-specific
  actions.
- Keep PS/2 physical input separate from keyboard-generated mouse intents.
- Add model events for mouse output so conformance can compare them.

This is also needed for the user's existing PS/2 use case:

> mouse button 3 taps as button 3, but on hold switches the PS/2 mouse state
> into scrolling mode.

### Phase 5: Keycode And Alias Coverage

Miryoku needs a complete enough vocabulary for symbols, navigation, function,
media, mouse, and modifiers.

Tasks:

- Audit HID keycodes in `core/keycodes.h`.
- Add missing keyboard usages needed by Miryoku layers.
- Add consumer/media usages if the existing key intent path can represent them,
  or add a consumer intent type.
- Extend alias catalogs:
  - short ASCII labels,
  - navigation labels,
  - symbol labels,
  - Miryoku-friendly layer/key aliases.

### Phase 6: Auto Shift Or Shifted Symbol Strategy

Miryoku QMK enables Auto Shift while disabling alpha auto-shift. This seems to
support shifted non-alpha behavior without applying it to letters.

Options for `kbdx`:

1. Implement Auto Shift.
2. Avoid Auto Shift initially by encoding shifted symbols as explicit modifier
   chords/actions.
3. Use macros/actions for shifted symbols.

Recommended first target: avoid Auto Shift unless the Miryoku layer tables make
it clearly necessary. Implementing robust tap-hold should come first.

### Phase 7: Optional Thumb Combos

Miryoku QMK has optional thumb combo configuration. Core Miryoku is commonly
described without combos, so this should not block initial support.

Tasks if enabled later:

- Add combo detector before normal keymap resolution.
- Support timeout.
- Decide whether combo output can be any binding or only key/mod/action.
- Define overlapping combo priority.
- Define interaction with tap-hold.
- Add conformance tests before using it in a real layout.

### Phase 8: Miryoku Layout Data

Once behavior primitives exist, decide how to represent the layout.

Options:

1. Hand-write `keyboards/ergodox/miryoku.kbd`.
2. Add `keyboards/minidox/miryoku.kbd` for a smaller board target.
3. Create a `kbdx/miryoku` Scheme helper library that expands Miryoku layer
   tables into a keyboard layout.
4. Consume Miryoku Babel output or maintain a compatible local table.

Recommended first target:

- Hand-write one `.kbd` file using existing string-template layout support.
- Avoid creating a `kbdx miryoku` package until the layout stabilizes.

## Conformance Plan

Before using Miryoku daily, add targeted conformance shapes:

### Home-Row Mod Shape

Small synthetic layout:

- one alpha mod-tap on left hand,
- one alpha mod-tap on right hand,
- one ordinary alpha on each hand,
- one thumb layer-tap.

Scenarios:

- quick tap emits alpha,
- hold emits modifier,
- same-hand roll does not accidentally modify if we add positional policy,
- cross-hand chord does modify,
- tap-hold release order leaves no stuck modifiers.

### Layer-Tap Shape

Scenarios:

- tap thumb key emits its tap key,
- hold thumb key activates layer,
- key pressed while layer held resolves on that layer,
- release returns to base,
- layer + home-row modifier can be held in either order.

### Mouse Layer Shape

Scenarios:

- mouse button press/release intents balance,
- scroll/move intents are emitted only while layer or mode is active,
- tap-hold mouse button 3 tap vs scroll-mode hold works.

### Buffer Pressure Shape

Keep the current reduced-buffer strategy, because Miryoku layers may emit bursts
through tap-hold release and macros/actions later.

## Minimum Viable Miryoku Checklist

The smallest credible Miryoku target needs:

- [ ] layer count configurable above current default,
- [ ] clear generated transparent/no-op semantics,
- [ ] first-class user syntax for mod-tap and layer-tap,
- [ ] home-row-mod-friendly tap-hold policy,
- [ ] Miryoku layer table for one keyboard,
- [ ] enough keycodes for nav/num/sym/fun/button layers,
- [ ] mouse/media output vocabulary or explicit decision to stub those layers,
- [ ] conformance tests for home-row mods and layer-taps,
- [ ] real firmware test on board.

Nice-to-have, not initial blockers:

- [ ] combos,
- [ ] tap dance,
- [ ] sticky key/layer,
- [ ] Auto Shift,
- [ ] Miryoku Babel import,
- [ ] multiple alpha layout variants.

## References

- Miryoku repository: https://github.com/manna-harbour/miryoku
- Miryoku QMK config: https://github.com/manna-harbour/miryoku_qmk
- Miryoku ZMK implementation: https://github.com/manna-harbour/miryoku_zmk
- KeymapDB Miryoku summary: https://keymapdb.com/keymaps/manna_harbour/
- ZMK hold-tap docs: https://zmk.dev/docs/keymaps/behaviors/hold-tap
- QMK tap-hold docs: https://docs.qmk.fm/tap_hold
