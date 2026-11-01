#pragma once

#include <stdbool.h>
#include <stdint.h>

enum kbdx_error {
    KBDX_ERROR_EDGE_OVERFLOW,
    KBDX_ERROR_INTENT_OVERFLOW,
    KBDX_ERROR_BUFFER_INIT,
    KBDX_ERROR_MATRIX_INIT,
    KBDX_ERROR_LEFT_HAND_INIT,
    KBDX_ERROR_LEFT_HAND_IO,
    KBDX_ERROR_TWI_TIMEOUT,
    KBDX_ERROR_PS2_OVERFLOW,
    KBDX_ERROR_PS2_TRANSPORT,
    KBDX_ERROR_PS2_PACKET,
    KBDX_ERROR_USB_SEND,
    KBDX_ERROR_COUNT,
};

/* Recording is safe in an ISR: no logging, output, or panic occurs here.
 * Counters saturate at 255. Service errors from the main loop at a phase
 * boundary, before applying a potentially incomplete keyboard frame. */
void kbdx_error_reset(void);
void kbdx_error_record(enum kbdx_error error);
uint8_t kbdx_error_count(enum kbdx_error error);
bool kbdx_error_is_fatal(enum kbdx_error error);
void kbdx_error_service(void);

/* The message is in program memory on AVR, ordinary memory on the host. */
const char *kbdx_error_message(enum kbdx_error error);

/* Hooks: the common service releases outputs, reports the fatal error, then
 * halts. Boards override release/halt; host tests can override all three. */
void kbdx_error_report(enum kbdx_error error, uint8_t count);
void kbdx_error_release_outputs(void);
_Noreturn void kbdx_error_halt(void);
