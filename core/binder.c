#include "binder.h"
#include "intent.h"
#include "edge.h"
#include "keycodes.h"
#include "keymap.h"
#include "pk.h"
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
    memset(bnd->active, 0, sizeof(bnd->active));
}

static void
push_intent(intent_rbuf *out, bool down, const struct binding *b)
{
    if (out == NULL || b == NULL)
        return;
    struct intent in = {.kind  = INTENT_KIND_NONE,
                        .down  = down,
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
resolve_binding(struct binder *bnd, uint8_t pk, struct binding *out)
{
    if (!out)
        return false;
    const struct binding *src = keymap_lookup(binder_layer(bnd), pk);
    if (!src)
        return false;
    storage_read(out, src, sizeof(*out));
    return true;
}

/* Simple binder update implementation.
 *
 * Apply edges sequentially without buffering presses.
 */
void
binder_update(struct binder *bnd, edge_rbuf *edges, intent_rbuf *out)
{
    intent_rbuf *dst = out;
    if (dst)
        intent_rbuf_clear(dst);

    while (!edge_rbuf_empty(edges)) {
        edge edge_event;
        if (!edge_rbuf_pop(edges, &edge_event))
            break;

        bool press    = edge_press(edge_event);
        uint8_t pk    = edge_pk(edge_event);
        bool internal = false;
        if (pk >= KEYMAP_SIZE)
            continue;
        struct binding b = bnd->active[pk];

        if ((press && b.kind != BINDING_NONE) ||
            (!press && b.kind == BINDING_NONE))
            continue;

        if (press) {
            if (!resolve_binding(bnd, pk, &b))
                b = (struct binding){0};
#if BINDING_NAMES
            log_debug("[ LATCH] %u:%u -> %s", pk_col(pk), pk_row(pk),
                      b.name);
#else
            log_debug("[ LATCH] %u:%u", pk_col(pk), pk_row(pk));
#endif

            bnd->active[pk] = b;
            if (b.kind == BINDING_INTERNAL) {
                b.v.action.fn(bnd, press, b.v.action.arg);
                internal = true;
            }
        } else {
            log_debug("[RELEASE] %u:%u", pk_col(pk), pk_row(pk));
            bnd->active[pk].kind = BINDING_NONE;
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
