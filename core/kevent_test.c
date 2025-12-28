#include "kevent.h"
#include "kidx.h"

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
                kevent kv = make_kevent(col, row, press != 0);
                assert(kevent_col(kv) == (col & 0x0F));
                assert(kevent_row(kv) == (row & 0x07));
                assert(kevent_press(kv) == (press != 0));
            }
        }
    }

    /* Byte-level identity */
    for (uint16_t kv = 0; kv < 256; ++kv) {
        kevent kv0 = kevent_from_raw((uint8_t)kv);
        bool p     = kevent_press(kv0);
        uint8_t r  = kevent_row(kv0);
        uint8_t c  = kevent_col(kv0);
        kevent kv1 = make_kevent(c, r, p);
        assert(kevent_raw(kv0) == kevent_raw(kv1));
    }

    /* kidx masks off press bit */
    assert(kevent_kidx(kevent_from_raw(0xFFu)) == 0x7Fu);
    assert(KIDX(3, 2) == ((3u & 0x07u) | (2u << 4)));

    puts("OK");
    return 0;
}
