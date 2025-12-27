/* matrix: scans, records and debounces the keyboard matrix state
 *
 * - Hardware matrix: platform-specific wiring read via matrix_scan. This gives
 *   use the  *raw* state per column.
 *
 * - Software matrix: debouncer array exposed as struct matrix and a function to
 *   update the matrix state (matrix_update). The matrix_update debounces the
 *   keys and outputs kevents for the keys that changed their state.
 */
#pragma once

#include "debouncer.h"
#include "kevent.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Hardware matrix snapshot (flex array of column bytes). */
struct cstate {
    uint8_t ncols;
    uint8_t value[];
};

/* Platform-provided scan: fills cst->value[0..ncols-1] with raw column states.
 * Each column is encoded in one byte, where each bit represents one row in that
 * column. 1 being pressed and 0 released. The platform is expected to provide a
 * matrix_scan function that fills the cstate objected defined below.
 */
void matrix_scan(struct cstate *cst);

/* Software debouncer matrix (one debouncer per column). */
struct matrix {
    uint8_t ncols;
    struct debouncer *debs;
};

/* Initialize mat to use caller-provided debs storage (ncols entries). */
bool matrix_init(struct matrix *mat, struct debouncer *debs, uint8_t ncols);

/* Push debounced kevents into OUT (if non-NULL). Returns number of events. */
size_t matrix_update(struct matrix *mat, const struct cstate *cols,
                     size_t cols_len, kevent_rbuf *out);

/* -----------------------------------------------------------------------------
 * Heap convenience (for host tests/tools)
 * -------------------------------------------------------------------------- */
struct matrix *matrix_make(uint8_t ncols);
void matrix_free(struct matrix *mat);
void matrix_reset(struct matrix *mat);
struct cstate *cstate_make(uint8_t ncols);
void cstate_free(struct cstate *cst);
