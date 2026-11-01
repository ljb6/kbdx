#include "edge.h"
#include "matrix.h"
#include "error.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

int
main(void)
{
    /* The default buffer retains eight simultaneous presses and releases. */
    {
        struct matrix *mat = matrix_make(1);
        struct cstate *cols = cstate_make(1);
        edge_rbuf rb;
        assert(mat && cols);
        edge_rbuf_init(&rb);

        for (uint8_t phase = 0; phase < 2; ++phase) {
            cols->value[0] = phase == 0 ? 0xFFu : 0;
            for (uint8_t scan = 0; scan < 3; ++scan) {
                assert(matrix_update(mat, cols, 1, &rb) == 0);
                assert(edge_rbuf_empty(&rb));
            }
            assert(matrix_update(mat, cols, 1, &rb) == 8);
            for (uint8_t row = 0; row < 8; ++row) {
                edge e;
                assert(edge_rbuf_pop(&rb, &e));
                assert(edge_col(e) == 0);
                assert(edge_row(e) == row);
                assert(edge_press(e) == (phase == 0));
            }
            assert(edge_rbuf_empty(&rb));
            assert(matrix_update(mat, cols, 1, &rb) == 0);
        }

        cstate_free(cols);
        matrix_free(mat);
    }

    /* no change yields no events */
    {
        struct matrix *mat  = matrix_make(2);
        edge_rbuf *rb     = edge_rbuf_make(8);
        struct cstate *cols = cstate_make(2);
        assert(cols);
        cols->value[0] = 0;
        cols->value[1] = 0;
        matrix_update(mat, cols, 2, rb);
        assert(edge_rbuf_empty(rb));
        cstate_free(cols);
        edge_rbuf_free(rb);
        matrix_free(mat);
    }

    /* single press then release with bounce */
    {
        struct matrix *mat  = matrix_make(1);
        edge_rbuf *rb     = edge_rbuf_make(8);
        struct cstate *idle = cstate_make(1);
        assert(idle);
        idle->value[0]           = 0x00;
        struct cstate *press_raw = cstate_make(1);
        assert(press_raw);
        press_raw->value[0] = 0x01;

        matrix_update(mat, idle, 1, rb);
        assert(edge_rbuf_empty(rb));

        /* short bounce below threshold */
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, idle, 1, rb);
        assert(edge_rbuf_empty(rb));

        /* 4 presses: 3 no events, then one press */
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        size_t len = matrix_update(mat, press_raw, 1, rb);
        assert(len == 1);
        edge edge_event;
        assert(edge_rbuf_pop(rb, &edge_event));
        assert(edge_col(edge_event) == 0);
        assert(edge_row(edge_event) == 0);
        assert(edge_press(edge_event));
        assert(edge_rbuf_empty(rb));

        /* hold: no repeats */
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        assert(edge_rbuf_empty(rb));

        /* 4 releases: 3 no events, then one release */
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, idle, 1, rb);
        len = matrix_update(mat, idle, 1, rb);
        assert(len == 1);
        assert(edge_rbuf_pop(rb, &edge_event));
        assert(!edge_press(edge_event));
        assert(edge_col(edge_event) == 0);
        assert(edge_row(edge_event) == 0);
        assert(edge_rbuf_empty(rb));

        cstate_free(idle);
        cstate_free(press_raw);
        edge_rbuf_free(rb);
        matrix_free(mat);
    }

    /* simultaneous debounced release/press is emitted in matrix order */
    {
        struct matrix *mat  = matrix_make(6);
        edge_rbuf *rb     = edge_rbuf_make(8);
        struct cstate *cols = cstate_make(6);
        edge edge_event;
        assert(cols);

        memset(cols->value, 0, 6);
        cols->value[1] = (uint8_t)(1u << 2); /* A */
        for (uint8_t i = 0; i < 4; ++i)
            matrix_update(mat, cols, 6, rb);
        assert(edge_rbuf_pop(rb, &edge_event));
        assert(edge_col(edge_event) == 1);
        assert(edge_row(edge_event) == 2);
        assert(edge_press(edge_event));
        assert(edge_rbuf_empty(rb));

        cols->value[1] = 0;
        cols->value[5] = (uint8_t)(1u << 1); /* T */
        for (uint8_t i = 0; i < 4; ++i)
            matrix_update(mat, cols, 6, rb);

        assert(edge_rbuf_pop(rb, &edge_event));
        assert(edge_col(edge_event) == 1);
        assert(edge_row(edge_event) == 2);
        assert(!edge_press(edge_event));
        assert(edge_rbuf_pop(rb, &edge_event));
        assert(edge_col(edge_event) == 5);
        assert(edge_row(edge_event) == 1);
        assert(edge_press(edge_event));
        assert(edge_rbuf_empty(rb));

        cstate_free(cols);
        edge_rbuf_free(rb);
        matrix_free(mat);
    }

    /* Losing an edge is recorded for fatal handling after frame analysis. */
    {
        struct matrix *mat = matrix_make(1);
        struct cstate *cols = cstate_make(1);
        edge_rbuf *rb = edge_rbuf_make(2);
        assert(mat && cols && rb);
        kbdx_error_reset();
        cols->value[0] = 3;
        for (uint8_t scan = 0; scan < 4; ++scan)
            matrix_update(mat, cols, 1, rb);
        assert(kbdx_error_count(KBDX_ERROR_EDGE_OVERFLOW) == 1);
        assert(kbdx_error_is_fatal(KBDX_ERROR_EDGE_OVERFLOW));
        cstate_free(cols);
        edge_rbuf_free(rb);
        matrix_free(mat);
    }

    puts("OK");
    return 0;
}
