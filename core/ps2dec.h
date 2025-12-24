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

void ps2dec_init(struct ps2dec *pd);

/* returns true when a packet completes */
bool ps2dec_feed(struct ps2dec *pd, uint8_t byte);

/* returns header: buttons + sign bits */
uint8_t ps2dec_hdr(const struct ps2dec *pd);

/* returns x delta */
uint8_t ps2dec_x(const struct ps2dec *pd);

/* returns y delta */
uint8_t ps2dec_y(const struct ps2dec *pd);
