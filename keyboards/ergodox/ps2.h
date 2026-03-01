#pragma once

#include "rbuf.h"
#include <stdbool.h>
#include <stdint.h>

void ps2_init(struct rbuf *rb);
void ps2_reset(void);
bool ps2_ready(void);
uint8_t ps2_read(void);
