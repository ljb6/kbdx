#pragma once

#include "action.h"
#include "config.h"

#include <stdint.h>

/* Binding types and USB HID key/mod/action definitions used across the
 * firmware. */
enum binding_kind {
    BINDING_NONE = 0,
    BINDING_KEY,
    BINDING_MOD,
    BINDING_ACTION,
    BINDING_INTERNAL,
    BINDING_TAP_HOLD,
};

struct tap_hold;

struct binding {
    enum binding_kind kind;
#if BINDING_NAMES
    const char *name;
#endif
    union {
        uint8_t keycode;
        uint8_t mods;
        struct action action;
        const struct tap_hold *tap_hold;
    } v;
};

struct tap_hold {
    struct binding tap;
    struct binding hold;
    uint16_t timeout_ms;
    uint8_t color;
};

/* USB HID keyboard keycodes (subset) */
enum hid_keycode {
    KEY_NONE = 0,
    KEY_A    = 4,
    KEY_B    = 5,
    KEY_C    = 6,
    KEY_D    = 7,
    KEY_E    = 8,
    KEY_F    = 9,
    KEY_G    = 10,
    KEY_H    = 11,
    KEY_I    = 12,
    KEY_J    = 13,
    KEY_K    = 14,
    KEY_L    = 15,
    KEY_M    = 16,
    KEY_N    = 17,
    KEY_O    = 18,
    KEY_P    = 19,
    KEY_Q    = 20,
    KEY_R    = 21,
    KEY_S    = 22,
    KEY_T    = 23,
    KEY_U    = 24,
    KEY_V    = 25,
    KEY_W    = 26,
    KEY_X    = 27,
    KEY_Y    = 28,
    KEY_Z    = 29,

    KEY_1 = 30,
    KEY_2 = 31,
    KEY_3 = 32,
    KEY_4 = 33,
    KEY_5 = 34,
    KEY_6 = 35,
    KEY_7 = 36,
    KEY_8 = 37,
    KEY_9 = 38,
    KEY_0 = 39,

    KEY_ENTER         = 40,
    KEY_ESCAPE        = 41,
    KEY_BACKSPACE     = 42,
    KEY_TAB           = 43,
    KEY_SPACE         = 44,
    KEY_MINUS         = 45,
    KEY_EQUAL         = 46,
    KEY_LEFT_BRACKET  = 47,
    KEY_RIGHT_BRACKET = 48,
    KEY_BACKSLASH     = 49,
    KEY_NONUS_HASH    = 50,
    KEY_SEMICOLON     = 51,
    KEY_QUOTE         = 52,
    KEY_GRAVE         = 53,
    KEY_COMMA         = 54,
    KEY_PERIOD        = 55,
    KEY_SLASH         = 56,

    KEY_F1  = 58,
    KEY_F2  = 59,
    KEY_F3  = 60,
    KEY_F4  = 61,
    KEY_F5  = 62,
    KEY_F6  = 63,
    KEY_F7  = 64,
    KEY_F8  = 65,
    KEY_F9  = 66,
    KEY_F10 = 67,
    KEY_F11 = 68,
    KEY_F12 = 69,

    KEY_INSERT    = 73,
    KEY_HOME      = 74,
    KEY_PAGE_UP   = 75,
    KEY_DELETE    = 76,
    KEY_END       = 77,
    KEY_PAGE_DOWN = 78,
    KEY_RIGHT     = 79,
    KEY_LEFT      = 80,
    KEY_DOWN      = 81,
    KEY_UP        = 82,

    KEY_VOL_UP   = 128,
    KEY_VOL_DOWN = 129,
};

enum modifier_bits {
    MOD_CTRL  = 0x01,
    MOD_SHIFT = 0x02,
    MOD_ALT   = 0x04,
    MOD_SUPER = 0x08,
    MOD_RALT  = 0x40,
};

/* Binding helpers for keymaps/binder */
#if BINDING_NAMES
#define BINDING_NAME_INIT(value) .name = value,
#else
#define BINDING_NAME_INIT(value)
#endif

#define BIND_NONE                                                              \
    ((struct binding){.kind = BINDING_NONE, BINDING_NAME_INIT(NULL) .v = {0}})
#define BIND_KEYCODE(code)                                                     \
    ((struct binding){                                                         \
        .kind = BINDING_KEY, BINDING_NAME_INIT(#code) .v.keycode = code})
#define BIND_MOD(bits)                                                         \
    ((struct binding){                                                         \
        .kind = BINDING_MOD, BINDING_NAME_INIT(#bits) .v.mods = bits})
#define BIND_ACTION(func, argval)                                              \
    ((struct binding){                                                         \
        .kind     = BINDING_ACTION,                                            \
        BINDING_NAME_INIT(#func)                                               \
        .v.action = {.fn = (func),                                             \
                     .arg = (action_arg){.u16 = argval},                       \
                     BINDING_NAME_INIT(#func)}})
#define BIND_INTERNAL(func, argval)                                            \
    ((struct binding){                                                         \
        .kind     = BINDING_INTERNAL,                                          \
        BINDING_NAME_INIT(#func)                                               \
        .v.action = {.fn = (func),                                             \
                     .arg = (action_arg){.u16 = argval},                       \
                     BINDING_NAME_INIT(#func)}})
#define BIND_TAP_HOLD_REF(ptr)                                                 \
    ((struct binding){                                                         \
        .kind = BINDING_TAP_HOLD,                                              \
        BINDING_NAME_INIT("tap-hold") .v.tap_hold = (ptr)})
