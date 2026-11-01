#include "both_hands.h"
#include "keyboard.h"
#include "matrix.h"

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdbool.h>
#include <stdint.h>
#include <util/delay.h>

/* A pin is encoded as its AVR port letter in the high nibble and bit number
 * in the low nibble: PIN_B(0), PIN_D(4), etc. */
#define PIN_B(bit) ((uint8_t)(0xB0u | (bit)))
#define PIN_C(bit) ((uint8_t)(0xC0u | (bit)))
#define PIN_D(bit) ((uint8_t)(0xD0u | (bit)))
#define PIN_E(bit) ((uint8_t)(0xE0u | (bit)))
#define PIN_F(bit) ((uint8_t)(0xF0u | (bit)))
#define PIN_UNUSED 0xFFu

/*
 * Board wiring.  List rows top-to-bottom and columns left-to-right, matching
 * the coordinates in layout.scm.  The Minidox diodes are COL2ROW: a selected
 * row is driven low and a pressed switch pulls its column input low.
 */
static const uint8_t PROGMEM row_pins[KB_ROWS] = {
    PIN_C(7), PIN_C(6), PIN_D(6), PIN_D(7),
};

static const uint8_t PROGMEM col_pins[KB_COLS] = {
    PIN_B(5), PIN_F(6), PIN_F(7), PIN_B(6), PIN_B(4),
    PIN_D(0), PIN_B(3), PIN_B(1), PIN_B(0), PIN_F(5),
};

static bool
pin_valid(uint8_t pin)
{
    return (pin & 0x0Fu) < 8 &&
           ((pin & 0xF0u) == 0xB0u || (pin & 0xF0u) == 0xC0u ||
            (pin & 0xF0u) == 0xD0u || (pin & 0xF0u) == 0xE0u ||
            (pin & 0xF0u) == 0xF0u);
}

static void
set_ddr(uint8_t pin, bool output)
{
    uint8_t bit = pin & 0x0Fu;
    if (!pin_valid(pin))
        return;
    switch (pin & 0xF0u) {
    case 0xB0u: if (output) DDRB |= _BV(bit); else DDRB &= (uint8_t)~_BV(bit); break;
    case 0xC0u: if (output) DDRC |= _BV(bit); else DDRC &= (uint8_t)~_BV(bit); break;
    case 0xD0u: if (output) DDRD |= _BV(bit); else DDRD &= (uint8_t)~_BV(bit); break;
    case 0xE0u: if (output) DDRE |= _BV(bit); else DDRE &= (uint8_t)~_BV(bit); break;
    case 0xF0u: if (output) DDRF |= _BV(bit); else DDRF &= (uint8_t)~_BV(bit); break;
    }
}

static void
set_port(uint8_t pin, bool high)
{
    uint8_t bit = pin & 0x0Fu;
    if (!pin_valid(pin))
        return;
    switch (pin & 0xF0u) {
    case 0xB0u: if (high) PORTB |= _BV(bit); else PORTB &= (uint8_t)~_BV(bit); break;
    case 0xC0u: if (high) PORTC |= _BV(bit); else PORTC &= (uint8_t)~_BV(bit); break;
    case 0xD0u: if (high) PORTD |= _BV(bit); else PORTD &= (uint8_t)~_BV(bit); break;
    case 0xE0u: if (high) PORTE |= _BV(bit); else PORTE &= (uint8_t)~_BV(bit); break;
    case 0xF0u: if (high) PORTF |= _BV(bit); else PORTF &= (uint8_t)~_BV(bit); break;
    }
}

static bool
pin_low(uint8_t pin)
{
    uint8_t bit = pin & 0x0Fu;
    if (!pin_valid(pin))
        return false;
    switch (pin & 0xF0u) {
    case 0xB0u: return (PINB & _BV(bit)) == 0;
    case 0xC0u: return (PINC & _BV(bit)) == 0;
    case 0xD0u: return (PIND & _BV(bit)) == 0;
    case 0xE0u: return (PINE & _BV(bit)) == 0;
    case 0xF0u: return (PINF & _BV(bit)) == 0;
    }
    return false;
}

void
both_hands_init(void)
{
    for (uint8_t row = 0; row < KB_ROWS; ++row) {
        uint8_t pin = pgm_read_byte(&row_pins[row]);
        set_ddr(pin, false);
        set_port(pin, false);
    }
    for (uint8_t col = 0; col < KB_COLS; ++col) {
        uint8_t pin = pgm_read_byte(&col_pins[col]);
        set_ddr(pin, false);
        set_port(pin, true);
    }
}

void
both_hands_scan(struct cstate *cst)
{
    if (!cst)
        return;
    for (uint8_t col = 0; col < cst->ncols && col < KB_COLS; ++col) {
        cst->value[col] = 0;
    }
    for (uint8_t row = 0; row < KB_ROWS; ++row) {
        uint8_t row_pin = pgm_read_byte(&row_pins[row]);
        set_port(row_pin, false);
        set_ddr(row_pin, true);
        _delay_us(5);
        for (uint8_t col = 0; col < cst->ncols && col < KB_COLS; ++col) {
            if (pin_low(pgm_read_byte(&col_pins[col])))
                cst->value[col] |= (uint8_t)_BV(KB_ROWS - row - 1);
        }
        set_ddr(row_pin, false);
    }
}
