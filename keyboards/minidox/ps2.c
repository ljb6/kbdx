#include "ps2.h"
#include "now.h"
#include "error.h"

#include <avr/interrupt.h>
#include <avr/io.h>
#include <util/delay.h>

static struct rbuf *g_rbuf;
static volatile bool g_lost_bytes;

static void
usart1_power_on(void)
{
#ifdef PRR1
    PRR1 &= (uint8_t)~_BV(PRUSART1);
#endif
}

static void
usart1_on(void)
{
    /* Disable TX/RX while configuring. */
    UCSR1B = 0;

    /* Sync slave, odd parity, 1 stop, 8 data bits. */
    UCSR1C = _BV(UMSEL10) | _BV(UPM11) | _BV(UPM10) | _BV(UCSZ11) | _BV(UCSZ10);
    UCSR1A = 0;
    UBRR1H = 0;
    UBRR1L = 0;

    /* Enable RX with interrupt. */
    UCSR1B = _BV(RXEN1) | _BV(RXCIE1);
}

void
ps2_init(struct rbuf *rb)
{
    g_rbuf = rb;
    g_lost_bytes = false;
    if (g_rbuf)
        rbuf_clear(g_rbuf);

    cli();
    usart1_power_on();
    /* Release lines (idle-high): inputs, no pull-ups. */
    DDRD &= (uint8_t)~(_BV(2) | _BV(5));
    PORTD &= (uint8_t)~(_BV(2) | _BV(5));
    usart1_on();
    sei();
    _delay_ms(50);
}

void
ps2_reset(void)
{
    cli();
    UCSR1B = 0;
    g_lost_bytes = false;
    DDRD &= (uint8_t)~(_BV(2) | _BV(5));
    PORTD &= (uint8_t)~(_BV(2) | _BV(5));
    if (g_rbuf)
        rbuf_clear(g_rbuf);
    sei();

    _delay_ms(20);

    cli();
    usart1_power_on();
    usart1_on();
    sei();
    _delay_ms(50);
}

bool
ps2_ready(void)
{
    return g_rbuf && (g_lost_bytes || !rbuf_empty(g_rbuf));
}

bool
ps2_recover(void)
{
    uint8_t saved = SREG;
    cli();
    bool lost = g_lost_bytes;
    if (lost) {
        rbuf_clear(g_rbuf);
        g_lost_bytes = false;
    }
    SREG = saved;
    return lost;
}

uint8_t
ps2_read(uint16_t *received_ms)
{
    struct ps2_byte b = {0, 0};
    if (!g_rbuf || !rbuf_pop(g_rbuf, &b)) return 0;
    *received_ms = b.ms;
    return b.value;
}

ISR(USART1_RX_vect)
{
    /* Drop bytes with framing/parity errors; read clears the interrupt. */
    uint8_t status = UCSR1A & (_BV(FE1) | _BV(DOR1) | _BV(UPE1));
    uint8_t byte   = UDR1;
    if (status != 0) {
        kbdx_error_record(KBDX_ERROR_PS2_TRANSPORT);
        g_lost_bytes = true;
    } else if (g_rbuf && !g_lost_bytes) {
        struct ps2_byte received = {millis(), byte};
        if (!rbuf_push(g_rbuf, &received)) {
            kbdx_error_record(KBDX_ERROR_PS2_OVERFLOW);
            g_lost_bytes = true;
        }
    }
}
