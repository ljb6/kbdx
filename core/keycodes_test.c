#include "keycodes.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

static void
foo_action(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

static void
test_binding_macros(void)
{
    struct binding b;

    b = BIND_KEYCODE(KEY_A);
    assert(b.kind == BINDING_KEY);
    assert(b.v.keycode == KEY_A);

    b = BIND_MOD(MOD_CTRL | MOD_SHIFT);
    assert(b.kind == BINDING_MOD);
    assert(b.v.mods == (MOD_CTRL | MOD_SHIFT));

    b = BIND_ACTION(foo_action, 0x123);
    assert(b.kind == BINDING_ACTION);
    assert(b.v.action.fn == foo_action);
    assert(b.v.action.arg.u16 == 0x123);
}

static void
test_enums(void)
{
    assert(KEY_BACKSPACE == 42);
    assert(KEY_ENTER == 40);
    assert(KEY_UP == 82);
    assert(KEY_VOL_DOWN == 129);

    assert((MOD_CTRL | MOD_SHIFT) == 0x03);
    assert(MOD_RALT == 0x40);
}

int
main(void)
{
    test_binding_macros();
    test_enums();
    puts("OK");
    return 0;
}
