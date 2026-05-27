#pragma once

#include <stdint.h>

typedef uint32_t ticks;

void clock_init(void);
ticks clock_read(void);
ticks clock_ticks_per_second(void);
