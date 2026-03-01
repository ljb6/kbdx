#include "mouse.h"

#include "kbdx.h"
#include "ps2.h"
#include "usb.h"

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

#define NAME_VERSION "kbdx 0.1"

static byte_rbuf *g_ps2buf;
static struct ps2dec *g_ps2dec;

void
mouse_init(byte_rbuf *ps2buf, struct ps2dec *ps2dec)
{
    g_ps2buf = ps2buf;
    g_ps2dec = ps2dec;
}

void
print_firmware_config(void)
{
    printf(NAME_VERSION "\n");
    printf("config: cpu=%lu rows=%u cols=%u\n",
           (unsigned long)F_CPU, (unsigned)KB_ROWS, (unsigned)KB_COLS);
}

void
mouse_reset_all(void)
{
    if (g_ps2buf)
        rbuf_clear(g_ps2buf);
    if (g_ps2dec)
        ps2dec_init(g_ps2dec);
    ps2_reset();
}

void
mouse_usb(uint8_t buttons, int8_t dx, int8_t dy)
{
    usb_mouse(buttons, dx, dy, 0);
}
