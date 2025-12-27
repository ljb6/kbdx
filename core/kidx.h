#pragma once

#include <stdint.h>

/* kidx with 7 bits:
 *   bits 0..3 : column (0..15)
 *   bits 4..6 : row    (0..7)
 */
static inline uint8_t
kidx(uint8_t col, uint8_t row)
{
    row &= 0x07;
    row <<= 4;
    col &= 0x0F;
    return col | row;
}

static inline uint8_t
kidx_col(uint8_t k)
{
    return k & 0x0F;
}

static inline uint8_t
kidx_row(uint8_t k)
{
    return (k >> 4) & 0x07;
}
