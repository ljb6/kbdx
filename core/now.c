#include "now.h"

#include <stdint.h>

static uint16_t fake_ms;

uint16_t
millis(void)
{
    return fake_ms;
}

void
test_set_millis(uint16_t ms)
{
    fake_ms = ms;
}
