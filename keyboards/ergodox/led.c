#include "led.h"

#define LED_MASK (LED1 | LED2 | LED3)

void
led_init(void)
{
    DDRB |= LED_MASK;
}

void
led_on(uint8_t mask)
{
    PORTB |= LED_MASK & mask;
}

void
led_off(uint8_t mask)
{
    PORTB &= (uint8_t)~(LED_MASK & mask);
}
