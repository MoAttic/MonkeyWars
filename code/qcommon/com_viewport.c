/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_viewport.c
 * @brief Generic N way viewport division. See com_viewport.h.
 */
#include "qcommon/com_viewport.h"

#include <math.h>
#include <stddef.h>

static constexpr float TIE_EPSILON = 1.0e-4f;

static int cell_total(const Com_ViewportSpec *spec) {
    return spec->cell_count != 0 ? spec->cell_count : spec->count;
}

static bool positive(float value) {
    return value > 0.0f && isfinite(value);
}

static bool margin_ok(float value) {
    return value >= 0.0f && isfinite(value);
}

/**
 * Scores a grid by how far its cell shape lies from the ideal, in octaves, zero being exact.
 */
static float grid_score(float surface_aspect, float ideal, int columns, int rows) {
    const float cell_aspect = surface_aspect * (float)rows / (float)columns;
    return fabsf(log2f(cell_aspect / ideal));
}

int Com_ViewportPlan(const Com_ViewportSpec *spec, Com_ViewportGrid *grid) {
    if (spec == NULL || grid == NULL) {
        return COM_VIEWPORT_ERR_RANGE;
    }
    const int cells = cell_total(spec);
    if (spec->count < 1 || spec->count > COM_VIEWPORT_MAX_CELLS || cells < spec->count ||
        cells > COM_VIEWPORT_MAX_CELLS) {
        return COM_VIEWPORT_ERR_RANGE;
    }
    if (!positive(spec->width) || !positive(spec->height) || !positive(spec->ideal_cell_aspect) ||
        !margin_ok(spec->safe.left) || !margin_ok(spec->safe.top) || !margin_ok(spec->safe.right) ||
        !margin_ok(spec->safe.bottom)) {
        return COM_VIEWPORT_ERR_SURFACE;
    }
    float left = 0.0f;
    float top = 0.0f;
    float width = spec->width;
    float height = spec->height;
    if (spec->count >= 2) {
        left = spec->safe.left;
        top = spec->safe.top;
        width -= spec->safe.left + spec->safe.right;
        height -= spec->safe.top + spec->safe.bottom;
    }
    if (!(width > 0.0f) || !(height > 0.0f)) {
        return COM_VIEWPORT_ERR_SURFACE;
    }
    if (spec->cells != NULL) {
        bool taken[COM_VIEWPORT_MAX_CELLS] = {false};
        for (int view = 0; view < spec->count; view++) {
            const unsigned char cell = spec->cells[view];
            if (cell >= cells || taken[cell]) {
                return COM_VIEWPORT_ERR_CELLS;
            }
            taken[cell] = true;
        }
    }
    const float surface_aspect = spec->width / spec->height;
    if (!positive(surface_aspect)) {
        return COM_VIEWPORT_ERR_SURFACE;
    }
    if (spec->columns < 0 || spec->columns > cells) {
        return COM_VIEWPORT_ERR_RANGE;
    }
    int best_columns = spec->columns;
    if (best_columns == 0) {
        /* One column stands until another grid scores better, so an extreme aspect still has a grid. */
        best_columns = 1;
        float best_score = grid_score(surface_aspect, spec->ideal_cell_aspect, 1, cells);
        for (int columns = 2; columns <= cells; columns++) {
            const int rows = (cells + columns - 1) / columns;
            const float score = grid_score(surface_aspect, spec->ideal_cell_aspect, columns, rows);
            const bool tied = fabsf(score - best_score) <= TIE_EPSILON;
            if (score < best_score - TIE_EPSILON || (tied && spec->prefer_columns)) {
                best_columns = columns;
                best_score = score;
            }
        }
    }
    const int best_rows = (cells + best_columns - 1) / best_columns;
    const float cell_width = width / (float)best_columns;
    const float cell_height = height / (float)best_rows;
    if (!positive(cell_width) || !positive(cell_height) || !positive(cell_width / cell_height)) {
        return COM_VIEWPORT_ERR_SURFACE;
    }
    grid->columns = best_columns;
    grid->rows = best_rows;
    grid->cell_count = cells;
    grid->views = spec->count;
    grid->width = width;
    grid->height = height;
    grid->left = left;
    grid->top = top;
    grid->cell_width = cell_width;
    grid->cell_height = cell_height;
    grid->centre_last_row = spec->centre_last_row;
    grid->cells = spec->cells;
    return COM_VIEWPORT_OK;
}

int Com_ViewportRect(const Com_ViewportGrid *grid, int view, Com_ViewRect *out) {
    if (grid == NULL || out == NULL || view < 0 || view >= grid->views || grid->columns < 1) {
        return COM_VIEWPORT_ERR_RANGE;
    }
    const int cell = grid->cells != NULL ? grid->cells[view] : view;
    const int row = cell / grid->columns;
    const int column = cell % grid->columns;
    float shift = 0.0f;
    if (grid->centre_last_row && row == grid->rows - 1) {
        const int in_last_row = grid->cell_count - row * grid->columns;
        shift = (float)(grid->columns - in_last_row) * grid->cell_width * 0.5f;
    }
    out->left = grid->left + (float)column * grid->cell_width + shift;
    out->top = grid->top + (float)row * grid->cell_height;
    out->width = grid->cell_width;
    out->height = grid->cell_height;
    out->aspect = grid->cell_width / grid->cell_height;
    return COM_VIEWPORT_OK;
}

float Com_ViewportProjectionAspect(const Com_ViewportGrid *grid, float base_aspect) {
    if (grid == NULL || grid->columns < 1 || !positive(base_aspect)) {
        return 0.0f;
    }
    return base_aspect * (float)grid->rows / (float)grid->columns;
}

int Com_ViewportDivide(const Com_ViewportSpec *spec, Com_ViewRect *out) {
    Com_ViewportGrid grid;
    const int status = Com_ViewportPlan(spec, &grid);
    if (status != COM_VIEWPORT_OK) {
        return status;
    }
    if (out == NULL) {
        return COM_VIEWPORT_ERR_RANGE;
    }
    for (int view = 0; view < spec->count; view++) {
        const int rect_status = Com_ViewportRect(&grid, view, &out[view]);
        if (rect_status != COM_VIEWPORT_OK) {
            return rect_status;
        }
    }
    return COM_VIEWPORT_OK;
}
