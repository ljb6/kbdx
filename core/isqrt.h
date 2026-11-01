#pragma once

#include <stdint.h>

/* Smallest r such that r*r >= n. Returns 0..65536 for any uint32_t input;
 * the result needs 32 bits because ceil(sqrt(UINT32_MAX)) is 65536.
 * Uses integer arithmetic only; no floating-point or math library is needed. */
uint32_t isqrt_ceil(uint32_t n);
