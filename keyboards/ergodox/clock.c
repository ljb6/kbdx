#include "clock.h"

#include <avr/interrupt.h>
#include <avr/io.h>

/* 32-bit free-running timer built from Timer/Counter1 (16-bit) + overflow
 * counter. The timer runs at F_CPU / 64 to balance resolution and range. */
static volatile uint32_t timer1_overflows;

void
clock_init(void)
{
    timer1_overflows = 0;
    TCCR1A           = 0;
    TCCR1B           = 0;
    TCNT1            = 0;
    /* Enable overflow interrupt, prescaler = 64 (CS11|CS10). */
    TIMSK1 |= _BV(TOIE1);
    TCCR1B |= _BV(CS11) | _BV(CS10);
    sei();
}

ticks
clock_read(void)
{
    uint8_t sreg = SREG;
    cli();
    uint32_t ovf = timer1_overflows;
    uint16_t t   = TCNT1;
    SREG         = sreg;
    return (ovf << 16) | t;
}

ticks
clock_ticks_per_second(void)
{
    return F_CPU / 64;
}

ISR(TIMER1_OVF_vect)
{
    ++timer1_overflows;
}
