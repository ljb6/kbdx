#pragma once

#include <stdbool.h>
#include <stdint.h>

int8_t usb_keyboard_send(void);
uint8_t usb_mouse(uint8_t btns, int8_t dx, int8_t dy, bool wheel);

extern uint8_t keyboard_modifier_keys;
extern uint8_t keyboard_keys[6];
extern volatile uint8_t keyboard_leds;

static inline uint8_t
keyboard_modifier_keys_current(void)
{
    return keyboard_modifier_keys;
}

static inline void
keyboard_modifier_keys_set(uint8_t value)
{
    keyboard_modifier_keys = value;
}
