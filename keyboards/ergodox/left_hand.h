#pragma once

#include <stdbool.h>
#include <stdint.h>

struct cstate;

void left_hand_reset(void);
uint8_t left_hand_init(void);
uint8_t left_hand_release(void);
bool left_hand_ready(void);
uint8_t left_hand_read_col(uint8_t col);
void left_hand_scan(struct cstate *cst);
void left_hand_print_config(void);
