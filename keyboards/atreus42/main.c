#include "actions.h"
#include "binder.h"
#include "both_hands.h"
#include "clock.h"
#include "edge.h"
#include "error.h"
#include "info.h"
#include "keyboard.h"
#include "matrix.h"
#include "rbuf.h"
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

#define DEBUG_COLS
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
    /* Keep USB and the clock running; just release everything. */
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
 * `make -C keyboards/atreus42 size` to inspect the section table and track
 * the resulting RAM footprint. */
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

int
main(void)
{
    clock_prescale_set(clock_div_1);
    clock_init();
    usb_init();
    while (!usb_configured())
        ;
    /* Bypass stdio for the first observable post-enumeration signal. */
    usb_debug_write_P(PSTR("atreus42: direct USB debug ready\r\n"));
    /* configure printf to use USB debug channel */
    fdevopen(&usb_putchar, NULL);
    kbdx_error_reset();

    /* Matrix GPIO stays untouched in diagnostic mode. */
#if ENABLE_MATRIX_SCAN
    both_hands_init();
#endif

    print_firmware_version();
    print_firmware_config();
    usb_debug_flush_output();

    if (!edge_rbuf_init(&g_edgebuf) || !intent_rbuf_init(&g_intbuf))
        kbdx_error_record(KBDX_ERROR_BUFFER_INIT);
    binder_reset(&g_bnd);
    if (!matrix_init(&g_matrix, g_matrix_debs, KB_COLS))
        kbdx_error_record(KBDX_ERROR_MATRIX_INIT);
    kbdx_error_service();

    ticks last_stats         = 0;
    uint16_t scan_count      = 0;

    for (;;) {
        /* STEP 1. prepare cycle */
        ticks now = clock_read();
        ++scan_count;

        edge_rbuf_clear(&g_edgebuf);
        intent_rbuf_clear(&g_intbuf);

        /* STEP 2. scan matrix and debounce */
        matrix_scan(&g_cols.cst);
#ifdef DEBUG_COLS
        /* Print only on change: every scan would flood hid_listen. */
        static uint8_t last_cols[KB_COLS];
        for (uint8_t i = 0; i < g_cols.cst.ncols; ++i) {
            if (g_cols.cst.value[i] != last_cols[i]) {
                last_cols[i] = g_cols.cst.value[i];
                printf("col[%u]=0x%02x\n", i, last_cols[i]);
            }
        }
#endif
        matrix_update(&g_matrix, &g_cols.cst, KB_COLS, &g_edgebuf);

        /* STEP 3. update binder with new debounced events */
        binder_update(&g_bnd, &g_edgebuf, &g_intbuf);

        /* Report only after frame analysis; fatal loss blocks application. */
        kbdx_error_service();

        /* STEP 4. process intents from binder */
        apply_intents(&g_bnd, &g_intbuf);

        kbdx_error_service();

        /* STEP 5. display stats and goto (1) */
        if ((now - last_stats) >= clock_ticks_per_second()) {
            print_matrix_state(&g_cols.cst);
            usb_debug_newline();
            last_stats      = now;
            scan_count      = 0;
        }
    }
}
