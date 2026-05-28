#include "binder.h"
#include "intent.h"
#include "edge.h"
#include "keymap.h"
#include "log.h"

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

#define TEST(F)                                                                \
    do {                                                                       \
        log_debug("== Running %s ...", #F);                                    \
        test_##F();                                                            \
    } while (0)

int
main(void)
{
    TEST(press_release);
    TEST(layer_toggle);
    TEST(layer_momentary);
    puts("OK");
    return 0;
}
