#pragma once

#include <stdint.h>

/* Physical key index (`pk`) with 7 bits:
 *   bits 0..3 : column (0..15)
 *   bits 4..6 : row    (0..7)
 */
#define PK(col, row) ((((row) & 0x07u) << 4) | ((col) & 0x0Fu))

static inline uint8_t
pk_col(uint8_t pk)
{
    return pk & 0x0Fu;
}

static inline uint8_t
pk_row(uint8_t pk)
{
    return (pk >> 4) & 0x07u;
}
