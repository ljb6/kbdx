/* Binder: translates debounced physical key edges into output intents using a
 * layered keymap. Tracks which binding is active for each pressed key so
 * releases map correctly and keeps the current active layer mask.
 */
#pragma once

#include "intent.h"
#include "edge.h"
#include "keymap.h"

#include <stdbool.h>
#include <stdint.h>

struct binder {
    struct binding active[KEYMAP_SIZE];
    uint8_t laymask; /* bitmask of active layers */
    uint8_t layer;   /* highest active layer */
};

/* Lifecycle */
struct binder *binder_make(void);
void binder_free(struct binder *bnd);
void binder_reset(struct binder *bnd);

/* Consume edges and push resolved intents into out (if non-NULL). */
void binder_update(struct binder *bnd, edge_rbuf *edges, intent_rbuf *out);

/* Layer helpers */
uint8_t binder_layer(const struct binder *bnd);
uint8_t binder_laymask(const struct binder *bnd);
void binder_set_laymask(struct binder *bnd, uint8_t laymask);
