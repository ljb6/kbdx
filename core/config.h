#pragma once

#if __has_include(<kbdx.h>)
#include <kbdx.h>
#endif

#ifndef INTENT_RBUF_LEN
#define INTENT_RBUF_LEN 32
#endif
#ifndef KEVENT_RBUF_LEN
#define KEVENT_RBUF_LEN 8
#endif
#ifndef KEYMAP_LAYERS
#define KEYMAP_LAYERS 4
#endif
#ifndef KEYMAP_SIZE
#define KEYMAP_SIZE 128
#endif
