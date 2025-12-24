#include "debouncer.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

struct debouncer *
debouncer_make(void)
{
    struct debouncer *d = malloc(sizeof(struct debouncer));
    if (!d) {
        return NULL;
    }
    d->state = 0;
    d->flips = 0;
    d->ct0   = 0xFF;
    d->ct1   = 0xFF;
    return d;
}

void
debouncer_free(struct debouncer *d)
{
    free(d);
}

void
debouncer_reset(struct debouncer *d)
{
    d->state = 0;
    d->flips = 0;
    d->ct0   = 0xFF;
    d->ct1   = 0xFF;
}

void
debouncer_update(struct debouncer *d, uint8_t raw)
{
    uint8_t state = d->state;
    uint8_t i     = (uint8_t)(state ^ raw);

    uint8_t ct0 = (uint8_t)~(uint8_t)(d->ct0 & i);
    uint8_t ct1 = (uint8_t)(ct0 ^ (d->ct1 & i));

    uint8_t flips = (uint8_t)(i & ct0);
    flips         = (uint8_t)(flips & ct1);
    state         = (uint8_t)(state ^ flips);

    d->state = state;
    d->flips = flips;
    d->ct0   = ct0;
    d->ct1   = ct1;
}

uint8_t
debouncer_state(const struct debouncer *d)
{
    return d->state;
}

uint8_t
debouncer_flips(const struct debouncer *d)
{
    return d->flips;
}

uint8_t
debouncer_ct0(const struct debouncer *d)
{
    return d->ct0;
}

uint8_t
debouncer_ct1(const struct debouncer *d)
{
    return d->ct1;
}

uint8_t
debouncer_pressed(const struct debouncer *d)
{
    return (uint8_t)(d->state & d->flips);
}

uint8_t
debouncer_released(const struct debouncer *d)
{
    return (uint8_t)(~d->state & d->flips);
}
