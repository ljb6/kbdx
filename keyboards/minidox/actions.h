#pragma once

#include "binder.h"
#include "info.h"
#include "trackpoint.h"

#include <stdint.h>

uint8_t action_mouse_buttons_current(void);
void action_release_all(void);
void action_mouse_send(int8_t dx, int8_t dy, bool scroll);
void print_firmware_config(void);
extern void action_mouse_button(struct binder *bnd, bool press, action_arg);
extern void action_mouse_scroll(struct binder *bnd, bool press, action_arg);
extern void action_mouse_reset(struct binder *bnd, bool press, action_arg);
extern void action_mouse_move(struct binder *bnd, bool press, action_arg);
extern void action_print_config(struct binder *bnd, bool press, action_arg);
extern void action_input_source_next(struct binder *bnd, bool press,
                                     action_arg);
extern void action_input_source_prev(struct binder *bnd, bool press,
                                     action_arg);
extern void action_mac_unicode_hex(struct binder *bnd, bool press, action_arg);
extern void action_shifted_key(struct binder *bnd, bool press, action_arg);
extern void action_bootloader(struct binder *bnd, bool press, action_arg);
bool apply_intent(struct binder *bnd, const struct intent *in);
void apply_intents(struct binder *bnd, intent_rbuf *intents);
