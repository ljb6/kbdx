#pragma once

#include <stdint.h>

uint8_t mcp23018_matrix_init(void);
uint8_t mcp23018_matrix_release_columns(void);
uint8_t mcp23018_matrix_read_column(uint8_t col, uint8_t *rows);
