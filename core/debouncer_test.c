#include "debouncer.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

static bool
bit(uint8_t x, uint8_t b)
{
    return (x & (uint8_t)(1u << b)) != 0;
}

int
main(void)
{
    struct debouncer *d = debouncer_make();
    assert(d != NULL);
    assert(debouncer_ct0(d) == 0xFF);

    /* Bounce below threshold -> no event */
    debouncer_update(d, 0x01);
    debouncer_update(d, 0x01);
    debouncer_update(d, 0x01);
    debouncer_update(d, 0x00);
    assert(debouncer_pressed(d) == 0);

    /* Stable press */
    for (int i = 0; i < 4; i++) {
        debouncer_update(d, 0x01);
    }
    assert(bit(debouncer_pressed(d), 0));
    assert(bit(debouncer_state(d), 0));

    /* Hold: no duplicate press */
    for (int i = 0; i < 8; i++) {
        debouncer_update(d, 0x01);
        assert(debouncer_pressed(d) == 0);
    }

    /* Release bounce */
    debouncer_update(d, 0x00);
    debouncer_update(d, 0x00);
    debouncer_update(d, 0x00);
    debouncer_update(d, 0x01);
    assert(debouncer_released(d) == 0);

    /* Stable release */
    for (int i = 0; i < 4; i++) {
        debouncer_update(d, 0x00);
    }
    assert(bit(debouncer_released(d), 0));
    assert(!bit(debouncer_state(d), 0));

    debouncer_reset(d);
    assert(debouncer_state(d) == 0);
    assert(debouncer_flips(d) == 0);

    debouncer_free(d);
    puts("OK");
    return 0;
}
