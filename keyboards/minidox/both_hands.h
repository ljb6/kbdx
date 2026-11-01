#pragma once

struct cstate;

/*
 * Scan the complete Minidox matrix connected directly to the Teensy.
 *
 * Fill the row_pins and col_pins arrays in both_hands.c with the port-bit
 * assignments for this board before flashing firmware.
 */
void both_hands_init(void);
void both_hands_scan(struct cstate *cst);
