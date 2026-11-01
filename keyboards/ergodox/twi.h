#pragma once

#include <stdint.h>

#ifndef TWI_FREQ
#define TWI_FREQ 400000UL
#endif

void twi_init(void);
uint8_t twi_start(void);
uint8_t twi_write(uint8_t data);
uint8_t twi_read_ack(uint8_t *data);
uint8_t twi_read_nack(uint8_t *data);
void twi_stop(void);

uint8_t twi_write_regs(uint8_t addr7, uint8_t reg, const uint8_t *data,
                       uint8_t len);
uint8_t twi_write_reg8(uint8_t addr7, uint8_t reg, uint8_t value);
uint8_t twi_read_reg8(uint8_t addr7, uint8_t reg, uint8_t *value);
