#pragma once

#include "config.h"
#include "keycodes.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#ifndef KEYMAP_LAYERS
#define KEYMAP_LAYERS 4
#endif
#ifndef KEYMAP_SIZE
#define KEYMAP_SIZE 128
#endif
#ifndef KEYMAP_STORAGE
#define KEYMAP_STORAGE
#endif
#ifndef storage_ptr
#define storage_ptr(T, X) ((T)(*(X)))
#endif

#ifndef storage_read
static inline void
storage_read(void *dst, const void *src, size_t size)
{
    memcpy(dst, src, size);
}
#endif

struct layer {
    const char *const name;
    struct binding bindings[KEYMAP_SIZE];
};

enum tap_hold_interrupt_resolution {
    TAP_HOLD_INTERRUPT_NONE = 0,
    TAP_HOLD_INTERRUPT_TAP,
    TAP_HOLD_INTERRUPT_HOLD,
};

struct tap_hold_interrupt {
    uint8_t pending_mask;
    uint8_t pending_value;
    uint8_t key_mask;
    uint8_t key_value;
    uint8_t resolution;
};

extern const struct layer keymap[KEYMAP_LAYERS] KEYMAP_STORAGE;
extern void layer_toggle(struct binder *bnd, bool press, action_arg);
extern void layer_momentary(struct binder *bnd, bool press, action_arg);
extern void tap_hold_disable(struct binder *bnd, bool press, action_arg);
extern void action_mouse_button(struct binder *bnd, bool press, action_arg);

static inline const char *
keymap_layer_name(uint8_t layer)
{
    if (layer >= KEYMAP_LAYERS)
        return "";
    return storage_ptr(const char *, &keymap[layer].name);
}

/* Convenience macros for declaring keymaps */
#define K(code)      BIND_KEYCODE(code)
#define M(mod)       BIND_MOD(mod)
#define A(fn, arg)   BIND_ACTION(fn, arg)
#define L(op, layer) BIND_INTERNAL((layer_##op), (layer))
#define TD           BIND_INTERNAL(tap_hold_disable, 0)
#define T(id)        BIND_TAP_HOLD_REF(&keymap_tap_holds[(id)])
#define N            BIND_NONE

extern const struct tap_hold keymap_tap_holds[] KEYMAP_STORAGE;
/* Physical-key colors are layout metadata, independent of the active layer. */
extern const uint8_t keymap_key_colors[KEYMAP_SIZE] KEYMAP_STORAGE;
extern const struct tap_hold_interrupt keymap_tap_hold_interrupts[] KEYMAP_STORAGE;
extern const size_t keymap_tap_hold_interrupt_count;

static inline uint8_t
keymap_key_color(uint8_t pk)
{
    uint8_t color = 0;
    if (pk < KEYMAP_SIZE)
        storage_read(&color, &keymap_key_colors[pk], sizeof(color));
    return color;
}

/* Number of layers compiled in. */
static inline size_t
keymap_layer_count(void)
{
    return KEYMAP_LAYERS;
}

/* Lookup binding at LAYER and physical key index PK (flattened col,row). */
static inline const struct binding *
keymap_lookup(uint8_t layer, uint8_t pk)
{
    if (layer >= KEYMAP_LAYERS || pk >= KEYMAP_SIZE)
        return NULL;
    return &keymap[layer].bindings[pk];
}
