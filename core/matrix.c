#include "edge.h"
#include "matrix.h"
#include "error.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

/* -----------------------------------------------------------------------------
 * Hardware matrix
 * -------------------------------------------------------------------------- */

struct cstate *
cstate_make(uint8_t ncols)
{
    size_t size        = sizeof(struct cstate) + ncols;
    struct cstate *cst = malloc(size);
    if (!cst)
        return NULL;
    cst->ncols = ncols;
    memset(cst->value, 0, ncols);
    return cst;
}

void
cstate_free(struct cstate *cst)
{
    free(cst);
}

__attribute__((weak)) void
matrix_scan(struct cstate *cst)
{
    if (!cst)
        return;
    memset(cst->value, 0, cst->ncols);
}

/* -----------------------------------------------------------------------------
 * Software matrix
 * -------------------------------------------------------------------------- */

static size_t
emit_events(edge_rbuf *out, uint8_t col, uint8_t bits, bool press, size_t idx)
{
    for (uint8_t row = 0; row < 8; ++row) {
        uint8_t mask = (uint8_t)(1u << row);
        if ((bits & mask) != 0) {
            edge edge_event = make_edge(col, row, press);
            if (out) {
                if (!edge_rbuf_push(out, &edge_event))
                    kbdx_error_record(KBDX_ERROR_EDGE_OVERFLOW);
            }
            idx++;
        }
    }
    return idx;
}

bool
matrix_init(struct matrix *mat, struct debouncer *debs, uint8_t ncols)
{
    if (!mat || !debs || ncols == 0)
        return false;
    mat->ncols = ncols;
    mat->debs  = debs;
    matrix_reset(mat);
    return true;
}

struct matrix *
matrix_make(uint8_t ncols)
{
    struct matrix *mat = malloc(sizeof(*mat));
    if (!mat) {
        return NULL;
    }
    mat->debs = calloc(ncols, sizeof(struct debouncer));
    if (!mat->debs) {
        free(mat);
        return NULL;
    }
    mat->ncols = ncols;
    matrix_reset(mat);
    return mat;
}

void
matrix_free(struct matrix *mat)
{
    if (!mat) {
        return;
    }
    free(mat->debs);
    free(mat);
}

void
matrix_reset(struct matrix *mat)
{
    for (uint8_t i = 0; i < mat->ncols; ++i) {
        debouncer_reset(&mat->debs[i]);
    }
}

size_t
matrix_update(struct matrix *mat, const struct cstate *cols, size_t cols_len,
              edge_rbuf *out)
{
    if (!mat || !cols || cols_len < mat->ncols) {
        return 0;
    }

    size_t idx = 0;
    for (uint8_t col = 0; col < mat->ncols; ++col) {
        struct debouncer *deb = &mat->debs[col];
        uint8_t raw           = cols->value[col];
        debouncer_update(deb, raw);
        idx = emit_events(out, col, debouncer_released(deb), false, idx);
        idx = emit_events(out, col, debouncer_pressed(deb), true, idx);
    }

    return idx;
}
