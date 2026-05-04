#pragma once

#include "binder.h"
#include "info.h"
#include "mouse.h"

#include <stdint.h>

uint8_t action_mouse_buttons_current(void);
extern void action_mouse_button(struct binder *bnd, bool press, action_arg);
extern void action_mouse_decoder_reset(struct binder *bnd, bool press, action_arg);
extern void action_print_config(struct binder *bnd, bool press, action_arg);
extern void action_input_source_next(struct binder *bnd, bool press, action_arg);
extern void action_input_source_prev(struct binder *bnd, bool press, action_arg);
extern void action_mac_unicode_hex(struct binder *bnd, bool press, action_arg);
extern void action_bootloader(struct binder *bnd, bool press, action_arg);
bool apply_intent(struct binder *bnd, const struct intent *in);
