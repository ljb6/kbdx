#include "left_matrix.h"
#include "matrix.h"
#include "mcp23018_matrix.h"

#include <stdbool.h>
#include <stdint.h>

#define LEFT_MATRIX_COLS 7

static bool g_left_ready;

void
left_matrix_reset(void)
{
    g_left_ready = false;
}

uint8_t
left_matrix_prepare(void)
{
    if (g_left_ready)
        return 0;
    if (mcp23018_matrix_init() != 0)
        return 0xFFu;
    g_left_ready = true;
    return 0;
}

uint8_t
left_matrix_release(void)
{
    if (!g_left_ready)
        return 0;
    if (mcp23018_matrix_release_columns() != 0)
        return 0xFFu;
    g_left_ready = false;
    return 0;
}

bool
left_matrix_ready(void)
{
    return g_left_ready;
}

uint8_t
left_matrix_read_col(uint8_t col)
{
    uint8_t data = 0xFF;
    if (!g_left_ready || col >= LEFT_MATRIX_COLS)
        return 0xFF;
    if (mcp23018_matrix_read_column(col, &data) != 0)
        return 0xFF;
    return data;
}

void
left_matrix_scan(struct cstate *cst)
{
    if (!cst)
        return;
    for (uint8_t col = 0; col < cst->ncols && col < LEFT_MATRIX_COLS; ++col) {
        cst->value[col] = (uint8_t)~left_matrix_read_col(col);
    }
}
