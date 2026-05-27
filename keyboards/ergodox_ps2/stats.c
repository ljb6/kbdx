#include "stats.h"

#include <avr/io.h>
#include <stdlib.h>

extern char __heap_start;
extern char *__brkval;

uint16_t
stats_heap_used_bytes(void)
{
    char *brk = __brkval ? __brkval : &__heap_start;
    return (uint16_t)(brk - &__heap_start);
}

uint16_t
stats_stack_free_bytes(void)
{
    char marker;
    char *brk = __brkval ? __brkval : &__heap_start;
    return (uint16_t)(&marker - brk);
}
