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
    uint16_t press_ms[KEYMAP_SIZE];
    uint16_t tap_release_ms[KEYMAP_SIZE];
    uint8_t tap_hold_state[KEYMAP_SIZE];
    /* One bit per physical key for each tap/release flag. */
    uint8_t tap_release_valid[(KEYMAP_SIZE + 7) / 8];
    uint8_t tap_hold_tapped[(KEYMAP_SIZE + 7) / 8];
    /* One-shot mode: the next TAP-HOLD press is latched as its tap binding. */
    bool tap_hold_disable_next;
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
void tap_hold_disable(struct binder *bnd, bool press, action_arg arg);
