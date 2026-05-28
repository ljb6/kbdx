#pragma once

#include "config.h"
#include "rbuf.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/* edge = packed physical key edge produced by the scanner.
 * Layout (1 byte):
 *   bit  0    : press  (1 press, 0 release)
 *   bits 1..7 : physical key index (`pk`, flattened col,row)
 */
typedef struct edge {
    uint8_t v;
} edge;

static inline edge
edge_from_byte(uint8_t byte)
{
    return (edge){byte};
}
static inline uint8_t
edge_byte(edge edge_event)
{
    return edge_event.v;
}

edge make_edge(uint8_t col, uint8_t row, bool press);
uint8_t edge_col(edge edge_event);
uint8_t edge_row(edge edge_event);
bool edge_press(edge edge_event);
uint8_t edge_pk(edge edge_event);   /* physical key index from packed edge */

// TODO: make a macro for the following definitions and put the macro in rbuf.h
DECL_RBUF(edge_rbuf, edge, EDGE_RBUF_LEN)
