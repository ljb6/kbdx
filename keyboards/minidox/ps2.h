#pragma once

#include "rbuf.h"
#include <stdbool.h>
#include <stdint.h>

/* Timestamp each byte at reception, before USB output can delay processing. */
struct ps2_byte {
    uint16_t ms;
    uint8_t value;
};

void ps2_init(struct rbuf *rb);
void ps2_reset(void);
bool ps2_ready(void);
/* Main-loop recovery after bytes were lost; discards the damaged stream. */
bool ps2_recover(void);
uint8_t ps2_read(uint16_t *received_ms);
