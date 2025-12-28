#include "binder.h"
#include "intent.h"
#include "kevent.h"
#include "keymap.h"
#include "kidx.h"
#include "log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static const struct binding *
resolve_binding(struct binder *bnd, uint8_t kidx)
{
    // TODO: for now only accept layer 0
    (void)bnd;
    const struct binding *b = keymap_lookup(0, kidx);
    return b;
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
        bool press                   = kevent_press(kv);
        uint8_t kidx                 = kevent_kidx(kv);
        const struct binding *stored = bnd->bindings[kidx];

        if (press) {
            if (stored)
                continue;

            const struct binding *b = resolve_binding(bnd, kidx);
            bnd->bindings[kidx]     = b;

            log_debug("[  BIND] %u:%u -> %s", kidx_col(kidx), kidx_row(kidx),
                      b->name);
            if (out)
                push_intent(out, true, b);
        } else {
            if (stored == NULL)
                continue;
            bnd->bindings[kidx] = NULL;
            log_debug("[UNBIND] %u:%u", kidx_col(kidx), kidx_row(kidx));
            if (out)
                push_intent(out, false, stored);
        }
    }
}
