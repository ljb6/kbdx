#pragma once

#include <stdbool.h>
#include <stdint.h>

/* A compact 2-byte argument payload for actions. */
typedef union action_arg {
    uint16_t u16;
    uint8_t u8[2];
} action_arg;

typedef void (*action_fn)(bool press, action_arg arg);
