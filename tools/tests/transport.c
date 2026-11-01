#include "ps2.h"
#include "error.h"
#include <avr/io.h>
#include <assert.h>
#include <unistd.h>
#ifdef TEST_TWI
#include "twi.h"
#include <util/twi.h>
#endif
volatile uint8_t SREG, UCSR1A, UCSR1B, UCSR1C, UBRR1H, UBRR1L;
volatile uint8_t DDRD, PORTD, UDR1, TWCR, TWSR, TWBR, TWDR;
static uint16_t now;
static int stall_twi;
uint16_t millis(void) {
    if (stall_twi) TWCR &= (uint8_t)~_BV(TWINT);
    else TWCR &= (uint8_t)~_BV(TWSTO);
    return now++;
}
void USART1_RX_vect(void);
static void receive(uint8_t status, uint8_t byte) {
    UCSR1A = status;
    UDR1 = byte;
    USART1_RX_vect();
}
int main(void) {
    alarm(5); /* Fail a stalled transport test instead of hanging the suite. */
    struct rbuf rb;
    struct ps2_byte storage[2];
    assert(rbuf_init(&rb, storage, 2, sizeof(storage[0])));
    kbdx_error_reset();
    ps2_init(&rb);
    receive(0, 0x08);
    receive(0, 1); /* Capacity is one byte: a stream byte is lost. */
    assert(kbdx_error_count(KBDX_ERROR_PS2_OVERFLOW) == 1);
    assert(ps2_ready());
    SREG = 0x80;
    assert(ps2_recover());
    assert(SREG == 0x80 && !ps2_ready());
    assert(!ps2_recover());

    const uint8_t faults[] = {_BV(FE1), _BV(UPE1), _BV(DOR1)};
    for (unsigned i = 0; i < sizeof(faults); ++i) {
        receive(faults[i], 0x99);
        assert(ps2_ready()); /* Recovery works even with an empty buffer. */
        assert(ps2_recover());
        assert(!ps2_ready());
    }
    assert(kbdx_error_count(KBDX_ERROR_PS2_TRANSPORT) == 3);
    receive(0, 0x08);
    uint16_t received;
    assert(ps2_read(&received) == 0x08);
    assert(!ps2_ready());
    receive(_BV(FE1), 0);
    ps2_reset();
    assert(!ps2_recover() && !ps2_ready());
#ifdef TEST_TWI
    kbdx_error_reset();
    TWSR = TW_START;
    assert(twi_start() == 0);
    stall_twi = 1;
    now = 65530; /* Timeout subtraction must work across clock wrap. */
    assert(twi_start() == 0xff);
    assert(kbdx_error_count(KBDX_ERROR_TWI_TIMEOUT) == 1);
    twi_stop();
    assert(TWCR == 0);
    assert(kbdx_error_count(KBDX_ERROR_TWI_TIMEOUT) == 2);
    stall_twi = 0;
    assert(twi_start() == 0);
#endif
    return 0;
}
