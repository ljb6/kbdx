/* This is an example keymap used for testing. Each keybord should define its
 * keymap.c and config.h */
#include "keymap.h"
#include "kidx.h"

const struct layer keymap[] = {
    {
        "Base",
        {
            /* layer 0 */
            [kidx(0, 0)] = K(KEY_A),
            [kidx(2, 0)] = K(KEY_B),
            [kidx(3, 0)] = K(KEY_C),
            [kidx(0, 1)] = M(MOD_SHIFT),
        },
    },
    {
        "Fn",
        {
            /* layer 1 */
            [kidx(0, 0)] = K(KEY_F1),
            [kidx(1, 0)] = K(KEY_F2),
            [kidx(2, 0)] = K(KEY_F3),
            [kidx(3, 0)] = K(KEY_F4),
            [kidx(0, 1)] = N,
        },
    },
    {
        "Unused",
        {{0}},
    },
};
