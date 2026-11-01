#include "binder.h"
#include "intent.h"
#include "edge.h"
#include "keycodes.h"
#include "keymap.h"
#include "pk.h"
#include "log.h"
#include "now.h"
#include "error.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LAYERS      8
#define BASE_LAYER_MASK 0x01
#define TAP_HOLD_COLOR_WHITE 0

#ifndef BINDER_LOG_TRANSITIONS
#define BINDER_LOG_TRANSITIONS 0
#endif

#if BINDER_LOG_TRANSITIONS
#define binder_log_transition(...)                                             \
    do {                                                                       \
        log_debug(__VA_ARGS__);                                                \
    } while (0)
#else
#define binder_log_transition(...)                                             \
    do {                                                                       \
    } while (0)
#endif

enum tap_hold_state {
    TAP_HOLD_NONE = 0,
    TAP_HOLD_PENDING,
    TAP_HOLD_HELD,
    TAP_HOLD_TAPPING,
};

static inline bool
key_flag_get(const uint8_t *flags, uint8_t pk)
{
    return (flags[pk >> 3] & (1u << (pk & 7u))) != 0;
}

static inline void
key_flag_set(uint8_t *flags, uint8_t pk, bool value)
{
    uint8_t mask = (uint8_t)(1u << (pk & 7u));
    if (value)
        flags[pk >> 3] |= mask;
    else
        flags[pk >> 3] &= (uint8_t)~mask;
}

struct binder *
binder_make(void)
{
    struct binder *bnd = calloc(1, sizeof(*bnd));
    if (!bnd)
        return NULL;
    binder_reset(bnd);
    return bnd;
}

void
binder_free(struct binder *bnd)
{
    if (!bnd)
        return;
    free(bnd);
}

void
binder_reset(struct binder *bnd)
{
    bnd->laymask = 0;
    bnd->layer   = 0;
    memset(bnd->active, 0, sizeof(bnd->active));
    memset(bnd->press_ms, 0, sizeof(bnd->press_ms));
    memset(bnd->tap_release_ms, 0, sizeof(bnd->tap_release_ms));
    memset(bnd->tap_hold_state, 0, sizeof(bnd->tap_hold_state));
    memset(bnd->tap_release_valid, 0, sizeof(bnd->tap_release_valid));
    memset(bnd->tap_hold_tapped, 0, sizeof(bnd->tap_hold_tapped));
    bnd->tap_hold_disable_next = false;
}

static void
push_intent(intent_rbuf *out, bool press, const struct binding *b)
{
    if (out == NULL || b == NULL)
        return;
    struct intent in = {.kind  = INTENT_KIND_NONE,
                        .down  = press,
                        .v     = {.keycode = 0}};
    switch (b->kind) {
        case BINDING_KEY:
            in.kind      = INTENT_KIND_KEY;
            in.v.keycode = b->v.keycode;
            break;
        case BINDING_MOD:
            in.kind   = INTENT_KIND_MOD;
            in.v.mods = b->v.mods;
            break;
        case BINDING_ACTION:
            in.kind         = INTENT_KIND_ACTION;
            in.v.action.fn  = b->v.action.fn;
            in.v.action.arg = b->v.action.arg;
#if BINDING_NAMES
            in.v.action.name = b->v.action.name;
#endif

            break;
        default:
            return; /* internal/none must not leave binder */
    }
    if (!intent_rbuf_push(out, &in))
        kbdx_error_record(KBDX_ERROR_INTENT_OVERFLOW);
}

static bool
binding_tap_hold(const struct binding *b, struct tap_hold *out)
{
    if (!b || b->kind != BINDING_TAP_HOLD || !b->v.tap_hold || !out)
        return false;
    storage_read(out, b->v.tap_hold, sizeof(*out));
    return true;
}

static void
apply_binding(struct binder *bnd, intent_rbuf *out, bool press,
              const struct binding *b)
{
    if (!b)
        return;
    if (b->kind == BINDING_INTERNAL) {
        b->v.action.fn(bnd, press, b->v.action.arg);
        return;
    }
    push_intent(out, press, b);
}

static bool
resolve_binding(struct binder *bnd, uint8_t pk, struct binding *out)
{
    if (!out)
        return false;
    const struct binding *src = keymap_lookup(binder_layer(bnd), pk);
    if (!src)
        return false;
    storage_read(out, src, sizeof(*out));
    return true;
}

static bool
tap_hold_elapsed(uint16_t now_ms, uint16_t press_ms, uint16_t timeout_ms)
{
    return (uint16_t)(now_ms - press_ms) >= timeout_ms;
}

static bool
tap_hold_repressed(uint16_t now_ms, uint16_t release_ms)
{
    return TAP_HOLD_REPRESS_MS > 0 &&
           (uint16_t)(now_ms - release_ms) <= TAP_HOLD_REPRESS_MS;
}

static enum tap_hold_interrupt_resolution
tap_hold_interrupt_resolution(uint8_t pending_color, uint8_t key_color)
{
    for (size_t i = 0; i < keymap_tap_hold_interrupt_count; ++i) {
        struct tap_hold_interrupt rule;
        storage_read(&rule, &keymap_tap_hold_interrupts[i], sizeof(rule));
        if ((pending_color & rule.pending_mask) == rule.pending_value &&
            (key_color & rule.key_mask) == rule.key_value)
            return (enum tap_hold_interrupt_resolution)rule.resolution;
    }
    /* The uncoloured TAP-HOLD form retains its historical white-key behavior. */
    return pending_color == TAP_HOLD_COLOR_WHITE ? TAP_HOLD_INTERRUPT_TAP
                                                  : TAP_HOLD_INTERRUPT_NONE;
}

static void
activate_tap_hold(struct binder *bnd, intent_rbuf *out, uint8_t pk)
{
    struct tap_hold th;
    if (pk >= KEYMAP_SIZE || bnd->tap_hold_state[pk] != TAP_HOLD_PENDING)
        return;
    if (!binding_tap_hold(&bnd->active[pk], &th))
        return;
    apply_binding(bnd, out, true, &th.hold);
    bnd->tap_hold_state[pk] = TAP_HOLD_HELD;
}

static void
activate_expired_tap_holds(struct binder *bnd, intent_rbuf *out)
{
    uint16_t now_ms = millis();
    for (uint8_t i = 0; i < KEYMAP_SIZE; ++i) {
        struct tap_hold th;
        if (bnd->tap_hold_state[i] != TAP_HOLD_PENDING)
            continue;
        if (!binding_tap_hold(&bnd->active[i], &th))
            continue;
        if (tap_hold_elapsed(now_ms, bnd->press_ms[i], th.timeout_ms))
            activate_tap_hold(bnd, out, i);
    }
}

static void
tap_tap_hold(struct binder *bnd, intent_rbuf *out, uint8_t pk)
{
    struct tap_hold th;
    if (pk >= KEYMAP_SIZE || bnd->tap_hold_state[pk] != TAP_HOLD_PENDING)
        return;
    if (!binding_tap_hold(&bnd->active[pk], &th))
        return;
    apply_binding(bnd, out, true, &th.tap);
    apply_binding(bnd, out, false, &th.tap);
    bnd->active[pk].kind     = BINDING_NONE;
    bnd->tap_hold_state[pk]  = TAP_HOLD_NONE;
    bnd->press_ms[pk]        = 0;
    key_flag_set(bnd->tap_hold_tapped, pk, true);
}

static void
record_tap_release(struct binder *bnd, uint8_t pk)
{
    if (pk >= KEYMAP_SIZE)
        return;
    bnd->tap_release_ms[pk]    = millis();
    key_flag_set(bnd->tap_release_valid, pk, true);
    key_flag_set(bnd->tap_hold_tapped, pk, false);
}

static bool
active_binding_color(struct binder *bnd, uint8_t pk, uint8_t *color)
{
    struct tap_hold th;
    if (pk >= KEYMAP_SIZE || bnd->active[pk].kind == BINDING_NONE)
        return false;
    if (color)
        *color = keymap_key_color(pk);
    if (bnd->active[pk].kind == BINDING_TAP_HOLD &&
        bnd->tap_hold_state[pk] != TAP_HOLD_TAPPING &&
        binding_tap_hold(&bnd->active[pk], &th)) {
        if (color)
            *color = th.color;
    }
    return true;
}

static bool
active_colors(struct binder *bnd, uint8_t *color, uint8_t *count,
              bool *has_white)
{
    bool same = true;

    if (count)
        *count = 0;
    if (has_white)
        *has_white = false;
    for (uint8_t i = 0; i < KEYMAP_SIZE; ++i) {
        uint8_t c;
        if (!active_binding_color(bnd, i, &c))
            continue;
        if (has_white && c == TAP_HOLD_COLOR_WHITE)
            *has_white = true;
        if (count && *count == 0) {
            if (color)
                *color = c;
        } else if (color && c != *color) {
            same = false;
        }
        if (count)
            (*count)++;
    }
    return same;
}

static bool
active_tap_holds_elapsed(struct binder *bnd, uint16_t now_ms,
                         uint16_t timeout_ms)
{
    for (uint8_t i = 0; i < KEYMAP_SIZE; ++i) {
        if (bnd->tap_hold_state[i] != TAP_HOLD_PENDING)
            continue;
        if (!tap_hold_elapsed(now_ms, bnd->press_ms[i], timeout_ms))
            return false;
    }
    return true;
}

static void
tap_pending_tap_holds(struct binder *bnd, intent_rbuf *out, uint8_t except)
{
    for (uint8_t i = 0; i < KEYMAP_SIZE; ++i) {
        if (i == except)
            continue;
        tap_tap_hold(bnd, out, i);
    }
}

static void
activate_pending_tap_holds(struct binder *bnd, intent_rbuf *out)
{
    for (;;) {
        bool found = false;
        uint8_t best = 0;
        uint16_t best_ms = 0;

        for (uint8_t i = 0; i < KEYMAP_SIZE; ++i) {
            if (bnd->tap_hold_state[i] != TAP_HOLD_PENDING)
                continue;
            if (!found ||
                (uint16_t)(bnd->press_ms[i] - best_ms) >= 0x8000u) {
                found = true;
                best = i;
                best_ms = bnd->press_ms[i];
            }
        }
        if (!found)
            return;
        activate_tap_hold(bnd, out, best);
    }
}

static void
resolve_pending_tap_holds_on_press(struct binder *bnd, intent_rbuf *out,
                                   uint8_t pressed_pk)
{
    struct tap_hold pressed_th;
    uint8_t pressed_color;

    if (pressed_pk >= KEYMAP_SIZE ||
        bnd->active[pressed_pk].kind == BINDING_NONE)
        return;
    /* The current layout rule table describes ordinary-key interruption.
     * TAP-HOLD-to-TAP-HOLD behavior is resolved by composition/release rules. */
    if (binding_tap_hold(&bnd->active[pressed_pk], &pressed_th))
        return;
    pressed_color = keymap_key_color(pressed_pk);
    for (uint8_t i = 0; i < KEYMAP_SIZE; ++i) {
        struct tap_hold pending_th;
        enum tap_hold_interrupt_resolution resolution;
        if (i == pressed_pk || bnd->tap_hold_state[i] != TAP_HOLD_PENDING ||
            !binding_tap_hold(&bnd->active[i], &pending_th))
            continue;
        resolution = tap_hold_interrupt_resolution(pending_th.color,
                                                   pressed_color);
        if (resolution == TAP_HOLD_INTERRUPT_TAP)
            tap_tap_hold(bnd, out, i);
        else if (resolution == TAP_HOLD_INTERRUPT_HOLD) {
            uint16_t grace = pending_th.hold.kind == BINDING_MOD
                                 ? TAP_HOLD_OPPOSITE_HAND_GRACE_MS
                                 : TAP_HOLD_INTERRUPT_GRACE_MS;
            if (tap_hold_elapsed(millis(), bnd->press_ms[i], grace))
                activate_tap_hold(bnd, out, i);
            else if (pending_th.hold.kind == BINDING_MOD)
                tap_tap_hold(bnd, out, i);
        }
    }
}

static void
resolve_pending_tap_holds(struct binder *bnd, intent_rbuf *out)
{
    uint8_t color = TAP_HOLD_COLOR_WHITE;
    uint8_t down_count = 0;
    uint16_t now_ms = millis();
    bool has_white = false;

    bool same_color = active_colors(bnd, &color, &down_count, &has_white);

    if (down_count <= 1)
        return;
    if (has_white) {
        tap_pending_tap_holds(bnd, out, KEYMAP_SIZE);
        return;
    }
    if (!same_color)
        return;
    if (active_tap_holds_elapsed(bnd, now_ms, TAP_HOLD_COMPOSE_GRACE_MS))
        activate_pending_tap_holds(bnd, out);
}

static void
process_edge(struct binder *bnd, edge edge_event, intent_rbuf *out)
{
    bool press    = edge_press(edge_event);
    uint8_t pk    = edge_pk(edge_event);
    bool internal = false;
    if (pk >= KEYMAP_SIZE)
        return;
    struct binding b = bnd->active[pk];

    if (press && b.kind != BINDING_NONE)
        return;
    if (!press && b.kind == BINDING_NONE) {
        if (key_flag_get(bnd->tap_hold_tapped, pk))
            record_tap_release(bnd, pk);
        return;
    }

    if (press) {
        if (!resolve_binding(bnd, pk, &b))
            b = (struct binding){0};
#if BINDING_NAMES
        binder_log_transition("[ LATCH] %u:%u -> %s", pk_col(pk), pk_row(pk),
                              b.name);
#else
        binder_log_transition("[ LATCH] %u:%u", pk_col(pk), pk_row(pk));
#endif

        bnd->active[pk] = b;
        if (b.kind == BINDING_TAP_HOLD) {
            struct tap_hold th;
            internal                = true;
            if (bnd->tap_hold_disable_next && binding_tap_hold(&b, &th)) {
                /* This decision is deliberately per physical press.  A key
                 * already pending before the one-shot mode was armed keeps
                 * its original TAP-HOLD decision. */
                bnd->tap_hold_disable_next = false;
                bnd->active[pk] = th.tap;
                b = th.tap;
                internal = false;
                resolve_pending_tap_holds_on_press(bnd, out, pk);
                resolve_pending_tap_holds(bnd, out);
            } else
            if (binding_tap_hold(&b, &th) &&
                key_flag_get(bnd->tap_release_valid, pk) &&
                tap_hold_repressed(millis(), bnd->tap_release_ms[pk])) {
                bnd->tap_hold_state[pk] = TAP_HOLD_TAPPING;
                key_flag_set(bnd->tap_release_valid, pk, false);
                apply_binding(bnd, out, true, &th.tap);
            } else {
                bnd->press_ms[pk]       = millis();
                bnd->tap_hold_state[pk] = TAP_HOLD_PENDING;
                key_flag_set(bnd->tap_release_valid, pk, false);
                resolve_pending_tap_holds_on_press(bnd, out, pk);
                resolve_pending_tap_holds(bnd, out);
            }
        } else if (b.kind == BINDING_INTERNAL) {
            resolve_pending_tap_holds(bnd, out);
            apply_binding(bnd, out, press, &b);
            internal = true;
        } else {
            resolve_pending_tap_holds_on_press(bnd, out, pk);
            resolve_pending_tap_holds(bnd, out);
        }
    } else {
        binder_log_transition("[RELEASE] %u:%u", pk_col(pk), pk_row(pk));
        if (b.kind == BINDING_TAP_HOLD) {
            struct tap_hold th;
            if (binding_tap_hold(&b, &th)) {
                if (bnd->tap_hold_state[pk] == TAP_HOLD_PENDING) {
                    apply_binding(bnd, out, true, &th.tap);
                    apply_binding(bnd, out, false, &th.tap);
                    record_tap_release(bnd, pk);
                } else if (bnd->tap_hold_state[pk] == TAP_HOLD_HELD) {
                    apply_binding(bnd, out, false, &th.hold);
                    key_flag_set(bnd->tap_release_valid, pk, false);
                } else if (bnd->tap_hold_state[pk] == TAP_HOLD_TAPPING) {
                    apply_binding(bnd, out, false, &th.tap);
                    record_tap_release(bnd, pk);
                }
            }
            bnd->tap_hold_state[pk] = TAP_HOLD_NONE;
            bnd->press_ms[pk]       = 0;
            internal                = true;
        } else if (b.kind == BINDING_INTERNAL) {
            apply_binding(bnd, out, press, &b);
            internal = true;
        }
        bnd->active[pk].kind = BINDING_NONE;
    }

    if (out && !internal)
        push_intent(out, press, &b);
}

static uint8_t
drain_edges(edge_rbuf *edges, edge *batch, uint8_t batch_len)
{
    uint8_t n = 0;
    while (n < batch_len && !edge_rbuf_empty(edges)) {
        if (!edge_rbuf_pop(edges, &batch[n]))
            break;
        n++;
    }
    return n;
}

/* Resolve all physical releases before evaluating the frame's presses.  A
 * release and an opposite-hand press in the same scan is a roll: the release
 * owns its TAP/HOLD decision rather than matrix order. */
static void
resolve_frame_releases(struct binder *bnd, intent_rbuf *out,
                       const edge *batch, uint8_t n)
{
    for (uint8_t i = 0; i < n; ++i) {
        uint8_t pk = edge_pk(batch[i]);
        if (pk >= KEYMAP_SIZE || edge_press(batch[i]) ||
            bnd->active[pk].kind == BINDING_NONE)
            continue;
        process_edge(bnd, batch[i], out);
    }
}

/* A matrix scan is a chord observation, not a sequence of arbitrary key
 * lookups.  After resolving its releases, inspect every press in
 * this frame against TAP-HOLDs that were already pending.  A different-color
 * TAP-HOLD press, or an explicit HOLD interruption rule, commits the older
 * key first.  This lets a layer hold affect the binding selected for a new
 * key. */
static void
resolve_frame_tap_holds(struct binder *bnd, intent_rbuf *out,
                        const edge *batch, uint8_t n)
{
    bool presses[EDGE_RBUF_LEN] = {0};
    struct binding press_bindings[EDGE_RBUF_LEN];

    for (uint8_t i = 0; i < n; ++i) {
        uint8_t pk = edge_pk(batch[i]);
        if (pk >= KEYMAP_SIZE)
            continue;
        if (!edge_press(batch[i])) {
            continue;
        }
        presses[i] = resolve_binding(bnd, pk, &press_bindings[i]);
    }

    for (uint8_t pending_pk = 0; pending_pk < KEYMAP_SIZE; ++pending_pk) {
        struct tap_hold pending;

        if (bnd->tap_hold_state[pending_pk] != TAP_HOLD_PENDING ||
            !binding_tap_hold(&bnd->active[pending_pk], &pending))
            continue;

        for (uint8_t i = 0; i < n; ++i) {
            struct tap_hold pressed;
            uint8_t pressed_pk = edge_pk(batch[i]);
            bool promote = false;

            if (!presses[i] || pressed_pk == pending_pk)
                continue;
            if (binding_tap_hold(&press_bindings[i], &pressed)) {
                promote = pending.color != TAP_HOLD_COLOR_WHITE &&
                          pressed.color != TAP_HOLD_COLOR_WHITE &&
                          pending.color != pressed.color;
            } else {
                enum tap_hold_interrupt_resolution resolution =
                    tap_hold_interrupt_resolution(pending.color,
                                                  keymap_key_color(pressed_pk));
                promote = resolution == TAP_HOLD_INTERRUPT_HOLD &&
                          tap_hold_elapsed(millis(), bnd->press_ms[pending_pk],
                                           pending.hold.kind == BINDING_MOD
                                               ? TAP_HOLD_OPPOSITE_HAND_GRACE_MS
                                               : TAP_HOLD_INTERRUPT_GRACE_MS);
            }
            if (promote) {
                activate_tap_hold(bnd, out, pending_pk);
                break;
            }
        }
    }
}

static void
process_edge_batch(struct binder *bnd, edge *batch, uint8_t n, intent_rbuf *out)
{
    bool done[KEYMAP_SIZE] = {0};

    for (uint8_t i = 0; i < n; ++i) {
        uint8_t pk = edge_pk(batch[i]);
        if (pk >= KEYMAP_SIZE || done[pk])
            continue;
        done[pk] = true;
        for (uint8_t j = i; j < n; ++j) {
            if (edge_pk(batch[j]) == pk)
                process_edge(bnd, batch[j], out);
        }
    }
}

void
binder_update(struct binder *bnd, edge_rbuf *edges, intent_rbuf *out)
{
    edge batch[EDGE_RBUF_LEN];

    if (out)
        intent_rbuf_clear(out);

    activate_expired_tap_holds(bnd, out);
    resolve_pending_tap_holds(bnd, out);

    while (!edge_rbuf_empty(edges)) {
        uint8_t n = drain_edges(edges, batch, (uint8_t)EDGE_RBUF_LEN);
        resolve_frame_releases(bnd, out, batch, n);
        resolve_frame_tap_holds(bnd, out, batch, n);
        process_edge_batch(bnd, batch, n, out);
    }
}

// -----------------------------------------------------------------------------
// layer change logic
// -----------------------------------------------------------------------------

uint8_t
binder_layer(const struct binder *bnd)
{
    return bnd ? bnd->layer : 0;
}

uint8_t
binder_laymask(const struct binder *bnd)
{
    return bnd ? bnd->laymask : BASE_LAYER_MASK;
}

void
binder_set_laymask(struct binder *bnd, uint8_t laymask)
{
    if (!bnd)
        return;
    size_t max_layers = keymap_layer_count();
    uint8_t allowed =
        (max_layers >= 8) ? 0xFFu : (uint8_t)((1u << max_layers) - 1u);
    bnd->laymask = laymask & allowed;
    if ((bnd->laymask & BASE_LAYER_MASK) == 0) {
        bnd->laymask |= BASE_LAYER_MASK;
    }
    for (int l = (int)max_layers - 1; l >= 0; --l) {
        if (bnd->laymask & (1u << l)) {
            binder_log_transition("[ LAYER] %u -> %u", bnd->layer,
                                  (uint8_t)l);
            bnd->layer = (uint8_t)l;
            return;
        }
    }
    binder_log_transition("[LAYER] %u -> %u", bnd->layer, 0);
    bnd->layer = 0;
}
void
layer_momentary(struct binder *bnd, bool press, action_arg arg)
{
    uint8_t layer = arg.u8[0];
    uint8_t bit   = (layer < MAX_LAYERS) ? (uint8_t)(1u << layer) : 0;
    if (press) {
        binder_set_laymask(bnd, bnd->laymask | bit);
    } else {
        binder_set_laymask(bnd, bnd->laymask & ~bit);
    }
}

void
tap_hold_disable(struct binder *bnd, bool press, action_arg arg)
{
    (void)arg;
    /* The tap binding invokes us on down and up.  Arming on down makes it a
     * one-shot command, rather than a physical-key hold state. */
    if (bnd && press)
        bnd->tap_hold_disable_next = true;
}

void
layer_toggle(struct binder *bnd, bool press, action_arg arg)
{
    uint8_t layer = arg.u8[0];
    uint8_t bit   = (layer < MAX_LAYERS) ? (uint8_t)(1u << layer) : 0;
    if (press) {
        binder_set_laymask(bnd, bnd->laymask ^ bit);
    }
}
