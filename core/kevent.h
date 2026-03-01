#pragma once

#include "config.h"
#include "rbuf.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

/* kevent = matrix event produced by the scanner (press/release per cell).
 * Layout (1 byte):
 *   bit  0    : press  (1 press, 0 release)
 *   bits 1..7 : key index (kidx)
 */
typedef struct kevent {
    uint8_t v;
} kevent;

static inline kevent
kevent_from_raw(uint8_t raw)
{
    return (kevent){raw};
}
static inline uint8_t
kevent_raw(kevent kv)
{
    return kv.v;
}

kevent make_kevent(uint8_t col, uint8_t row, bool press);
uint8_t kevent_col(kevent kv);
uint8_t kevent_row(kevent kv);
bool kevent_press(kevent kv);
uint8_t kevent_kidx(kevent kv); /* flattened index from packed event */

// TODO: make a macro for the following definitions and put the macro in rbuf.h
DECL_RBUF(kevent_rbuf, kevent, KEVENT_RBUF_LEN)
