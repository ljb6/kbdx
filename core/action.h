#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifndef BINDING_NAMES
#define BINDING_NAMES 1
#endif

/* A compact 2-byte argument payload for actions. */
typedef union action_arg {
    uint16_t u16;
    uint8_t u8[2];
} action_arg;

struct binder;
typedef void (*action_fn)(struct binder *bnd, bool press, action_arg arg);

struct action {
    action_fn fn;
    action_arg arg;
#if BINDING_NAMES
    const char *name;
#endif
};
