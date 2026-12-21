#pragma once

struct cstate;

/*
 * Scan the complete Atreus 42 matrix connected directly to the controller
 * (Teensy or Pro Micro).
 *
 * Fill the row_pins and col_pins arrays in both_hands.c with the port-bit
 * assignments for this board before flashing firmware.
 */
void both_hands_init(void);
void both_hands_scan(struct cstate *cst);
