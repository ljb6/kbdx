#include "ps2dec.h"

#include <assert.h>
#include <stdbool.h>
#include <stdio.h>

int
main(void)
{
    struct ps2dec pd;
    ps2dec_init(&pd);

    /* Feed header, x, y -> ready */
    assert(!ps2dec_feed(&pd, 0xAA));
    assert(!ps2dec_feed(&pd, 0x01));
    assert(ps2dec_feed(&pd, 0x02));
    assert(ps2dec_hdr(&pd) == 0xAA);
    assert(ps2dec_x(&pd) == 0x01);
    assert(ps2dec_y(&pd) == 0x02);

    /* New packet resync */
    assert(!ps2dec_feed(&pd, 0x10));
    assert(!ps2dec_feed(&pd, 0x11));
    assert(ps2dec_feed(&pd, 0x12));
    assert(ps2dec_hdr(&pd) == 0x10);
    assert(ps2dec_x(&pd) == 0x11);
    assert(ps2dec_y(&pd) == 0x12);

    puts("OK");
    return 0;
}
