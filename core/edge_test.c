#include "edge.h"
#include "pk.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

int
main(void)
{
    /* Exhaustive over field ranges */
    for (uint8_t press = 0; press < 2; ++press) {
        for (uint8_t row = 0; row < 8; ++row) {
            for (uint8_t col = 0; col < 16; ++col) {
                edge edge_event = make_edge(col, row, press != 0);
                assert(edge_col(edge_event) == (col & 0x0F));
                assert(edge_row(edge_event) == (row & 0x07));
                assert(edge_press(edge_event) == (press != 0));
            }
        }
    }

    /* Byte-level identity */
    for (uint16_t byte = 0; byte < 256; ++byte) {
        edge edge0 = edge_from_byte((uint8_t)byte);
        bool p     = edge_press(edge0);
        uint8_t r  = edge_row(edge0);
        uint8_t c  = edge_col(edge0);
        edge edge1 = make_edge(c, r, p);
        assert(edge_byte(edge0) == edge_byte(edge1));
    }

    /* physical key index masks off press bit */
    assert(edge_pk(edge_from_byte(0xFFu)) == 0x7Fu);
    assert(PK(3, 2) == ((3u & 0x07u) | (2u << 4)));

    puts("OK");
    return 0;
}
