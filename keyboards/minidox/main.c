#include "actions.h"
#include "binder.h"
#include "both_hands.h"
#include "clock.h"
#include "edge.h"
#include "error.h"
#include "info.h"
#include "keyboard.h"
#include "matrix.h"
#include "ps2.h"
#include "rbuf.h"
#include "stats.h"
#include "trackpoint.h"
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

/* Bring up the firmware without touching the hand-wired matrix.  This is a
 * USB/clock/stats smoke test; set to 1 once the GPIO wiring is ready to scan. */
#define ENABLE_MATRIX_SCAN 1

static int
usb_putchar(char c, FILE *stream)
{
    if (c == '\n')
        usb_putchar('\r', stream);
    return (int)usb_debug_putchar(c);
}

static void
usb_debug_write_P(const char *text)
{
    char c;
    while ((c = (char)pgm_read_byte(text++)) != '\0')
        (void)usb_debug_putchar((uint8_t)c);
    usb_debug_flush_output();
}

static void
usb_debug_newline(void)
{
    (void)usb_debug_putchar('\r');
    (void)usb_debug_putchar('\n');
    usb_debug_flush_output();
}

static void
print_firmware_version(void)
{
    printf_P(PSTR(NAME_VERSION "\n"));
}

void
kbdx_error_release_outputs(void)
{
    /* Keep USB and the clock running, but stop receiving new mouse input. */
    UCSR1B = 0;
    action_release_all();
}

_Noreturn void
kbdx_error_halt(void)
{
    usb_debug_flush_output();
    for (;;) {}
}

void
print_firmware_config(void)
{
    printf_P(PSTR("config: cpu=%lu rows=%u cols=%u\n"), (unsigned long)F_CPU,
             (unsigned)KB_ROWS, (unsigned)KB_COLS);
#if ENABLE_MATRIX_SCAN
    printf_P(PSTR("matrix: enabled\n"));
#else
    printf_P(PSTR("matrix: disabled\n"));
#endif
    printf_P(PSTR("trackpoint: ps2 enabled\n"));
}

void
matrix_scan(struct cstate *cst)
{
#if ENABLE_MATRIX_SCAN
    both_hands_scan(cst);
#else
    (void)cst;
#endif
}

static void
print_matrix_state(const struct cstate *cst)
{
    printf("matrix:");
    for (uint8_t col = 0; col < cst->ncols; ++col)
        printf(" %02x", cst->value[col]);
}

struct fixed_cstate {
    struct cstate cst;
    uint8_t value[KB_COLS];
};

/* Firmware state preallocated in .bss reduces stack pressure. Use
 * `make -C keyboards/ergodox size` to inspect the section table and track
 * the resulting RAM footprint. */
static struct rbuf g_ps2buf;
static struct ps2_byte g_ps2buf_storage[16];
static edge_rbuf g_edgebuf;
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
    clock_init();
    usb_init();
    while (!usb_configured())
        ;
    /* Bypass stdio for the first observable post-enumeration signal. */
    usb_debug_write_P(PSTR("minidox: direct USB debug ready\r\n"));
    /* configure printf to use USB debug channel */
    fdevopen(&usb_putchar, NULL);
    kbdx_error_reset();

    /* Matrix GPIO stays untouched in diagnostic mode. */
#if ENABLE_MATRIX_SCAN
    both_hands_init();
#endif

    /* Wait for 2 secods util the USB hub in the between the teensy
     * and the track point */
    print_firmware_version();
    print_firmware_config();
    usb_debug_flush_output();

    if (!rbuf_init(&g_ps2buf, g_ps2buf_storage,
                   sizeof(g_ps2buf_storage) / sizeof(g_ps2buf_storage[0]),
                   sizeof(struct ps2_byte)) ||
        !edge_rbuf_init(&g_edgebuf) || !intent_rbuf_init(&g_intbuf))
        kbdx_error_record(KBDX_ERROR_BUFFER_INIT);
    binder_reset(&g_bnd);
    if (!matrix_init(&g_matrix, g_matrix_debs, KB_COLS))
        kbdx_error_record(KBDX_ERROR_MATRIX_INIT);
    kbdx_error_service();

    ps2_init(&g_ps2buf);
    trackpoint_init(&g_trackpoint);
    trackpoint_reset(&g_trackpoint);
    reset_mouse_transport();

    ticks last_stats         = 0;
    uint16_t scan_count      = 0;
    uint16_t ps2_packets     = 0;
    uint16_t ps2_bad_packets = 0;

    for (;;) {
        /* STEP 1. prepare cycle */
        ticks now = clock_read();
        ++scan_count;

        edge_rbuf_clear(&g_edgebuf);
        intent_rbuf_clear(&g_intbuf);

        /* STEP 2. scan matrix and debounce */
        matrix_scan(&g_cols.cst);
#ifdef DEBUG_COLS
        for (uint8_t i = 0; i < g_cols.cst.ncols; ++i) {
            printf("col[%u]=0x%02x\r\n", i, g_cols.cst.value[i]);
        }
#endif
        matrix_update(&g_matrix, &g_cols.cst, KB_COLS, &g_edgebuf);

        /* STEP 3. update binder with new debounced events */
        binder_update(&g_bnd, &g_edgebuf, &g_intbuf);

        /* Report only after frame analysis; fatal loss blocks application. */
        kbdx_error_service();

        /* STEP 4. process intents from binder */
        apply_intents(&g_bnd, &g_intbuf);

        /* STEP 5. PS/2 feed (e.g., trackpoint) */
        while (ps2_ready()) {
            if (ps2_recover()) {
                trackpoint_resync(&g_trackpoint);
                continue;
            }
            uint16_t received_ms;
            uint8_t b = ps2_read(&received_ms);
            switch (trackpoint_ps2feed(&g_trackpoint, b)) {
                case TRACKPOINT_PS2_MORE:
                    break;
                case TRACKPOINT_PS2_REPORT: {
                    ++ps2_packets;
                    struct trackpoint_report report;
                    trackpoint_report_at(&g_trackpoint, received_ms, &report);
                    action_mouse_send(report.x, report.y, report.scroll);
                    while (trackpoint_drain(&g_trackpoint, &report)) {
                        action_mouse_send(report.x, report.y, report.scroll);
                    }
                    break;
                }
                case TRACKPOINT_PS2_BAD_PACKET:
                    ++ps2_bad_packets;
                    action_mouse_send(0, 0, 0);
                    break;
            }
        }

        trackpoint_expire(&g_trackpoint);
        kbdx_error_service();

        /* STEP 6. display stats and goto (1) */
        if ((now - last_stats) >= clock_ticks_per_second()) {
            print_matrix_state(&g_cols.cst);
            usb_debug_newline();
            last_stats      = now;
            scan_count      = 0;
            ps2_packets     = 0;
            ps2_bad_packets = 0;
        }
    }
}
