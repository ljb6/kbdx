#include "ps2dec.h"

enum ps2_state {
    PS2_EMPTY = 0,
    PS2_HEADER,
    PS2_PARTIAL,
    PS2_READY,
};

void
ps2dec_init(struct ps2dec *pd)
{
    pd->hdr   = 0;
    pd->xval  = 0;
    pd->yval  = 0;
    pd->state = PS2_EMPTY;
}

bool
ps2dec_feed(struct ps2dec *pd, uint8_t b)
{
    switch (pd->state) {
        case PS2_EMPTY:
        case PS2_READY:
            pd->hdr   = b;
            pd->state = PS2_HEADER;
            return false;
        case PS2_HEADER:
            pd->xval  = b;
            pd->state = PS2_PARTIAL;
            return false;
        case PS2_PARTIAL:
            pd->yval  = b;
            pd->state = PS2_READY;
            return true;
        default:
            pd->state = PS2_EMPTY;
            return false;
    }
}

uint8_t
ps2dec_hdr(const struct ps2dec *pd)
{
    return pd->hdr;
}
uint8_t
ps2dec_x(const struct ps2dec *pd)
{
    return pd->xval;
}
uint8_t
ps2dec_y(const struct ps2dec *pd)
{
    return pd->yval;
}
