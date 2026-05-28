#include "edge.h"
#include "pk.h"

edge
make_edge(uint8_t col, uint8_t row, bool press)
{
    uint8_t k = PK(col, row) << 1;
    return (edge){.v = k | (press ? 1 : 0)};
}

uint8_t
edge_col(edge edge_event)
{
    return pk_col(edge_pk(edge_event));
}

uint8_t
edge_row(edge edge_event)
{
    return pk_row(edge_pk(edge_event));
}

bool
edge_press(edge edge_event)
{
    return edge_event.v & 1;
}

uint8_t
edge_pk(edge edge_event)
{
    return edge_event.v >> 1;
}
