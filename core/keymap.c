/* This is an example keymap used for testing. Each keybord should define its
 * keymap.c and config.h */
#include "keymap.h"

#include "pk.h"

void
test_action(struct binder *bnd, bool press, action_arg arg)
{
    (void)bnd;
    (void)press;
    (void)arg;
}

const struct tap_hold keymap_tap_holds[] = {
    {.tap = K(KEY_D), .hold = M(MOD_CTRL), .timeout_ms = 200, .color = 2},
    {.tap = A(test_action, 17), .hold = K(KEY_E), .timeout_ms = 200, .color = 3},
    {.tap = K(KEY_F), .hold = A(test_action, 23), .timeout_ms = 200, .color = 2},
    {.tap = K(KEY_G), .hold = L(momentary, 1), .timeout_ms = 200, .color = 4},
    {.tap = K(KEY_I), .hold = K(KEY_J), .timeout_ms = 350, .color = 3},
    {.tap = TD, .hold = K(KEY_H), .timeout_ms = 200, .color = 5},
};

const uint8_t keymap_key_colors[KEYMAP_SIZE] = {
    [PK(2, 0)] = 1,
};

const struct tap_hold_interrupt keymap_tap_hold_interrupts[] = {
    {1, 0, 1, 0, TAP_HOLD_INTERRUPT_TAP},
    {1, 0, 1, 1, TAP_HOLD_INTERRUPT_HOLD},
    {1, 1, 1, 0, TAP_HOLD_INTERRUPT_HOLD},
    {1, 1, 1, 1, TAP_HOLD_INTERRUPT_TAP},
};
const size_t keymap_tap_hold_interrupt_count =
    sizeof(keymap_tap_hold_interrupts) / sizeof(keymap_tap_hold_interrupts[0]);

const struct layer keymap[] = {
    {
        "Base",
        {
            /* layer 0 */
            [PK(0, 0)] = K(KEY_A),
            [PK(1, 0)] = L(toggle, 1),
            [PK(2, 0)] = K(KEY_B),
            [PK(3, 0)] = K(KEY_C),
            [PK(4, 0)] = T(0),
            [PK(5, 0)] = T(1),
            [PK(6, 0)] = T(2),
            [PK(7, 0)] = T(3),
            [PK(8, 0)] = T(4),
            [PK(9, 0)] = T(5),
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
            [PK(4, 0)] = K(KEY_F5),
            [PK(0, 1)] = N,
        },
    },
    {
        "Unused",
        {{0}},
    },
};
