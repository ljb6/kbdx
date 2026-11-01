#pragma once

#include "action.h"
#include "config.h"
#include "rbuf.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/* intent = binder output intent event (down/up of a resolved output). */

enum intent_kind {
    INTENT_KIND_NONE = 0,
    INTENT_KIND_KEY,
    INTENT_KIND_MOD,
    INTENT_KIND_ACTION,
};

struct intent {
    enum intent_kind kind;
    bool down;
    union {
        uint8_t keycode; /* HID keycode */
        uint8_t mods;    /* modifier bitmask */
        struct action action;
    } v;
};

static inline enum intent_kind
intent_kind(struct intent in)
{
    return in.kind;
}
static inline bool
intent_down(struct intent in)
{
    return in.down;
}
static inline uint8_t
intent_keycode(const struct intent *in)
{
    return in ? in->v.keycode : 0;
}
static inline uint8_t
intent_mods(const struct intent *in)
{
    return in ? in->v.mods : 0;
}
static inline void
intent_set_mod(struct intent *in, bool down, uint8_t mods)
{
    if (!in)
        return;
    in->kind   = INTENT_KIND_MOD;
    in->down   = down;
    in->v.mods = mods;
}
static inline void
intent_set_key(struct intent *in, bool down, uint8_t keycode)
{
    if (!in)
        return;
    in->kind      = INTENT_KIND_KEY;
    in->down      = down;
    in->v.keycode = keycode;
}
static inline uint16_t
intent_action_arg_u16(const struct intent *in)
{
    return in ? in->v.action.arg.u16 : 0;
}
static inline uint32_t
intent_action_name_hash(const struct intent *in)
{
#if BINDING_NAMES
    const char *s = in ? in->v.action.name : NULL;
    uint32_t h    = 2166136261u;
    if (!s)
        return 0;
    while (*s) {
        h ^= (uint8_t)*s++;
        h *= 16777619u;
    }
    return h;
#else
    (void)in;
    return 0;
#endif
}

DECL_RBUF(intent_rbuf, struct intent, INTENT_RBUF_LEN)
