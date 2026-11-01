#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Tiny ring buffer with power-of-two capacity, storing fixed-size elements. */
struct rbuf {
    uint8_t cap;   /* elements, power-of-two */
    uint8_t head;  /* element index */
    uint8_t tail;  /* element index */
    uint8_t size;  /* element size */
    uint8_t *buf;  /* points to cap*elem_size bytes */
    bool owns_buf; /* whether buf was heap-allocated */
};

/* Initialize rbuf to use caller-provided storage (must be cap*size bytes). */
bool rbuf_init(struct rbuf *rb, void *storage, uint8_t cap, uint8_t size);

/* Allocate a new rbuf and backing storage. */
struct rbuf *rbuf_make(uint8_t cap, uint8_t size);
void rbuf_free(struct rbuf *rb);
void rbuf_clear(struct rbuf *rb);
bool rbuf_empty(const struct rbuf *rb);

/* Generic push/pop (copies elem size bytes). */
bool rbuf_push(struct rbuf *rb, const void *elem); /* returns false if full */
bool rbuf_pop(struct rbuf *rb, void *out);         /* returns false if empty */

/* Declare a stack-allocated typed rbuf with fixed (default) CAP. */
#define DECL_RBUF(name, T, CAP)                                                \
    struct name {                                                              \
        struct rbuf rb;                                                        \
        T buf[(CAP)];                                                          \
    };                                                                         \
    typedef struct name name;                                                  \
    /* allocate rbuf with a non-default CAP */                                 \
    static inline struct name *name##_make(uint8_t cap)                        \
    {                                                                          \
        return (struct name *)rbuf_make((uint8_t)cap, (uint8_t)sizeof(T));     \
    }                                                                          \
    static inline void name##_free(struct name *x)                             \
    {                                                                          \
        rbuf_free(&x->rb);                                                     \
    }                                                                          \
    static inline bool name##_init(struct name *x)                             \
    {                                                                          \
        return rbuf_init(&x->rb, x->buf, (uint8_t)(CAP), (uint8_t)sizeof(T));   \
    }                                                                          \
    static inline bool name##_push(struct name *x, const T *v)                 \
    {                                                                          \
        return rbuf_push(&x->rb, v);                                           \
    }                                                                          \
    static inline bool name##_pop(struct name *x, T *out)                      \
    {                                                                          \
        return rbuf_pop(&x->rb, out);                                          \
    }                                                                          \
    static inline uint8_t name##_cap(const struct name *x)                     \
    {                                                                          \
        return x ? x->rb.cap : 0;                                              \
    }                                                                          \
    static inline bool name##_empty(const struct name *x)                      \
    {                                                                          \
        return rbuf_empty(&x->rb);                                             \
    }                                                                          \
    static inline void name##_clear(struct name *x)                            \
    {                                                                          \
        rbuf_clear(&x->rb);                                                    \
    }

/* Typed byte helpers (common case). */
typedef struct rbuf byte_rbuf;

static inline byte_rbuf *
byte_rbuf_make(uint8_t cap)
{
    return rbuf_make(cap, 1);
}
static inline bool
byte_rbuf_push(byte_rbuf *rb, uint8_t v)
{
    return rbuf_push(rb, &v);
}
static inline bool
byte_rbuf_pop(byte_rbuf *rb, uint8_t *out)
{
    return rbuf_pop(rb, out);
}
