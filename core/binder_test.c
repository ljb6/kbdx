#include "binder.h"
#include "intent.h"
#include "kevent.h"
#include "keymap.h"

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

int
main(void)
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
    kevent_rbuf_free(in);
    intent_rbuf_free(out);
    binder_free(bnd);

    puts("OK");
    return 0;
}
