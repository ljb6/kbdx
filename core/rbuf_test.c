#include "rbuf.h"

#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static inline __attribute__((unused)) struct u32q *u32q_make(uint8_t cap);
static inline __attribute__((unused)) void u32q_free(struct u32q *rb);
static inline __attribute__((unused)) uint8_t u32q_cap(const struct u32q *rb);
DECL_RBUF(u32q, uint32_t, 8)

static void
test_u8(void)
{
    struct rbuf *rb = rbuf_make(8, 1);
    assert(rb != NULL);
    assert(rbuf_empty(rb));

    uint8_t v = 123;
    assert(rbuf_push(rb, &v));
    assert(!rbuf_empty(rb));
    uint8_t out = 0;
    assert(rbuf_pop(rb, &out));
    assert(out == 123);
    assert(rbuf_empty(rb));

    for (uint8_t i = 0; i < 7; i++) {
        uint8_t x = i;
        assert(rbuf_push(rb, &x));
    }
    uint8_t x99 = 99;
    assert(!rbuf_push(rb, &x99));
    for (uint8_t i = 0; i < 7; i++) {
        uint8_t x = 0;
        assert(rbuf_pop(rb, &x));
        assert(x == i);
    }
    assert(rbuf_empty(rb));
    rbuf_free(rb);
}

static void
test_u16(void)
{
    const uint8_t sz = (uint8_t)sizeof(uint16_t);
    struct rbuf *rb  = rbuf_make(8, sz);
    assert(rb != NULL);
    for (uint16_t i = 0; i < 7; i++) {
        uint16_t x = (uint16_t)(i * 257u);
        assert(rbuf_push(rb, &x));
    }
    uint16_t xfail = 0xBEEFu;
    assert(!rbuf_push(rb, &xfail));
    for (uint16_t i = 0; i < 7; i++) {
        uint16_t x = 0;
        assert(rbuf_pop(rb, &x));
        assert(x == (uint16_t)(i * 257u));
    }
    assert(rbuf_empty(rb));
    rbuf_free(rb);
}

struct triple {
    uint8_t a, b, c;
};

static void
test_struct3(void)
{
    const uint8_t sz = (uint8_t)sizeof(struct triple);
    struct rbuf *rb  = rbuf_make(8, sz);
    assert(rb != NULL);
    for (uint8_t i = 0; i < 7; i++) {
        struct triple t = {i, (uint8_t)(i + 1), (uint8_t)(i + 2)};
        assert(rbuf_push(rb, &t));
    }
    struct triple tfail = {9, 9, 9};
    assert(!rbuf_push(rb, &tfail));
    for (uint8_t i = 0; i < 7; i++) {
        struct triple t = {0, 0, 0};
        assert(rbuf_pop(rb, &t));
        assert(t.a == i && t.b == (uint8_t)(i + 1) && t.c == (uint8_t)(i + 2));
    }
    assert(rbuf_empty(rb));
    rbuf_free(rb);
}

static void
test_init_macro(void)
{
    struct u32q q;
    u32q_init(&q);
    u32q_clear(&q);
    for (uint32_t i = 0; i < 7; ++i) {
        uint32_t v = i ^ 0xA5A5A5A5u;
        assert(u32q_push(&q, &v));
    }
    uint32_t vfail = 0;
    assert(!u32q_push(&q, &vfail));
    for (uint32_t i = 0; i < 7; ++i) {
        uint32_t out = 0;
        assert(u32q_pop(&q, &out));
        assert(out == (i ^ 0xA5A5A5A5u));
    }
    assert(u32q_empty(&q));
}

int
main(void)
{
    assert(rbuf_make(0, 1) == NULL);
    assert(rbuf_make(3, 1) == NULL); /* not power-of-two */
    assert(rbuf_make(8, 0) == NULL);

    test_u8();
    test_u16();
    test_struct3();
    test_init_macro();

    puts("OK");
    return 0;
}
