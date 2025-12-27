#include "kevent.h"
#include "matrix.h"

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

int
main(void)
{
    /* no change yields no events */
    {
        struct matrix *mat  = matrix_make(2);
        kevent_rbuf *rb     = kevent_rbuf_make(8);
        struct cstate *cols = cstate_make(2);
        assert(cols);
        cols->value[0] = 0;
        cols->value[1] = 0;
        matrix_update(mat, cols, 2, rb);
        assert(kevent_rbuf_empty(rb));
        cstate_free(cols);
        kevent_rbuf_free(rb);
        matrix_free(mat);
    }

    /* single press then release with bounce */
    {
        struct matrix *mat  = matrix_make(1);
        kevent_rbuf *rb     = kevent_rbuf_make(8);
        struct cstate *idle = cstate_make(1);
        assert(idle);
        idle->value[0]           = 0x00;
        struct cstate *press_raw = cstate_make(1);
        assert(press_raw);
        press_raw->value[0] = 0x01;

        matrix_update(mat, idle, 1, rb);
        assert(kevent_rbuf_empty(rb));

        /* short bounce below threshold */
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, idle, 1, rb);
        assert(kevent_rbuf_empty(rb));

        /* 4 presses: 3 no events, then one press */
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        size_t len = matrix_update(mat, press_raw, 1, rb);
        assert(len == 1);
        kevent kv;
        assert(kevent_rbuf_pop(rb, &kv));
        assert(kevent_col(kv) == 0);
        assert(kevent_row(kv) == 0);
        assert(kevent_press(kv));
        assert(kevent_rbuf_empty(rb));

        /* hold: no repeats */
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        matrix_update(mat, press_raw, 1, rb);
        assert(kevent_rbuf_empty(rb));

        /* 4 releases: 3 no events, then one release */
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, idle, 1, rb);
        matrix_update(mat, idle, 1, rb);
        len = matrix_update(mat, idle, 1, rb);
        assert(len == 1);
        assert(kevent_rbuf_pop(rb, &kv));
        assert(!kevent_press(kv));
        assert(kevent_col(kv) == 0);
        assert(kevent_row(kv) == 0);
        assert(kevent_rbuf_empty(rb));

        cstate_free(idle);
        cstate_free(press_raw);
        kevent_rbuf_free(rb);
        matrix_free(mat);
    }

    puts("OK");
    return 0;
}
