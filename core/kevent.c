#include "kevent.h"
#include "kidx.h"

kevent
make_kevent(uint8_t col, uint8_t row, bool press)
{
    uint8_t k = kidx(col, row) << 1;
    return (kevent){.v = k | (press ? 1 : 0) };
}

uint8_t
kevent_col(kevent kv)
{
    return kidx_col(kevent_kidx(kv));
}

uint8_t
kevent_row(kevent kv)
{
    return kidx_row(kevent_kidx(kv));
}

bool
kevent_press(kevent kv)
{
    return kv.v & 1;
}

uint8_t
kevent_kidx(kevent kv)
{
    return kv.v >>1;
}
