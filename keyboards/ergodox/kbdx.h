#pragma once

#ifdef __AVR__
#define BINDING_NAMES 0
#include <avr/pgmspace.h>
#define KEYMAP_STORAGE PROGMEM
#define storage_ptr(T, X) ((T)pgm_read_ptr((const void *)(X)))
#define storage_read(DST, SRC, SIZE) memcpy_P((DST), (SRC), (SIZE))
#endif

#include "keyboard.h"
