/* Binder: translates debounced matrix events into key events using a layered
 * keymap. Tracks which binding was active on press so releases map correctly
 * and keeps the current active layer mask.
 */
#pragma once

#include "intent.h"
#include "kevent.h"
#include "keymap.h"

#include <stdbool.h>
#include <stdint.h>

struct binder {
    const struct binding *bindings[KEYMAP_SIZE];
    uint8_t laymask; /* bitmask of active layers */
    uint8_t layer;   /* highest active layer */
};

/* Lifecycle */
struct binder *binder_make(void);
void binder_free(struct binder *bnd);
void binder_reset(struct binder *bnd);

/* Consume kevents and push resolved intents into out (if non-NULL). */
void binder_update(struct binder *bnd, kevent_rbuf *kevs, intent_rbuf *out);

/* Layer helpers */
uint8_t binder_active_layer(const struct binder *bnd);
uint8_t binder_laymask(const struct binder *bnd);
void binder_set_laymask(struct binder *bnd, uint8_t laymask);
