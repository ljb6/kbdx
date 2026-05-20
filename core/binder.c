#include "binder.h"
#include "intent.h"
#include "kevent.h"
#include "keycodes.h"
#include "keymap.h"
#include "kidx.h"
#include "log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_LAYERS      8
#define BASE_LAYER_MASK 0x01

struct binder *
binder_make(void)
{
    struct binder *bnd = calloc(1, sizeof(*bnd));
    if (!bnd)
        return NULL;
    binder_reset(bnd);
    return bnd;
}

void
binder_free(struct binder *bnd)
{
    if (!bnd)
        return;
    free(bnd);
}

void
binder_reset(struct binder *bnd)
{
    bnd->laymask = 0;
    bnd->layer   = 0;
    memset(bnd->bindings, 0, sizeof(bnd->bindings));
}

static void
push_intent(intent_rbuf *out, bool press, const struct binding *b)
{
    if (out == NULL || b == NULL)
        return;
    struct intent in = {.kind  = INTENT_KIND_NONE,
                        .press = press,
                        .v     = {.keycode = 0}};
    switch (b->kind) {
        case BINDING_KEY:
            in.kind      = INTENT_KIND_KEY;
            in.v.keycode = b->v.keycode;
            break;
        case BINDING_MOD:
            in.kind   = INTENT_KIND_MOD;
            in.v.mods = b->v.mods;
            break;
        case BINDING_ACTION:
            in.kind         = INTENT_KIND_ACTION;
            in.v.action.fn  = b->v.action.fn;
            in.v.action.arg = b->v.action.arg;

            break;
        default:
            return; /* internal/none must not leave binder */
    }
    (void)intent_rbuf_push(out, &in);
}

static bool
resolve_binding(struct binder *bnd, uint8_t kidx, struct binding *out)
{
    if (!out)
        return false;
    const struct binding *src = keymap_lookup(binder_layer(bnd), kidx);
    if (!src)
        return false;
    storage_read(out, src, sizeof(*out));
    return true;
}

/* Simple binder update implementation.
 *
 * Apply kevents sequentially without buffering presses.
 */
void
binder_update(struct binder *bnd, kevent_rbuf *kevs, intent_rbuf *out)
{
    intent_rbuf *dst = out;
    if (dst)
        intent_rbuf_clear(dst);

    while (!kevent_rbuf_empty(kevs)) {
        kevent kv;
        if (!kevent_rbuf_pop(kevs, &kv))
            break;

        bool press    = kevent_press(kv);
        uint8_t kidx  = kevent_kidx(kv);
        bool internal = false;
        if (kidx >= KEYMAP_SIZE)
            continue;
        struct binding b = bnd->bindings[kidx];

        if ((press && b.kind != BINDING_NONE) ||
            (!press && b.kind == BINDING_NONE))
            continue;

        if (press) {
            if (!resolve_binding(bnd, kidx, &b))
                b = (struct binding){0};
#if BINDING_NAMES
            log_debug("[  BIND] %u:%u -> %s", kidx_col(kidx), kidx_row(kidx),
                      b.name);
#else
            log_debug("[  BIND] %u:%u", kidx_col(kidx), kidx_row(kidx));
#endif

            bnd->bindings[kidx] = b;
            if (b.kind == BINDING_INTERNAL) {
                b.v.action.fn(bnd, press, b.v.action.arg);
                internal = true;
            }
        } else {
            log_debug("[UNBIND] %u:%u", kidx_col(kidx), kidx_row(kidx));
            bnd->bindings[kidx].kind = BINDING_NONE;
            if (b.kind == BINDING_INTERNAL) {
                b.v.action.fn(bnd, press, b.v.action.arg);
                internal = true;
            }
        }

        if (out && !internal)
            push_intent(out, press, &b);
    }
}

// -----------------------------------------------------------------------------
// layer change logic
// -----------------------------------------------------------------------------

uint8_t
binder_layer(const struct binder *bnd)
{
    return bnd ? bnd->layer : 0;
}

uint8_t
binder_laymask(const struct binder *bnd)
{
    return bnd ? bnd->laymask : BASE_LAYER_MASK;
}

void
binder_set_laymask(struct binder *bnd, uint8_t laymask)
{
    if (!bnd)
        return;
    size_t max_layers = keymap_layer_count();
    uint8_t allowed =
        (max_layers >= 8) ? 0xFFu : (uint8_t)((1u << max_layers) - 1u);
    bnd->laymask = laymask & allowed;
    if ((bnd->laymask & BASE_LAYER_MASK) == 0) {
        bnd->laymask |= BASE_LAYER_MASK;
    }
    for (int l = (int)max_layers - 1; l >= 0; --l) {
        if (bnd->laymask & (1u << l)) {
            log_debug("[ LAYER] %u -> %u", bnd->layer, (uint8_t)l);
            bnd->layer = (uint8_t)l;
            return;
        }
    }
    log_debug("[LAYER] %u -> %u", bnd->layer, 0);
    bnd->layer = 0;
}
void
layer_momentary(struct binder *bnd, bool press, action_arg arg)
{
    uint8_t layer = arg.u8[0];
    uint8_t bit   = (layer < MAX_LAYERS) ? (uint8_t)(1u << layer) : 0;
    if (press) {
        binder_set_laymask(bnd, bnd->laymask | bit);
    } else {
        binder_set_laymask(bnd, bnd->laymask & ~bit);
    }
}

void
layer_toggle(struct binder *bnd, bool press, action_arg arg)
{
    uint8_t layer = arg.u8[0];
    uint8_t bit   = (layer < MAX_LAYERS) ? (uint8_t)(1u << layer) : 0;
    if (press) {
        binder_set_laymask(bnd, bnd->laymask ^ bit);
    }
}
