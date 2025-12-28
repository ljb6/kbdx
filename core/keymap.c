/* This is an example keymap used for testing. Each keybord should define its
 * keymap.c and config.h */
#include "keymap.h"
#include "kidx.h"

const struct layer keymap[] = {
    {
        "Base",
        {
            /* layer 0 */
            [KIDX(0, 0)] = K(KEY_A),
            [KIDX(1, 0)] = L(toggle, 1),
            [KIDX(2, 0)] = K(KEY_B),
            [KIDX(3, 0)] = K(KEY_C),
            [KIDX(0, 1)] = M(MOD_SHIFT),
            [KIDX(1, 1)] = L(momentary, 1),
        },
    },
    {
        "Fn",
        {
            /* layer 1 */
            [KIDX(0, 0)] = K(KEY_F1),
            [KIDX(1, 0)] = K(KEY_F2),
            [KIDX(2, 0)] = K(KEY_F3),
            [KIDX(3, 0)] = K(KEY_F4),
            [KIDX(0, 1)] = N,
        },
    },
    {
        "Unused",
        {{0}},
    },
};
