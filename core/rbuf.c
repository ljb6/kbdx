#include "rbuf.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static uint8_t
next_index(const struct rbuf *rb, uint8_t idx)
{
    /* Fast wrap using power-of-two mask */
    return (uint8_t)((idx + 1) & (rb->cap - 1));
}

bool
rbuf_init(struct rbuf *rb, void *storage, uint8_t cap, uint8_t size)
{
    if (!rb)
        return false;
    rb->head     = 0;
    rb->tail     = 0;
    rb->size     = size;
    rb->owns_buf = false;

    if (!storage || cap == 0 || (cap & (cap - 1)) != 0 || size == 0) {
        rb->cap = 0;
        rb->buf = NULL;
        return false;
    }

    rb->cap = cap;
    rb->buf = storage;
    return true;
}

struct rbuf *
rbuf_make(uint8_t cap, uint8_t size)
{
    /* require power-of-two capacity */
    if (cap == 0 || (cap & (cap - 1)) != 0 || size == 0)
        return NULL;

    struct rbuf *rb = malloc(sizeof(*rb));
    if (!rb)
        return NULL;

    rb->buf = malloc((size_t)cap * (size_t)size);
    if (!rb->buf) {
        free(rb);
        return NULL;
    }

    rb->cap      = cap;
    rb->head     = 0;
    rb->tail     = 0;
    rb->size     = size;
    rb->owns_buf = true;
    return rb;
}

void
rbuf_free(struct rbuf *rb)
{
    if (!rb)
        return;

    if (rb->owns_buf)
        free(rb->buf);

    free(rb);
}

void
rbuf_clear(struct rbuf *rb)
{
    rb->head = 0;
    rb->tail = 0;
}

bool
rbuf_empty(const struct rbuf *rb)
{
    return rb->head == rb->tail;
}

bool
rbuf_push(struct rbuf *rb, const void *elem)
{
    const uint8_t size = rb->size;
    uint8_t nhead      = next_index(rb, rb->head);
    bool full          = (rb->tail == nhead);
    if (full)
        return false;

    memcpy(rb->buf + ((size_t)rb->head * (size_t)size), elem, size);
    rb->head = nhead;
    return true;
}

bool
rbuf_pop(struct rbuf *rb, void *out)
{
    const uint8_t size = rb->size;
    if (rbuf_empty(rb))
        return false;

    if (out)
        memcpy(out, rb->buf + ((size_t)rb->tail * (size_t)size), size);

    rb->tail = next_index(rb, rb->tail);
    return true;
}
