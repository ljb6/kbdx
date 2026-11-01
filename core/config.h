#pragma once

#if __has_include(<kbdx.h>)
#include <kbdx.h>
#endif

#ifndef INTENT_RBUF_LEN
#define INTENT_RBUF_LEN 16
#endif
#ifndef EDGE_RBUF_LEN
#define EDGE_RBUF_LEN 16
#endif
#ifndef KEYMAP_LAYERS
#define KEYMAP_LAYERS 4
#endif
#ifndef KEYMAP_SIZE
#define KEYMAP_SIZE 128
#endif
#ifndef BINDING_NAMES
#define BINDING_NAMES 1
#endif
#ifndef TAP_HOLD_COMPOSE_GRACE_MS
#define TAP_HOLD_COMPOSE_GRACE_MS 120
#endif
#ifndef TAP_HOLD_REPRESS_MS
#define TAP_HOLD_REPRESS_MS 100
#endif
#ifndef TAP_HOLD_INTERRUPT_GRACE_MS
#define TAP_HOLD_INTERRUPT_GRACE_MS 1
#endif
#ifndef TAP_HOLD_OPPOSITE_HAND_GRACE_MS
#define TAP_HOLD_OPPOSITE_HAND_GRACE_MS 100
#endif
