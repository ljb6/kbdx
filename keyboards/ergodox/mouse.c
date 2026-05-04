#include "mouse.h"

#include "kbdx.h"
#include "ps2.h"
#include "usb.h"

#include <avr/pgmspace.h>
#include <stdint.h>
#include <stdio.h>

bool
mouse_decode_ps2_packet(const struct ps2dec *dec, int8_t *dx, int8_t *dy)
{
    uint8_t hdr = ps2dec_hdr(dec);
    if ((hdr & 0x08u) == 0) {
        return false;
    }

    if ((hdr & 0xC0u) != 0) {
        *dx = 0;
        *dy = 0;
        return true;
    }

    *dx = (int8_t)ps2dec_x(dec);
    *dy = (int8_t)(-((int8_t)ps2dec_y(dec)));
    return true;
}

static struct ps2dec *g_ps2dec;

void
mouse_init(struct ps2dec *ps2dec)
{
    g_ps2dec = ps2dec;
}

void
mouse_reset_decoder(void)
{
    if (g_ps2dec)
        ps2dec_init(g_ps2dec);
}

void
mouse_usb(uint8_t buttons, int8_t dx, int8_t dy)
{
    usb_mouse(buttons, dx, dy, 0);
}
