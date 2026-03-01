#include "left_matrix.h"
#include "matrix.h"
#include "mcp23018_matrix.h"
#include "twi.h"

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdbool.h>
#include <stdint.h>
#include <util/delay.h>

#define NROWS 6
static const uint8_t PROGMEM row_pins[NROWS] = {0xF7, 0xF6, 0xF5,
                                                0xF4, 0xF1, 0xF0};

#define NCOLS 14
static const uint8_t PROGMEM col_pins[NCOLS / 2] = {0xB0, 0xB1, 0xB2, 0xB3,
                                                    0xD4, 0xD3, 0xC6};

static const uint8_t PROGMEM unused_pins[] = {0xC7, 0xD7, 0xD5,
                                              0xD2, 0xE6, 0xB4};

uint8_t prepare_left(void);
uint8_t end_left(void);
uint8_t read_col(uint8_t col);

static inline void
set_ddr(uint8_t pin)
{
    uint8_t p = pin & 0x0Fu;
    switch (pin & 0xF0u) {
        case 0xB0:
            DDRB |= _BV(p);
            break;
        case 0xC0:
            DDRC |= _BV(p);
            break;
        case 0xD0:
            DDRD |= _BV(p);
            break;
        case 0xE0:
            DDRE |= _BV(p);
            break;
        case 0xF0:
            DDRF |= _BV(p);
            break;
        default:
            break;
    }
    _delay_us(1);
}

static inline void
clr_ddr(uint8_t pin)
{
    uint8_t p = pin & 0x0Fu;
    switch (pin & 0xF0u) {
        case 0xB0:
            DDRB &= (uint8_t)~_BV(p);
            break;
        case 0xC0:
            DDRC &= (uint8_t)~_BV(p);
            break;
        case 0xD0:
            DDRD &= (uint8_t)~_BV(p);
            break;
        case 0xE0:
            DDRE &= (uint8_t)~_BV(p);
            break;
        case 0xF0:
            DDRF &= (uint8_t)~_BV(p);
            break;
        default:
            break;
    }
    _delay_us(1);
}

static inline void
set_port(uint8_t pin)
{
    uint8_t p = pin & 0x0Fu;
    switch (pin & 0xF0u) {
        case 0xB0:
            PORTB |= _BV(p);
            break;
        case 0xC0:
            PORTC |= _BV(p);
            break;
        case 0xD0:
            PORTD |= _BV(p);
            break;
        case 0xE0:
            PORTE |= _BV(p);
            break;
        case 0xF0:
            PORTF |= _BV(p);
            break;
        default:
            break;
    }
    _delay_us(1);
}

static inline void
clr_port(uint8_t pin)
{
    uint8_t p = pin & 0x0Fu;
    switch (pin & 0xF0u) {
        case 0xB0:
            PORTB &= (uint8_t)~_BV(p);
            break;
        case 0xC0:
            PORTC &= (uint8_t)~_BV(p);
            break;
        case 0xD0:
            PORTD &= (uint8_t)~_BV(p);
            break;
        case 0xE0:
            PORTE &= (uint8_t)~_BV(p);
            break;
        case 0xF0:
            PORTF &= (uint8_t)~_BV(p);
            break;
        default:
            break;
    }
    _delay_us(1);
}

static inline bool
rd_pin(uint8_t pin)
{
    uint8_t p = pin & 0x0Fu;
    switch (pin & 0xF0u) {
        case 0xB0:
            return (PINB & _BV(p)) == 0;
        case 0xC0:
            return (PINC & _BV(p)) == 0;
        case 0xD0:
            return (PIND & _BV(p)) == 0;
        case 0xE0:
            return (PINE & _BV(p)) == 0;
        case 0xF0:
            return (PINF & _BV(p)) == 0;
        default:
            return false;
    }
}

void
board_setup(void)
{
    /* Init I2C expander on the left half. */
    twi_init();
    left_matrix_reset();

    /* Rows as inputs with pull-ups, right-half columns as inputs (hi-Z). */
    for (uint8_t i = 0; i < NROWS; ++i) {
        clr_ddr(pgm_read_byte(&row_pins[i]));
        set_port(pgm_read_byte(&row_pins[i]));
    }
    for (uint8_t i = 0; i < NCOLS / 2; ++i) {
        clr_ddr(pgm_read_byte(&col_pins[i]));
        clr_port(pgm_read_byte(&col_pins[i]));
    }
    for (uint8_t i = 0; i < sizeof unused_pins; ++i) {
        clr_ddr(pgm_read_byte(&unused_pins[i]));
        set_port(pgm_read_byte(&unused_pins[i]));
    }

    (void)prepare_left();
}

uint8_t
prepare_left(void)
{
    return left_matrix_prepare();
}

uint8_t
end_left(void)
{
    return left_matrix_release();
}

static uint8_t
read_right(uint8_t col)
{
    if (col < 7 || col >= NCOLS)
        return 0;

    uint8_t data = 0;
    set_ddr(pgm_read_byte(&col_pins[col - 7]));
    for (uint8_t row = 0; row < NROWS; ++row) {
        _delay_us(5);
        if (rd_pin(pgm_read_byte(&row_pins[row])))
            data |= (uint8_t)(1u << (NROWS - row - 1));
    }
    clr_ddr(pgm_read_byte(&col_pins[col - 7]));
    return data;
}

uint8_t
read_col(uint8_t col)
{
    if (col >= NCOLS)
        return 0;
    if (col < 7)
        return left_matrix_read_col(col);
    return read_right(col);
}

void
matrix_scan(struct cstate *cst)
{
    if (!cst)
        return;
    left_matrix_scan(cst);
    for (uint8_t c = 7; c < cst->ncols; ++c) {
        cst->value[c] = read_right(c);
#ifdef DEBUG
        if (cst->value[c]) {
            printf("col %u = 0x%02x\r\n", c, cst->value[c]);
        }
#endif
    }
}
