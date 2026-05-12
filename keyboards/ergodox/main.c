#include "binder.h"
#include "clock.h"
#include "actions.h"
#include "kevent.h"
#include "led.h"
#include "matrix.h"
#include "ps2.h"
#include "ps2dec.h"
#include "rbuf.h"
#include "stats.h"
#include "usb.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/power.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <util/delay.h>
#define NAME_VERSION "kdbx 0.1"

// #define DEBUG_COLS
// #define DEBUG_KEYS

static int
usb_putchar(char c, FILE *stream)
{
    if (c == '\n')
        usb_putchar('\r', stream);
    return (int)usb_debug_putchar(c);
}

/* Low-level functions from board/twi/usb libs */
void board_setup(void);
uint8_t prepare_left();
uint8_t end_left();

static bool
decode_ps2_mouse(const struct ps2dec *dec, int8_t *dx, int8_t *dy)
{
    uint8_t hdr = ps2dec_hdr(dec);
    if ((hdr & 0x08u) == 0) {
        return false; /* invalid sync bit */
    }

    /* If packet overflowed, keep button state but drop movement. */
    if ((hdr & 0xC0u) != 0) {
        *dx = 0;
        *dy = 0;
        return true;
    }

    *dx = (int8_t)ps2dec_x(dec);
    /* PS/2 Y is opposite to USB HID relative Y. */
    *dy = (int8_t)(-((int8_t)ps2dec_y(dec)));
    return true;
}

int
main(void)
{
    clock_prescale_set(clock_div_1);
    led_init();
    clock_init();
    usb_init();
    while (!usb_configured())
        ;
    /* configure printf to use USB debug channel */
    fdevopen(&usb_putchar, NULL);

    /* configure hardware matrix scanner */
    board_setup();

    /* Wait for 2 secods util the USB hub in the between the teensy
     * and the track point */
    led_on(LED1);
    _delay_ms(500);
    led_on(LED2);
    _delay_ms(500);
    led_on(LED3);
    _delay_ms(500);
    led_off(LED1 | LED2);
    _delay_ms(500);
    printf(NAME_VERSION "\n");

    byte_rbuf *ps2buf   = byte_rbuf_make(8);
    kevent_rbuf *mevbuf = kevent_rbuf_make(8);
    intent_rbuf *intbuf = intent_rbuf_make(8);
    struct matrix *mat  = matrix_make(KB_COLS);
    struct binder *bnd  = binder_make();
    struct cstate *cols = cstate_make(KB_COLS);
    (void)mevbuf;
    (void)cols;
    (void)mat;
    (void)intbuf;
    (void)bnd;

    struct ps2dec dec;
    ps2_init(ps2buf);
    ps2dec_init(&dec);

    ticks last_stats    = 0;
    uint16_t scan_count = 0;
    uint16_t ps2_packets = 0;

    for (;;) {
        /* STEP 1. prepare cycle */
        ticks now = clock_read();
        ++scan_count;

        kevent_rbuf_clear(mevbuf);
        intent_rbuf_clear(intbuf);

        /* STEP 2. scan matrix and debounce */
        matrix_scan(cols);
#ifdef DEBUG_COLS
        for (uint8_t i = 0; i < cols->ncols; ++i) {
            printf("col[%u]=0x%02x\r\n", i, cols->value[i]);
        }
#endif
        matrix_update(mat, cols, KB_COLS, mevbuf);

        /* STEP 3. update binder with new debounced events */
        binder_update(bnd, mevbuf, intbuf);

        /* STEP 4. process intents from binder */
        bool keyboard_dirty = false;
        while (!intent_rbuf_empty(intbuf)) {
            struct intent in;
            if (!intent_rbuf_pop(intbuf, &in))
                break;
#ifdef DEBUG_KEYS
            if (in.kind == INTENT_KIND_KEY) {
                printf("key %s %u\r\n", in.press ? "down" : "up", in.v.keycode);
            }
#endif
            keyboard_dirty = apply_intent(bnd, &in) || keyboard_dirty;
        }
        if (keyboard_dirty)
            usb_keyboard_send();

        /* STEP 5. PS/2 feed (e.g., trackpoint) */
        while (ps2_ready()) {
            uint8_t b = ps2_read();
            if (ps2dec_feed(&dec, b)) {
                ++ps2_packets;
                int8_t dx = 0;
                int8_t dy = 0;
                if (decode_ps2_mouse(&dec, &dx, &dy)) {
                    usb_mouse(action_mouse_buttons_current(), -dx, -dy, 0);
                }
            }
        }

        /* STEP 6. display stats and goto (1) */
        if ((now - last_stats) >= clock_ticks_per_second()) {
            uint16_t heap       = stats_heap_used_bytes();
            uint16_t stack_free = stats_stack_free_bytes();
            printf("stats: heap=%uB stack_free=%uB scans=%u ps2_packets=%u\r\n",
                   heap, stack_free, scan_count, ps2_packets);
            last_stats = now;
            scan_count = 0;
            ps2_packets = 0;
        }
    }
}
