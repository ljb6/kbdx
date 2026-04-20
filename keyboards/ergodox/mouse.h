#pragma once

#include "ps2dec.h"
#include "rbuf.h"

#include <stdint.h>

void mouse_init(byte_rbuf *ps2buf, struct ps2dec *ps2dec);
bool mouse_decode_ps2_packet(const struct ps2dec *dec, int8_t *dx, int8_t *dy);
void mouse_reset_all(void);
void mouse_usb(uint8_t buttons, int8_t dx, int8_t dy);
