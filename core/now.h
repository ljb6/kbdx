#pragma once

#include <stdint.h>

/* Platform-provided millisecond counter (wraps in uint16_t). */
uint16_t millis(void);

/* Test hook used by conformance adapters. */
void test_set_millis(uint16_t ms);
