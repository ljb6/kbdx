/* This is an example keymap used for testing. Each keybord should define its
 * keymap.c and config.h */
#include "keymap.h"
#include "pk.h"

const struct layer keymap[] = {
    {
        "Base",
        {
            /* layer 0 */
            [PK(0, 0)] = K(KEY_A),
            [PK(1, 0)] = L(toggle, 1),
            [PK(2, 0)] = K(KEY_B),
            [PK(3, 0)] = K(KEY_C),
            [PK(0, 1)] = M(MOD_SHIFT),
            [PK(1, 1)] = L(momentary, 1),
        },
    },
    {
        "Fn",
        {
            /* layer 1 */
            [PK(0, 0)] = K(KEY_F1),
            [PK(1, 0)] = K(KEY_F2),
            [PK(2, 0)] = K(KEY_F3),
            [PK(3, 0)] = K(KEY_F4),
            [PK(0, 1)] = N,
        },
    },
    {
        "Unused",
        {{0}},
    },
};
