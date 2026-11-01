#include "binder.h"
#include "edge.h"
#include "intent.h"
#include "keycodes.h"
#include "now.h"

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
push_edge(edge_rbuf *rb, uint8_t col, uint8_t row, bool press)
{
    edge e = edgev(col, row, press);
    assert(edge_rbuf_push(rb, &e));
}

static struct intent
pop_intent(intent_rbuf *out, bool *down)
{
    struct intent in;
    assert(intent_rbuf_pop(out, &in));
    if (down)
        *down = in.down;
    return in;
}

static void
expect_key(intent_rbuf *out, bool down, uint8_t keycode)
{
    bool actual_down;
    struct intent in = pop_intent(out, &actual_down);
    assert(actual_down == down);
    assert(in.kind == INTENT_KIND_KEY);
    assert(in.v.keycode == keycode);
}

static void
expect_mod(intent_rbuf *out, bool down, uint8_t mods)
{
    bool actual_down;
    struct intent in = pop_intent(out, &actual_down);
    assert(actual_down == down);
    assert(in.kind == INTENT_KIND_MOD);
    if (in.v.mods != mods)
        fprintf(stderr, "expected mod 0x%02x, got 0x%02x\n", mods, in.v.mods);
    assert(in.v.mods == mods);
}

static void
test_default_home_row_tap(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(10);
    push_edge(&edges, 0, 1, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(50);
    push_edge(&edges, 0, 1, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_hold_timeout(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(100);
    push_edge(&edges, 0, 1, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(300);
    binder_update(&bnd, &edges, &intents);
    expect_mod(&intents, true, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 0, 1, false);
    binder_update(&bnd, &edges, &intents);
    expect_mod(&intents, false, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_tap_precedes_next_key(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 0, 1, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 4, 0, true);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    expect_key(&intents, true, KEY_T);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 4, 0, false);
    push_edge(&edges, 0, 1, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, false, KEY_T);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_release_before_next_key(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 0, 1, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 0, 1, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 4, 0, true);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_T);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_release_and_next_key_same_update(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 0, 1, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 0, 1, false);
    push_edge(&edges, 4, 0, true);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    expect_key(&intents, true, KEY_T);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_same_color_composes_as_hold_after_grace(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 9, 1, true); /* ; / Super, right-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 6, 1, true); /* J / Shift, right-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(630);
    binder_update(&bnd, &edges, &intents);

    expect_mod(&intents, true, MOD_SUPER);
    expect_mod(&intents, true, MOD_SHIFT);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 6, 1, false);
    push_edge(&edges, 9, 1, false);
    binder_update(&bnd, &edges, &intents);
    expect_mod(&intents, false, MOD_SHIFT);
    expect_mod(&intents, false, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_same_color_release_before_grace_taps(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 0, 1, true); /* A / Super, left-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 1, 1, true); /* S / Alt, left-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 0, 1, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(530);
    push_edge(&edges, 1, 1, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, true, KEY_S);
    expect_key(&intents, false, KEY_S);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_same_color_roll_same_update_taps(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 0, 1, true);  /* A / Super, left-home color */
    push_edge(&edges, 1, 1, true);  /* S / Alt, left-home color */
    push_edge(&edges, 0, 1, false); /* A / Super, left-home color */
    push_edge(&edges, 1, 1, false); /* S / Alt, left-home color */
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    expect_key(&intents, true, KEY_S);
    expect_key(&intents, false, KEY_S);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_different_color_press_promotes_earlier(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 0, 1, true); /* A / Super, left-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 6, 1, true); /* J / Shift, right-home color */
    binder_update(&bnd, &edges, &intents);

    expect_mod(&intents, true, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 6, 1, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_J);
    expect_key(&intents, false, KEY_J);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 0, 1, false);
    binder_update(&bnd, &edges, &intents);
    expect_mod(&intents, false, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_nav_thumb_tap(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(10);
    push_edge(&edges, 4, 3, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(50);
    push_edge(&edges, 4, 3, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_ESCAPE);
    expect_key(&intents, false, KEY_ESCAPE);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_nav_thumb_selects_h_before_lookup(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 4, 3, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));
    assert(binder_layer(&bnd) == 0);

    test_set_millis(510);
    push_edge(&edges, 5, 1, true);
    binder_update(&bnd, &edges, &intents);

    assert(binder_layer(&bnd) == 3);
    expect_key(&intents, true, KEY_LEFT);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 5, 1, false);
    push_edge(&edges, 4, 3, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, false, KEY_LEFT);
    assert(intent_rbuf_empty(&intents));
    assert(binder_layer(&bnd) == 0);
}

static void
test_default_nav_hjkl_arrows(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(100);
    push_edge(&edges, 4, 3, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(300);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));
    assert(binder_layer(&bnd) == 3);

    push_edge(&edges, 5, 1, true);
    push_edge(&edges, 6, 1, true);
    push_edge(&edges, 7, 1, true);
    push_edge(&edges, 8, 1, true);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_LEFT);
    expect_key(&intents, true, KEY_DOWN);
    expect_key(&intents, true, KEY_UP);
    expect_key(&intents, true, KEY_RIGHT);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_symbol_thumb_selects_d_before_lookup(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 6, 3, true); /* Space: hold sym-left */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));
    assert(binder_layer(&bnd) == 0);

    test_set_millis(510);
    push_edge(&edges, 2, 1, true); /* D: \\ on sym-left */
    binder_update(&bnd, &edges, &intents);
    assert(binder_layer(&bnd) == 1);
    expect_key(&intents, true, KEY_BACKSLASH);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 2, 1, false);
    push_edge(&edges, 6, 3, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, false, KEY_BACKSLASH);
    assert(binder_layer(&bnd) == 0);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_symbol_thumb_selects_q_before_lookup(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 6, 3, true); /* Space: hold sym-left */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 0, 0, true); /* Q: 1 on sym-left */
    binder_update(&bnd, &edges, &intents);
    assert(binder_layer(&bnd) == 1);
    expect_key(&intents, true, KEY_1);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 0, 0, false);
    push_edge(&edges, 6, 3, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, false, KEY_1);
    assert(binder_layer(&bnd) == 0);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_backspace_thumb_selects_y_before_lookup(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 3, 3, true); /* Backspace: hold sym-right */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 5, 0, true); /* Y: 6 on sym-right */
    binder_update(&bnd, &edges, &intents);
    assert(binder_layer(&bnd) == 2);
    expect_key(&intents, true, KEY_6);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 5, 0, false);
    push_edge(&edges, 3, 3, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, false, KEY_6);
    assert(binder_layer(&bnd) == 0);
    assert(intent_rbuf_empty(&intents));
}

void action_mouse_button(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_mouse_scroll(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_mouse_reset(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_mouse_move(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_print_config(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_input_source_next(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_input_source_prev(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_mac_unicode_hex(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

void action_bootloader(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

int
main(void)
{
    test_default_home_row_tap();
    test_default_home_row_hold_timeout();
    test_default_home_row_tap_precedes_next_key();
    test_default_home_row_release_before_next_key();
    test_default_home_row_release_and_next_key_same_update();
    test_default_home_row_same_color_composes_as_hold_after_grace();
    test_default_home_row_same_color_release_before_grace_taps();
    test_default_home_row_same_color_roll_same_update_taps();
    test_default_home_row_different_color_press_promotes_earlier();
    test_default_nav_thumb_tap();
    test_default_nav_thumb_selects_h_before_lookup();
    test_default_nav_hjkl_arrows();
    test_default_symbol_thumb_selects_d_before_lookup();
    test_default_symbol_thumb_selects_q_before_lookup();
    test_default_backspace_thumb_selects_y_before_lookup();
    puts("OK");
    return 0;
}
