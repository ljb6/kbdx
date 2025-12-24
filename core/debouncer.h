/* Simple column debouncer based on Dannegger’s algorithm
 *
 * Each bit represents one key in a column (or group) of keys. After calling
 * debouncer_update, the user can check if any key flipped (after debounce) by
 * checking whether debouncer_flips returns a non-zero value.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct debouncer {
    uint8_t state;
    uint8_t flips;
    uint8_t ct0;
    uint8_t ct1;
};

struct debouncer *debouncer_make(void);
void debouncer_free(struct debouncer *d);
void debouncer_reset(struct debouncer *d);

/* updates debouncer state with a raw bitmask sample */
void debouncer_update(struct debouncer *d, uint8_t raw);

/* returns current stable state (0/1 per key) */
uint8_t debouncer_state(const struct debouncer *d);

/* returns mask of flipped bits with the last update call */
uint8_t debouncer_flips(const struct debouncer *d);

/* returns bitmask of bits that turned 1 (on press) */
uint8_t debouncer_pressed(const struct debouncer *d);

/* returns bitmask of bits that turned 0 (on release) */
uint8_t debouncer_released(const struct debouncer *d);

/* returns the ct0 counters for debugging */
uint8_t debouncer_ct0(const struct debouncer *d);

/* returns the ct1 counters for debugging */
uint8_t debouncer_ct1(const struct debouncer *d);
