#include "actions.h"
#include "binder.h"
#include "clock.h"
#include "keyboard.h"
#include "info.h"
#include "kevent.h"
#include "led.h"
#include "left_hand.h"
#include "matrix.h"
#include "ps2mouse.h"
#include "ps2.h"
#include "rbuf.h"
#include "right_hand.h"
#include "stats.h"
#include "usb.h"
#include "version.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/power.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <util/delay.h>
#define NAME_VERSION "kbdx " KBDX_VERSION

// #define DEBUG_COLS
// #define DEBUG_KEYS

static int
usb_putchar(char c, FILE *stream)
{
    if (c == '\n')
        usb_putchar('\r', stream);
    return (int)usb_debug_putchar(c);
}

static void
print_firmware_version(void)
{
    printf_P(PSTR(NAME_VERSION "\n"));
}

static void
print_panic_msg_P(const char *msg)
{
    printf_P(PSTR("panic: "));
    if (msg) {
        char c;
        while ((c = (char)pgm_read_byte(msg++)) != '\0')
            putchar(c);
    } else {
        printf_P(PSTR("unknown"));
    }
    printf_P(PSTR("\r\n"));
}

void
firmware_panic(const char *msg)
{
    print_panic_msg_P(msg);
    for (;;) {
        led_on(LED1 | LED3);
        led_off(LED2);
        _delay_ms(150);
        led_off(LED1 | LED3);
        led_on(LED2);
        _delay_ms(150);
    }
}

void
print_firmware_config(void)
{
    struct ps2mouse_config mouse_cfg;

    printf_P(PSTR("config: cpu=%lu rows=%u cols=%u\n"), (unsigned long)F_CPU,
             (unsigned)KB_ROWS, (unsigned)KB_COLS);
    left_hand_print_config();
    right_hand_print_config();
    ps2mouse_config(&g_ps2mouse, &mouse_cfg);
    printf_P(PSTR("mouse: ps2 smoothing=%u deadzone=%d keep=%u out_div=%u\n"),
             (unsigned)mouse_cfg.smooth_level, (int)mouse_cfg.deadzone,
             (unsigned)mouse_cfg.keep, (unsigned)mouse_cfg.out_div);
}

void
matrix_scan(struct cstate *cst)
{
    if (!cst)
        return;
    left_hand_scan(cst);
    right_hand_scan(cst);
}

struct fixed_cstate {
    struct cstate cst;
    uint8_t value[KB_COLS];
};

/* Firmware state preallocated in .bss reduces stack pressure. Use
 * `make -C keyboards/ergodox_ps2 size` to inspect the section table and track the
 * resulting RAM footprint. */
static byte_rbuf g_ps2buf;
static uint8_t g_ps2buf_storage[8];
static kevent_rbuf g_mevbuf;
static intent_rbuf g_intbuf;
static struct binder g_bnd;
static struct debouncer g_matrix_debs[KB_COLS];
static struct matrix g_matrix;
static struct fixed_cstate g_cols = {
    .cst =
        {
            .ncols = KB_COLS,
        },
};

void
reset_mouse_transport(void)
{
    rbuf_clear(&g_ps2buf);
    ps2_reset();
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
    (void)left_hand_init();
    right_hand_init();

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
    print_firmware_version();

    (void)rbuf_init(&g_ps2buf, g_ps2buf_storage, sizeof(g_ps2buf_storage), 1);
    kevent_rbuf_init(&g_mevbuf);
    intent_rbuf_init(&g_intbuf);
    binder_reset(&g_bnd);
    (void)matrix_init(&g_matrix, g_matrix_debs, KB_COLS);

    ps2_init(&g_ps2buf);
    ps2mouse_init(&g_ps2mouse);
    ps2mouse_reset(&g_ps2mouse);
    reset_mouse_transport();

    ticks last_stats     = 0;
    uint16_t scan_count  = 0;
    uint16_t ps2_packets = 0;
    uint16_t ps2_bad_packets = 0;

    for (;;) {
        /* STEP 1. prepare cycle */
        ticks now = clock_read();
        ++scan_count;

        kevent_rbuf_clear(&g_mevbuf);
        intent_rbuf_clear(&g_intbuf);

        /* STEP 2. scan matrix and debounce */
        matrix_scan(&g_cols.cst);
#ifdef DEBUG_COLS
        for (uint8_t i = 0; i < g_cols.cst.ncols; ++i) {
            printf("col[%u]=0x%02x\r\n", i, g_cols.cst.value[i]);
        }
#endif
        matrix_update(&g_matrix, &g_cols.cst, KB_COLS, &g_mevbuf);

        /* STEP 3. update binder with new debounced events */
        binder_update(&g_bnd, &g_mevbuf, &g_intbuf);

        /* STEP 4. process intents from binder */
        bool keyboard_dirty = false;
        while (!intent_rbuf_empty(&g_intbuf)) {
            struct intent in;
            if (!intent_rbuf_pop(&g_intbuf, &in))
                break;
#ifdef DEBUG_KEYS
            if (in.kind == INTENT_KIND_KEY) {
                printf("key %s %u\r\n", in.press ? "down" : "up", in.v.keycode);
            }
#endif
            keyboard_dirty = apply_intent(&g_bnd, &in) || keyboard_dirty;
        }
        if (keyboard_dirty)
            usb_keyboard_send();

        /* STEP 5. PS/2 feed (e.g., trackpoint) */
        while (ps2_ready()) {
            uint8_t b = ps2_read();
            switch (ps2mouse_feed(&g_ps2mouse, b)) {
                case PS2MOUSE_MORE:
                    break;
                case PS2MOUSE_REPORT: {
                    ++ps2_packets;
                    struct ps2mouse_report report;
                    ps2mouse_report(&g_ps2mouse, &report);
                    if (report.scroll) {
                        usb_mouse(action_mouse_buttons_current(), 0, 0,
                                  report.y);
                    } else {
                        usb_mouse(action_mouse_buttons_current(), report.x,
                                  report.y, 0);
                    }
                    break;
                }
                case PS2MOUSE_BAD_PACKET:
                    ++ps2_bad_packets;
                    usb_mouse(action_mouse_buttons_current(), 0, 0, 0);
                    break;
            }
        }

        /* STEP 6. display stats and goto (1) */
        if ((now - last_stats) >= clock_ticks_per_second()) {
            uint16_t heap       = stats_heap_used_bytes();
            uint16_t stack_free = stats_stack_free_bytes();
            printf("stats: heap=%uB stack_free=%uB scans=%u ps2_packets=%u ps2_bad=%u\r\n",
                   heap, stack_free, scan_count, ps2_packets, ps2_bad_packets);
            last_stats = now;
            scan_count = 0;
            ps2_packets = 0;
            ps2_bad_packets = 0;
        }
    }
}
