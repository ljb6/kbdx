#include "binder.h"
#include "intent.h"
#include "kevent.h"
#include "keymap.h"
#include "log.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static kevent
kev(uint8_t col, uint8_t row, bool press)
{
    return make_kevent(col, row, press);
}

static void
push_kevent(kevent_rbuf *rb, kevent kv)
{
    assert(kevent_rbuf_push(rb, &kv));
}

static struct intent
pop_intent(intent_rbuf *out, bool *press)
{
    struct intent in;
    bool ok = intent_rbuf_pop(out, &in);
    assert(ok);
    if (press)
        *press = in.press;
    return in;
}

void
test_press_release(void)
{
    bool press;
    struct intent intent;
    struct binder *bnd = binder_make();
    kevent_rbuf *in    = kevent_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    // ensure the test keymap is as expected
    assert(keymap_lookup(0, 0)->kind == BINDING_KEY);
    assert(keymap_lookup(0, 0)->v.keycode == KEY_A);

    // simple press/release produces key events
    push_kevent(in, kev(0, 0, true));
    binder_update(bnd, in, out);
    assert(kevent_rbuf_empty(in));
    assert(!intent_rbuf_empty(out));

    intent = pop_intent(out, &press);
    assert(press);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_A);
    assert(!intent_rbuf_pop(out, NULL));
    assert(intent_rbuf_empty(out));

    // now release key
    push_kevent(in, kev(0, 0, false));
    binder_update(bnd, in, out);
    assert(kevent_rbuf_empty(in));
    assert(!intent_rbuf_empty(out));

    intent = pop_intent(out, &press);
    assert(!press);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_A);
    assert(!intent_rbuf_pop(out, NULL));
    assert(intent_rbuf_empty(out));

    // cleanup
    binder_reset(bnd);
    kevent_rbuf_clear(in);
    intent_rbuf_clear(out);
}

void
test_layer_toggle(void)
{
    // layer toggle action applied before resolving buffered presses
    bool press;
    struct intent intent;
    struct binder *bnd = binder_make();
    kevent_rbuf *in    = kevent_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    // Press layer1 action (col1,row0) and press key col2,row0 (B/F3) //
    push_kevent(in, kev(1, 0, true)); /* action layer1 */
    push_kevent(in, kev(2, 0, true)); /* key should resolve on new layer (1) */
    binder_update(bnd, in, out);

    intent = pop_intent(out, &press);
    assert(press);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(!intent_rbuf_pop(out, NULL));
    // layer should already be toggled
    assert(binder_layer(bnd) == 1);

    // Release then press should use layer1 mapping
    kevent_rbuf_clear(in);
    intent_rbuf_clear(out);
    push_kevent(in, kev(2, 0, false)); /* release previous key */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &press);
    assert(!press);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(!intent_rbuf_pop(out, NULL));

    kevent_rbuf_clear(in);
    intent_rbuf_clear(out);
    push_kevent(in, kev(2, 0, true)); /* now should map to F3 */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &press);
    assert(press);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(!intent_rbuf_pop(out, NULL));

    // cleanup
    kevent_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);
}

void
test_layer_momentary(void)
{
    bool press;
    struct intent intent;
    struct binder *bnd = binder_make();
    kevent_rbuf *in    = kevent_rbuf_make(32);
    intent_rbuf *out   = intent_rbuf_make(64);

    assert(bnd);
    assert(in);
    assert(out);

    // Momentary layer: press adds layer, release removes it
    binder_reset(bnd);
    kevent_rbuf_clear(in);
    intent_rbuf_clear(out);
    push_kevent(in, kev(1, 1, true)); /* ACTION_LAYER1_MO */
    push_kevent(in, kev(2, 0, true)); /* should resolve on layer1 -> F3 */
    binder_update(bnd, in, out);
    intent = pop_intent(out, &press);
    assert(press);
    assert(intent.kind == INTENT_KIND_KEY && intent.v.keycode == KEY_F3);
    assert(binder_layer(bnd) == 1);
    intent_rbuf_clear(out);
    push_kevent(in, kev(1, 1, false)); /* release momentary -> back to layer0 */
    binder_update(bnd, in, out);
    assert(binder_layer(bnd) == 0);
    assert(!intent_rbuf_pop(out, NULL));

    // cleanup
    kevent_rbuf_free(in);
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
