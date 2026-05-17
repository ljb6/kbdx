#pragma once

#include "keyboard.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#define KEYMAP_STORAGE PROGMEM
#define storage_ptr(T, X) ((T)pgm_read_ptr((const void *)(X)))
#define storage_read(DST, SRC, SIZE) memcpy_P((DST), (SRC), (SIZE))
#endif
