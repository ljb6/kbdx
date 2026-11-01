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
    push_edge(&edges, 1, 2, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(50);
    push_edge(&edges, 1, 2, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_home_row_four_taps_same_frame(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;
    const uint8_t keys[] = {KEY_A, KEY_S, KEY_D, KEY_F};

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(10);
    for (uint8_t col = 1; col <= 4; ++col)
        push_edge(&edges, col, 2, true);
    binder_update(&bnd, &edges, &intents);
    assert(edge_rbuf_empty(&edges));
    assert(intent_rbuf_empty(&intents));

    /* All four releases belong to one frame, before composition grace. */
    test_set_millis(50);
    for (uint8_t col = 1; col <= 4; ++col)
        push_edge(&edges, col, 2, false);
    binder_update(&bnd, &edges, &intents);
    assert(edge_rbuf_empty(&edges));

    for (uint8_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        expect_key(&intents, true, keys[i]);
        expect_key(&intents, false, keys[i]);
    }
    assert(intent_rbuf_empty(&intents));

    test_set_millis(300);
    binder_update(&bnd, &edges, &intents);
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
    push_edge(&edges, 1, 2, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(300);
    binder_update(&bnd, &edges, &intents);
    expect_mod(&intents, true, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 1, 2, false);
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
    push_edge(&edges, 1, 2, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 5, 1, true);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    expect_key(&intents, true, KEY_T);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 5, 1, false);
    push_edge(&edges, 1, 2, false);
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
    push_edge(&edges, 1, 2, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 1, 2, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 5, 1, true);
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
    push_edge(&edges, 1, 2, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 1, 2, false);
    push_edge(&edges, 5, 1, true);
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
    push_edge(&edges, 12, 2, true); /* ; / Super, right-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 9, 2, true); /* J / Shift, right-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(630);
    binder_update(&bnd, &edges, &intents);

    expect_mod(&intents, true, MOD_SUPER);
    expect_mod(&intents, true, MOD_SHIFT);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 9, 2, false);
    push_edge(&edges, 12, 2, false);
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
    push_edge(&edges, 1, 2, true); /* A / Super, left-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 2, 2, true); /* S / Alt, left-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 1, 2, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, true, KEY_A);
    expect_key(&intents, false, KEY_A);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(530);
    push_edge(&edges, 2, 2, false);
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
    push_edge(&edges, 1, 2, true);  /* A / Super, left-home color */
    push_edge(&edges, 2, 2, true);  /* S / Alt, left-home color */
    push_edge(&edges, 1, 2, false); /* A / Super, left-home color */
    push_edge(&edges, 2, 2, false); /* S / Alt, left-home color */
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
    push_edge(&edges, 1, 2, true); /* A / Super, left-home color */
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(510);
    push_edge(&edges, 9, 2, true); /* J / Shift, right-home color */
    binder_update(&bnd, &edges, &intents);

    expect_mod(&intents, true, MOD_SUPER);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(520);
    push_edge(&edges, 9, 2, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_J);
    expect_key(&intents, false, KEY_J);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 1, 2, false);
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
    push_edge(&edges, 3, 5, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(50);
    push_edge(&edges, 3, 5, false);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_BACKSPACE);
    expect_key(&intents, false, KEY_BACKSPACE);
    assert(intent_rbuf_empty(&intents));
}

static void
test_default_nav_thumb_opposite_hand_holds_without_output(void)
{
    struct binder bnd;
    edge_rbuf edges;
    intent_rbuf intents;

    binder_reset(&bnd);
    edge_rbuf_init(&edges);
    intent_rbuf_init(&intents);

    test_set_millis(500);
    push_edge(&edges, 3, 5, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));
    assert(binder_layer(&bnd) == 0);

    test_set_millis(510);
    push_edge(&edges, 8, 2, true);
    binder_update(&bnd, &edges, &intents);

    assert(binder_layer(&bnd) == 0);
    expect_key(&intents, true, KEY_H);
    assert(intent_rbuf_empty(&intents));

    push_edge(&edges, 8, 2, false);
    push_edge(&edges, 3, 5, false);
    binder_update(&bnd, &edges, &intents);
    expect_key(&intents, false, KEY_H);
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
    push_edge(&edges, 2, 5, true);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));

    test_set_millis(300);
    binder_update(&bnd, &edges, &intents);
    assert(intent_rbuf_empty(&intents));
    assert(binder_layer(&bnd) == 1);

    push_edge(&edges, 8, 2, true);
    push_edge(&edges, 9, 2, true);
    push_edge(&edges, 10, 2, true);
    push_edge(&edges, 11, 2, true);
    binder_update(&bnd, &edges, &intents);

    expect_key(&intents, true, KEY_LEFT);
    expect_key(&intents, true, KEY_DOWN);
    expect_key(&intents, true, KEY_UP);
    expect_key(&intents, true, KEY_RIGHT);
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
    test_default_home_row_four_taps_same_frame();
    test_default_home_row_hold_timeout();
    test_default_home_row_tap_precedes_next_key();
    test_default_home_row_release_before_next_key();
    test_default_home_row_release_and_next_key_same_update();
    test_default_home_row_same_color_composes_as_hold_after_grace();
    test_default_home_row_same_color_release_before_grace_taps();
    test_default_home_row_same_color_roll_same_update_taps();
    test_default_home_row_different_color_press_promotes_earlier();
    test_default_nav_thumb_tap();
    test_default_nav_thumb_opposite_hand_holds_without_output();
    test_default_nav_hjkl_arrows();
    puts("OK");
    return 0;
}
