#pragma once

#include "binder.h"
#include "info.h"

#include <stdint.h>

void action_release_all(void);
void print_firmware_config(void);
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
