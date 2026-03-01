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

extern const struct layer keymap[KEYMAP_LAYERS] KEYMAP_STORAGE;
extern void action_layer_toggle(struct binder *bnd, bool press, action_arg);
extern void action_layer_momentary(struct binder *bnd, bool press, action_arg);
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
#define L(op, layer) BIND_INTERNAL((action_layer_##op), (layer))
#define N            BIND_NONE

/* Number of layers compiled in. */
static inline size_t
keymap_layer_count(void)
{
    return KEYMAP_LAYERS;
}

/* Lookup binding at LAYER and flattened index KIDX (col,row). */
static inline const struct binding *
keymap_lookup(uint8_t layer, uint8_t kidx)
{
    if (layer >= KEYMAP_LAYERS || kidx >= KEYMAP_SIZE)
        return NULL;
    return &keymap[layer].bindings[kidx];
}
