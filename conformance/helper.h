#pragma once

#include "../core/intent.h"
#include "../core/kevent.h"

#include <stdbool.h>
#include <stdint.h>

struct intent *make_intent(void);
void free_intent(struct intent *in);
enum intent_kind intent_kind_ref(const struct intent *in);
bool intent_press_ref(const struct intent *in);
bool intent_is_key(const struct intent *in);
bool kevent_rbuf_push_raw(struct kevent_rbuf *rb, uint8_t raw);
