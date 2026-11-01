#pragma once
#include <stdint.h>
#define _BV(bit) (1u << (bit))
extern volatile uint8_t SREG, UCSR1A, UCSR1B, UCSR1C, UBRR1H, UBRR1L;
extern volatile uint8_t DDRD, PORTD, UDR1, TWCR, TWSR, TWBR, TWDR;
enum { UMSEL10=6, UPM11=5, UPM10=4, UCSZ11=2, UCSZ10=1,
       RXEN1=4, RXCIE1=7, FE1=4, DOR1=3, UPE1=2,
       TWINT=7, TWEN=2, TWSTA=5, TWEA=6, TWSTO=4, TWPS1=1, TWPS0=0 };
