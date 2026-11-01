#include "error.h"

#include <stdio.h>
#include <stdlib.h>

#ifdef __AVR__
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#define ERROR_MESSAGE(text) PSTR(text)
#else
#define ERROR_MESSAGE(text) text
#endif

_Static_assert(KBDX_ERROR_COUNT <= 16, "error bitmap capacity exceeded");

static volatile uint8_t counts[KBDX_ERROR_COUNT];
static volatile uint16_t pending;
static uint16_t reported;

static uint8_t
lock_errors(void)
{
#ifdef __AVR__
    uint8_t saved = SREG;
    cli();
    return saved;
#else
    return 0;
#endif
}

static void
unlock_errors(uint8_t saved)
{
#ifdef __AVR__
    SREG = saved;
#else
    (void)saved;
#endif
}

void
kbdx_error_reset(void)
{
    uint8_t saved = lock_errors();
    for (unsigned i = 0; i < KBDX_ERROR_COUNT; ++i)
        counts[i] = 0;
    pending = reported = 0;
    unlock_errors(saved);
}

void
kbdx_error_record(enum kbdx_error error)
{
    if ((unsigned)error >= KBDX_ERROR_COUNT)
        return;
    uint8_t saved = lock_errors();
    if (counts[error] != UINT8_MAX)
        ++counts[error];
    pending |= (uint16_t)(1u << error);
    unlock_errors(saved);
}

uint8_t
kbdx_error_count(enum kbdx_error error)
{
    return (unsigned)error < KBDX_ERROR_COUNT ? counts[error] : 0;
}

bool
kbdx_error_is_fatal(enum kbdx_error error)
{
    return error >= KBDX_ERROR_EDGE_OVERFLOW &&
           error <= KBDX_ERROR_LEFT_HAND_INIT;
}

const char *
kbdx_error_message(enum kbdx_error error)
{
    switch (error) {
        case KBDX_ERROR_EDGE_OVERFLOW:
            return ERROR_MESSAGE("edge buffer overflow");
        case KBDX_ERROR_INTENT_OVERFLOW:
            return ERROR_MESSAGE("intent buffer overflow");
        case KBDX_ERROR_BUFFER_INIT:
            return ERROR_MESSAGE("buffer initialization failed");
        case KBDX_ERROR_MATRIX_INIT:
            return ERROR_MESSAGE("matrix initialization failed");
        case KBDX_ERROR_LEFT_HAND_INIT:
            return ERROR_MESSAGE("left hand initialization failed");
        case KBDX_ERROR_LEFT_HAND_IO:
            return ERROR_MESSAGE("left hand I/O failed");
        case KBDX_ERROR_TWI_TIMEOUT:
            return ERROR_MESSAGE("TWI timeout");
        case KBDX_ERROR_PS2_OVERFLOW:
            return ERROR_MESSAGE("PS/2 receive buffer overflow");
        case KBDX_ERROR_PS2_TRANSPORT:
            return ERROR_MESSAGE("PS/2 framing/parity/overrun error");
        case KBDX_ERROR_PS2_PACKET:
            return ERROR_MESSAGE("invalid PS/2 packet");
        case KBDX_ERROR_USB_SEND:
            return ERROR_MESSAGE("USB report send failed");
        default:
            return ERROR_MESSAGE("unknown error");
    }
}

__attribute__((weak)) void
kbdx_error_report(enum kbdx_error error, uint8_t count)
{
#ifdef __AVR__
    printf_P(PSTR("error: code=%u count=%u "), (unsigned)error,
             (unsigned)count);
    const char *message = kbdx_error_message(error);
    char c;
    while ((c = (char)pgm_read_byte(message++)) != '\0')
        putchar(c);
    printf_P(kbdx_error_is_fatal(error) ? PSTR(" [fatal]\n")
                                      : PSTR(" [recoverable]\n"));
#else
    fprintf(stderr, "error: code=%u count=%u %s [%s]\n", (unsigned)error,
            (unsigned)count, kbdx_error_message(error),
            kbdx_error_is_fatal(error) ? "fatal" : "recoverable");
#endif
}

__attribute__((weak)) void
kbdx_error_release_outputs(void)
{
}

__attribute__((weak)) _Noreturn void
kbdx_error_halt(void)
{
#ifdef __AVR__
    for (;;) {}
#else
    abort();
#endif
}

void
kbdx_error_service(void)
{
    uint8_t snapshot[KBDX_ERROR_COUNT];
    uint8_t saved = lock_errors();
    uint16_t events = pending;
    pending = 0;
    for (unsigned i = 0; i < KBDX_ERROR_COUNT; ++i)
        snapshot[i] = counts[i];
    unlock_errors(saved);

    /* A fatal error must release the host's state before any debug output
     * can block, and before a partial frame can be applied. */
    for (unsigned i = 0; i < KBDX_ERROR_COUNT; ++i) {
        if ((events & (1u << i)) && kbdx_error_is_fatal(i)) {
            kbdx_error_release_outputs();
            kbdx_error_report(i, snapshot[i]);
            kbdx_error_halt();
        }
    }
    for (unsigned i = 0; i < KBDX_ERROR_COUNT; ++i) {
        uint16_t bit = (uint16_t)(1u << i);
        if (!(events & bit))
            continue;
        /* Report the first observed failure and powers of two afterward.
         * Persistent faults keep their counters without flooding USB debug. */
        uint8_t count = snapshot[i];
        if (!(reported & bit) || (count && !(count & (count - 1))))
            kbdx_error_report(i, count);
        reported |= bit;
    }
}
