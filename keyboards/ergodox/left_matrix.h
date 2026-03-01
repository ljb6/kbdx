#pragma once

#include <stdbool.h>
#include <stdint.h>

struct cstate;

void left_matrix_reset(void);
uint8_t left_matrix_prepare(void);
uint8_t left_matrix_release(void);
bool left_matrix_ready(void);
uint8_t left_matrix_read_col(uint8_t col);
void left_matrix_scan(struct cstate *cst);
