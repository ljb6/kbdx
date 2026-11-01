#pragma once
#include <avr/io.h>
#define cli() (SREG &= 0x7fu)
#define sei() (SREG |= 0x80u)
#define ISR(vector) void vector(void)
