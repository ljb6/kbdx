#pragma once

#include <avr/io.h>
#include <stdint.h>

#define LED1 _BV(5)
#define LED2 _BV(6)
#define LED3 _BV(7)

void led_init(void);
void led_on(uint8_t mask);
void led_off(uint8_t mask);
