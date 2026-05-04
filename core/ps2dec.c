#include "ps2dec.h"

#include "log.h"

/* Set PS2DEC_LOG_BAD_PACKETS to 0 to silence bad-packet logging. */
#ifndef PS2DEC_LOG_BAD_PACKETS
#define PS2DEC_LOG_BAD_PACKETS 1
#endif

enum ps2_state {
    PS2_EMPTY = 0,
    PS2_HEADER,
    PS2_PARTIAL,
    PS2_READY,
};

static bool
ps2dec_valid_header(uint8_t b)
{
    /* PS/2 mouse packets are three bytes: header, X delta, Y delta.
     * In the header byte, bit 3 is defined as always 1. If a completed packet
     * has bit 3 clear, the decoder is almost certainly out of phase.
     */
    return (b & 0x08u) != 0;
}

void
ps2dec_init(struct ps2dec *pd)
{
    pd->hdr   = 0;
    pd->xval  = 0;
    pd->yval  = 0;
    pd->state = PS2_EMPTY;
}

enum ps2dec_result
ps2dec_feed(struct ps2dec *pd, uint8_t b)
{
    switch (pd->state) {
        case PS2_EMPTY:
        case PS2_READY:
            pd->hdr   = b;
            pd->state = PS2_HEADER;
            return PS2DEC_MORE;
        case PS2_HEADER:
            pd->xval  = b;
            pd->state = PS2_PARTIAL;
            return PS2DEC_MORE;
        case PS2_PARTIAL:
            pd->yval  = b;
            pd->state = PS2_READY;
            if (!ps2dec_valid_header(pd->hdr)) {
#if PS2DEC_LOG_BAD_PACKETS
                log_debug("[ PS2] bad packet: hdr=0x%02x x=0x%02x y=0x%02x",
                          (unsigned)pd->hdr, (unsigned)pd->xval,
                          (unsigned)pd->yval);
#endif
                if (ps2dec_valid_header(pd->xval)) {
                    pd->hdr   = pd->xval;
                    pd->xval  = pd->yval;
                    pd->yval  = 0;
                    pd->state = PS2_PARTIAL;
                } else if (ps2dec_valid_header(pd->yval)) {
                    pd->hdr   = pd->yval;
                    pd->xval  = 0;
                    pd->yval  = 0;
                    pd->state = PS2_HEADER;
                }
                return PS2DEC_BAD_PACKET;
            }
            return PS2DEC_PACKET;
        default:
            pd->state = PS2_EMPTY;
            return PS2DEC_MORE;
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
