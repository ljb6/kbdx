#include "helper.h"

#include <stdlib.h>

struct intent *
make_intent(void)
{
    return calloc(1, sizeof(struct intent));
}

void
free_intent(struct intent *in)
{
    free(in);
}

enum intent_kind
intent_kind_ref(const struct intent *in)
{
    return in ? in->kind : INTENT_KIND_NONE;
}

bool
intent_press_ref(const struct intent *in)
{
    return in ? in->press : false;
}

bool
intent_is_key(const struct intent *in)
{
    return in && in->kind == INTENT_KIND_KEY;
}

bool
kevent_rbuf_push_raw(struct kevent_rbuf *rb, uint8_t raw)
{
    kevent kv = kevent_from_raw(raw);
    return kevent_rbuf_push(rb, &kv);
}
