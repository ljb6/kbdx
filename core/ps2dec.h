/* Minimal PS/2 mouse packet decoder. Feed bytes; read header/x/y when packet
 * done. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

struct ps2dec {
    uint8_t hdr;
    uint8_t xval;
    uint8_t yval;
    uint8_t state;
};

enum ps2dec_result {
    PS2DEC_MORE,
    PS2DEC_PACKET,
    PS2DEC_BAD_PACKET,
};

void ps2dec_init(struct ps2dec *pd);

/* Feed one byte and report whether a packet completed. */
enum ps2dec_result ps2dec_feed(struct ps2dec *pd, uint8_t byte);

/* returns header: buttons + sign bits */
uint8_t ps2dec_hdr(const struct ps2dec *pd);

/* returns x delta */
uint8_t ps2dec_x(const struct ps2dec *pd);

/* returns y delta */
uint8_t ps2dec_y(const struct ps2dec *pd);
