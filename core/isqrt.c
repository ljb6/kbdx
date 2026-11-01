#include "isqrt.h"

/* Binary digit-by-digit square root, rounded upward.
 *
 * Build the floor root from its most significant bit toward its least
 * significant bit. If r is the root chosen so far and b is the next candidate
 * bit, accepting that bit increases the square by:
 *
 *     (r + b)^2 - r^2 = 2*r*b + b*b
 *
 * remainder holds n - r*r. To avoid multiplication, the loop stores 2*r*b in
 * root and b*b in bit. Thus root + bit is exactly the extra square we must
 * subtract to accept b. All operations fit in uint32_t.
 *
 * For the next candidate, b halves: root shifts right once and bit shifts
 * right twice. If we accepted b, adding bit after shifting root incorporates
 * that choice: 2*(r+b)*(b/2) = root/2 + bit.
 *
 * A 32-bit input has at most 16 root bits. Start with b=2^15, bit=2^30,
 * skipping candidate bits whose square already exceeds n. After the final
 * candidate (b=1), root is the ordinary floor root and remainder=n-root^2.
 * A nonzero remainder means n was not a perfect square, so add one for ceil.
 * For n=10, try b=2: accept a cost of 4, leaving remainder=6 and r=2.
 * Then try b=1: accept a cost of 5, leaving remainder=1 and r=3.
 * The floor root is 3; the nonzero remainder rounds the result up to 4.
 */
uint32_t
isqrt_ceil(uint32_t n)
{
    uint32_t remainder = n, root = 0, bit = UINT32_C(1) << 30;
    while (bit > remainder)
        bit >>= 2;
    while (bit) {
        if (remainder >= root + bit) {
            remainder -= root + bit;
            root = (root >> 1) + bit;
        } else
            root >>= 1;
        bit >>= 2;
    }
    return root + (remainder != 0);
}
