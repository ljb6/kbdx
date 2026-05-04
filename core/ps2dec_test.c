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
    assert(ps2dec_feed(&pd, 0x2A) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x01) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x02) == PS2DEC_PACKET);
    assert(ps2dec_hdr(&pd) == 0x2A);
    assert(ps2dec_x(&pd) == 0x01);
    assert(ps2dec_y(&pd) == 0x02);

    /* New packet resync */
    assert(ps2dec_feed(&pd, 0x18) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x11) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x12) == PS2DEC_PACKET);
    assert(ps2dec_hdr(&pd) == 0x18);
    assert(ps2dec_x(&pd) == 0x11);
    assert(ps2dec_y(&pd) == 0x12);

    /* Check-only mode reports bad headers at the old cadence. */
    assert(ps2dec_feed(&pd, 0x00) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x80) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x08) == PS2DEC_BAD_PACKET);
    assert(ps2dec_hdr(&pd) == 0x08);
    assert(ps2dec_feed(&pd, 0x11) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x12) == PS2DEC_PACKET);
    assert(ps2dec_hdr(&pd) == 0x08);
    assert(ps2dec_x(&pd) == 0x11);
    assert(ps2dec_y(&pd) == 0x12);

    /* If the real header was one byte earlier, keep header and X. */
    assert(ps2dec_feed(&pd, 0x01) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x18) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x22) == PS2DEC_BAD_PACKET);
    assert(ps2dec_feed(&pd, 0x23) == PS2DEC_PACKET);
    assert(ps2dec_hdr(&pd) == 0x18);
    assert(ps2dec_x(&pd) == 0x22);
    assert(ps2dec_y(&pd) == 0x23);

    /* A plausible header while reading X is still treated as X. */
    assert(ps2dec_feed(&pd, 0x08) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x18) == PS2DEC_MORE);
    assert(ps2dec_feed(&pd, 0x05) == PS2DEC_PACKET);
    assert(ps2dec_hdr(&pd) == 0x08);
    assert(ps2dec_x(&pd) == 0x18);
    assert(ps2dec_y(&pd) == 0x05);

    puts("OK");
    return 0;
}
