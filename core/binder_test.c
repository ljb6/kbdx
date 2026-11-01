#include "binder.h"
#include "intent.h"
#include "edge.h"
#include "keymap.h"
#include "log.h"
#include "now.h"
#include "error.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static edge
edgev(uint8_t col, uint8_t row, bool press)
{
    return make_edge(col, row, press);
}

static void
push_edge(edge_rbuf *rb, edge edge_event)
{
    assert(edge_rbuf_push(rb, &edge_event));
}

extern void test_action(struct binder *bnd, bool press, action_arg arg);

static struct intent
pop_intent(intent_rbuf *out, bool *down)
{
    struct intent in;
    bool ok = intent_rbuf_pop(out, &in);
    assert(ok);
    if (down)
        *down = in.down;
    return in;
}

void
test_press_release(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    // ensure the test keymap is as expected
    assert(keymap_lookup(0, 0)->kind == BINDING_KEY);
    assert(keymap_lookup(0, 0)->v.keycode == KEY_A);

    // simple press/release produces key intents
    push_edge(in, edgev(0, 0, true));
    binder_update(bnd, in, out);
    assert(edge_rbuf_empty(in));
    assert(!intent_rbuf_empty(out));

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_A);
    assert(!intent_rbuf_pop(out, NULL));
    assert(intent_rbuf_empty(out));

    // now release key
    push_edge(in, edgev(0, 0, false));
    binder_update(bnd, in, out);
    assert(edge_rbuf_empty(in));
    assert(!intent_rbuf_empty(out));

    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_A);
    assert(!intent_rbuf_pop(out, NULL));
    assert(intent_rbuf_empty(out));

    // cleanup
    binder_reset(bnd);
    edge_rbuf_clear(in);
    intent_rbuf_clear(out);
}

void
test_layer_toggle(void)
{
    // layer toggle action applied before resolving buffered presses
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    // Press layer1 action (col1,row0) and press key col2,row0 (B/F3) //
    push_edge(in, edgev(1, 0, true)); /* action layer1 */
    push_edge(in, edgev(2, 0, true)); /* key should resolve on new layer (1) */
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(!intent_rbuf_pop(out, NULL));
    // layer should already be toggled
    assert(binder_layer(bnd) == 1);

    // Release then press should use layer1 mapping
    edge_rbuf_clear(in);
    intent_rbuf_clear(out);
    push_edge(in, edgev(2, 0, false)); /* release previous key */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(!intent_rbuf_pop(out, NULL));

    edge_rbuf_clear(in);
    intent_rbuf_clear(out);
    push_edge(in, edgev(2, 0, true)); /* now should map to F3 */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(!intent_rbuf_pop(out, NULL));

    // cleanup
    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_layer_momentary(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    // Momentary layer: press adds layer, release removes it
    binder_reset(bnd);
    edge_rbuf_clear(in);
    intent_rbuf_clear(out);
    push_edge(in, edgev(1, 1, true)); /* ACTION_LAYER1_MO */
    push_edge(in, edgev(2, 0, true)); /* should resolve on layer1 -> F3 */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(binder_layer(bnd) == 1);
    intent_rbuf_clear(out);
    push_edge(in, edgev(1, 1, false)); /* release momentary -> back to layer0 */
    binder_update(bnd, in, out);
    assert(binder_layer(bnd) == 0);
    assert(!intent_rbuf_pop(out, NULL));

    // cleanup
    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_tap(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(10);
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(50);
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_timeout(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(100);
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(300);
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_quick_repress_holds_tap_binding(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* tap-hold D/Ctrl */
    binder_update(bnd, in, out);

    test_set_millis(510);
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));

    test_set_millis(600); /* Re-press within TAP_HOLD_REPRESS_MS. */
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));

    test_set_millis(900); /* The held tap must not become Ctrl. */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_repress_after_window_uses_hold(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    test_set_millis(510);
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent_rbuf_clear(out);

    test_set_millis(700); /* Re-press after TAP_HOLD_REPRESS_MS. */
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(900);
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_disable_latches_next_press_as_tap(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in = edge_rbuf_make(32);
    intent_rbuf *out = intent_rbuf_make(32);

    assert(bnd && in && out);
    test_set_millis(10);
    push_edge(in, edgev(9, 0, true)); /* tap: arm one-shot disable */
    binder_update(bnd, in, out);
    test_set_millis(20);
    push_edge(in, edgev(9, 0, false));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    /* D/Ctrl was pressed after the mode was armed, so it is a held D. */
    test_set_millis(30);
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down && intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    test_set_millis(500);
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down && intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));
    edge_rbuf_free(in); intent_rbuf_free(out); binder_free(bnd);
}

void
test_tap_hold_opposite_hand_key_interrupt_holds(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(600);
    push_edge(in, edgev(2, 0, true));
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(2, 0, false));
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_opposite_hand_key_interrupt_taps_during_grace(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in = edge_rbuf_make(32);
    intent_rbuf *out = intent_rbuf_make(64);

    assert(bnd && in && out);
    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* D / Ctrl */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(599); /* Just inside the 100 ms opposite-hand grace. */
    push_edge(in, edgev(2, 0, true)); /* B, opposite-hand ordinary key */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down && intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down && intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(down && intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_colored_key_taps_before_later_white_key(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* tap-hold D/Ctrl, color 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(510);
    push_edge(in, edgev(0, 1, true)); /* white Shift at a later key index */
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_SHIFT);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(0, 1, false));
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_SHIFT);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_same_color_composes_as_hold_after_grace(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* tap-hold D/Ctrl color 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(510);
    push_edge(in, edgev(6, 0, true)); /* tap-hold F/action color 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(630);
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 23);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(6, 0, false));
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 23);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_same_color_release_before_grace_taps(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* tap-hold D/Ctrl color 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(510);
    push_edge(in, edgev(6, 0, true)); /* tap-hold F/action color 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(520);
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));

    test_set_millis(530);
    push_edge(in, edgev(6, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_different_color_press_promotes_earlier(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* tap-hold D/Ctrl color 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(510);
    push_edge(in, edgev(5, 0, true)); /* tap-hold action/E color 2 */
    binder_update(bnd, in, out);

    /* The frame prepass promotes the older key before latching the new one. */
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    test_set_millis(520);
    push_edge(in, edgev(5, 0, false));
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 17);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 17);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_different_color_press_promotes_before_older_release(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* tap-hold D/Ctrl color 1 */
    binder_update(bnd, in, out);

    test_set_millis(510);
    push_edge(in, edgev(5, 0, true)); /* tap-hold action/E color 2 */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    /* The older key is already held, so its release drops the modifier. */
    test_set_millis(520);
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_MOD && intent.v.mods == MOD_CTRL);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(5, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 17);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 17);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_layer_tap_holds_before_new_binding_lookup(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in = edge_rbuf_make(32);
    intent_rbuf *out = intent_rbuf_make(64);

    assert(bnd && in && out);

    test_set_millis(500);
    push_edge(in, edgev(7, 0, true)); /* tap-hold G / momentary layer 1 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(510);
    push_edge(in, edgev(4, 0, true)); /* layer 1 maps this position to F5 */
    binder_update(bnd, in, out);
    assert(binder_layer(bnd) == 1);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F5);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(4, 0, false));
    push_edge(in, edgev(7, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F5);
    assert(binder_layer(bnd) == 0);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_release_wins_over_same_frame_interrupt(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in = edge_rbuf_make(32);
    intent_rbuf *out = intent_rbuf_make(64);

    assert(bnd && in && out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true)); /* D / Ctrl, color 2 */
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(510);
    /* B's press occurs first in the matrix frame and would otherwise hold D. */
    push_edge(in, edgev(2, 0, true));
    push_edge(in, edgev(4, 0, false));
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(2, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_edge_batch_groups_events_by_first_key(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true));  /* tap-hold D/Ctrl */
    push_edge(in, edgev(2, 0, true));  /* B */
    push_edge(in, edgev(4, 0, false)); /* tap-hold D/Ctrl */
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(2, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_edge_batch_keeps_first_key_order_stable(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(2, 0, true));  /* B */
    push_edge(in, edgev(4, 0, true));  /* tap-hold D/Ctrl */
    push_edge(in, edgev(4, 0, false)); /* tap-hold D/Ctrl */
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(2, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_B);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_edge_batch_same_color_roll_taps_by_first_key(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(4, 0, true));  /* tap-hold D/Ctrl color 1 */
    push_edge(in, edgev(6, 0, true));  /* tap-hold F/action color 1 */
    push_edge(in, edgev(4, 0, false)); /* tap-hold D/Ctrl color 1 */
    push_edge(in, edgev(6, 0, false)); /* tap-hold F/action color 1 */
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_D);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_layer_tap_interrupted_taps_before_next_key(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(500);
    push_edge(in, edgev(7, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));
    assert(binder_layer(bnd) == 0);

    test_set_millis(510);
    push_edge(in, edgev(0, 0, true));
    binder_update(bnd, in, out);

    assert(binder_layer(bnd) == 0);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_G);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_G);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_A);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(0, 0, false));
    push_edge(in, edgev(7, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_A);
    assert(intent_rbuf_empty(out));
    assert(binder_layer(bnd) == 0);

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_tap_action(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(10);
    push_edge(in, edgev(5, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(50);
    push_edge(in, edgev(5, 0, false));
    binder_update(bnd, in, out);

    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 17);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 17);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_tap_hold_hold_action(void)
{
    bool down;
    struct intent intent;
    struct binder *bnd = binder_make();
    edge_rbuf *in    = edge_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    test_set_millis(100);
    push_edge(in, edgev(6, 0, true));
    binder_update(bnd, in, out);
    assert(intent_rbuf_empty(out));

    test_set_millis(300);
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 23);
    assert(intent_rbuf_empty(out));

    push_edge(in, edgev(6, 0, false));
    binder_update(bnd, in, out);
    intent = pop_intent(out, &down);
    assert(!down);
    assert(intent.kind == INTENT_KIND_ACTION);
    assert(intent.v.action.fn == test_action);
    assert(intent.v.action.arg.u16 == 23);
    assert(intent_rbuf_empty(out));

    edge_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

#define TEST(F)                                                                \
    do {                                                                       \
        log_debug("== Running %s ...", #F);                                    \
        test_##F();                                                            \
    } while (0)

static void
test_intent_overflow_is_recorded(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf *out = intent_rbuf_make(2);
    assert(out);
    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    kbdx_error_reset();

    test_set_millis(10);
    push_edge(&edges, edgev(4, 0, true));
    binder_update(&bnd, &edges, out);
    assert(intent_rbuf_empty(out));
    test_set_millis(20);
    push_edge(&edges, edgev(4, 0, false));
    binder_update(&bnd, &edges, out);
    assert(kbdx_error_count(KBDX_ERROR_INTENT_OVERFLOW) == 1);
    assert(kbdx_error_is_fatal(KBDX_ERROR_INTENT_OVERFLOW));
    assert(edge_rbuf_empty(&edges));
    intent_rbuf_free(out);
}

int
main(void)
{
    TEST(press_release);
    TEST(layer_toggle);
    TEST(layer_momentary);
    TEST(tap_hold_tap);
    TEST(tap_hold_timeout);
    TEST(tap_hold_quick_repress_holds_tap_binding);
    TEST(tap_hold_repress_after_window_uses_hold);
    TEST(tap_hold_disable_latches_next_press_as_tap);
    TEST(tap_hold_opposite_hand_key_interrupt_holds);
    TEST(tap_hold_opposite_hand_key_interrupt_taps_during_grace);
    TEST(tap_hold_colored_key_taps_before_later_white_key);
    TEST(tap_hold_same_color_composes_as_hold_after_grace);
    TEST(tap_hold_same_color_release_before_grace_taps);
    TEST(tap_hold_different_color_press_promotes_earlier);
    TEST(tap_hold_different_color_press_promotes_before_older_release);
    TEST(layer_tap_holds_before_new_binding_lookup);
    TEST(tap_hold_release_wins_over_same_frame_interrupt);
    TEST(edge_batch_groups_events_by_first_key);
    TEST(edge_batch_keeps_first_key_order_stable);
    TEST(edge_batch_same_color_roll_taps_by_first_key);
    TEST(layer_tap_interrupted_taps_before_next_key);
    TEST(tap_hold_tap_action);
    TEST(tap_hold_hold_action);
    TEST(intent_overflow_is_recorded);
    puts("OK");
    return 0;
}
