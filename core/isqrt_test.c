#include "isqrt.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>

/* The defining inequalities give a unique answer, independently of the
 * algorithm. Use 64-bit products: the upper result, 65536, squares to 2^32. */
static uint32_t
check(uint32_t n)
{
    uint32_t r = isqrt_ceil(n);
    assert(r <= UINT32_C(65536));
    if (n == 0)
        assert(r == 0);
    else {
        assert(r > 0);
        assert((uint64_t)(r - 1) * (r - 1) < n);
        assert((uint64_t)r * r >= n);
    }
    return r;
}

int
main(void)
{
    assert(check(0) == 0);
    assert(check(1) == 1);
    assert(check(2) == 2);
    assert(check(10) == 4);
    assert(check(UINT32_MAX - 1) == UINT32_C(65536));
    assert(check(UINT32_MAX) == UINT32_C(65536));

    /* Exhaust every uint16_t input, including the small-value corner cases. */
    for (uint32_t n = 0; n <= UINT16_MAX; ++n)
        check(n);

    /* Every representable perfect square and its immediate neighbors.
     * These exercise each place where the rounded result changes. */
    for (uint32_t r = 0; r <= UINT16_MAX; ++r) {
        uint32_t square = r * r;
        assert(check(square) == r);
        if (r > 1)
            assert(check(square - 1) == r);
        assert(check(square + 1) == r + 1);
    }

    /* Reproducible interior samples throughout the 32-bit input domain. */
    uint32_t state = UINT32_C(12345);
    for (uint32_t i = 0; i < UINT32_C(100000); ++i) {
        state = state * UINT32_C(1664525) + UINT32_C(1013904223);
        check(state);
    }
    puts(
        "OK: integer ceiling square root, square boundaries and 32-bit bounds");
    return 0;
}
