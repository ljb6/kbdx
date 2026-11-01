#include "keymap.h"
#include "pk.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

void
layer_toggle(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}
void
layer_momentary(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}
void
tap_hold_disable(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}
extern void test_action(struct binder *bnd, bool press, action_arg arg);

#define assert_binding(b, e)                                                   \
    do {                                                                       \
        assert(b->kind == e.kind);                                             \
        assert(b->v.keycode == e.v.keycode);                                   \
        assert(b->v.mods == e.v.mods);                                         \
    } while (0)

#define assert_action(b, e)                                                    \
    do {                                                                       \
        assert(b->kind == e.kind);                                             \
        assert(b->v.action.fn == e.v.action.fn);                               \
        assert(b->v.action.arg.u16 == e.v.action.arg.u16);                     \
    } while (0)

int
main(void)
{
    assert(KEYMAP_LAYERS == 4);
    assert(KEYMAP_SIZE == 128);

    /* Layer 0 bindings */
    assert_binding(keymap_lookup(0, PK(0, 0)), K(KEY_A));
    assert_action(keymap_lookup(0, PK(1, 0)), L(toggle, 1));
    assert_binding(keymap_lookup(0, PK(2, 0)), K(KEY_B));
    assert_binding(keymap_lookup(0, PK(3, 0)), K(KEY_C));
    assert(keymap_lookup(0, PK(4, 0))->kind == BINDING_TAP_HOLD);
    assert(keymap_lookup(0, PK(5, 0))->kind == BINDING_TAP_HOLD);
    assert(keymap_lookup(0, PK(6, 0))->kind == BINDING_TAP_HOLD);
    assert(keymap_lookup(0, PK(7, 0))->kind == BINDING_TAP_HOLD);
    assert(keymap_lookup(0, PK(8, 0))->kind == BINDING_TAP_HOLD);
    assert_binding(keymap_lookup(0, PK(0, 1)), M(MOD_SHIFT));

    /* Layer 1 overrides */
    assert_binding(keymap_lookup(1, PK(0, 0)), K(KEY_F1));
    assert_binding(keymap_lookup(1, PK(1, 0)), K(KEY_F2));
    assert_binding(keymap_lookup(1, PK(2, 0)), K(KEY_F3));
    assert_binding(keymap_lookup(1, PK(3, 0)), K(KEY_F4));
    assert_binding(keymap_lookup(1, PK(0, 1)), N);

    puts("OK");
    return 0;
}
