/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the viewport division (com_viewport.h) on surfaces of unusual size and on values no surface can have. */
#include "qcommon/com_viewport.h"
#include "test_check.h"

#include <float.h>
#include <math.h>

typedef struct {
    float width, height;
    int columns_of_two, columns_of_sixteen;
} Shape;

static const Shape shapes[] = {{20000.0f, 10984.0f, 2, 5}, {1337.0f, 777.0f, 2, 5}, {419.0f, 1999.0f, 1, 2}};

static Com_ViewportSpec spec_of(const Shape *shape, int count) {
    return (Com_ViewportSpec){.width = shape->width,
                              .height = shape->height,
                              .ideal_cell_aspect = 4.0f / 3.0f,
                              .count = count};
}

static bool near_to(float a, float b) { return fabsf(a - b) <= 0.01f; }

static void sizes(void) {
    for (size_t s = 0; s < sizeof shapes / sizeof *shapes; ++s) {
        for (int count = 1; count <= COM_VIEWPORT_MAX_CELLS; ++count) {
            const Com_ViewportSpec spec = spec_of(&shapes[s], count);
            Com_ViewportGrid grid;
            Com_ViewRect rects[COM_VIEWPORT_MAX_CELLS];
            Com_ViewRect again[COM_VIEWPORT_MAX_CELLS];
            Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK &&
                           Com_ViewportDivide(&spec, rects) == COM_VIEWPORT_OK &&
                           Com_ViewportDivide(&spec, again) == COM_VIEWPORT_OK,
                       "every count divides");
            for (int view = 0; view < count; ++view)
                Test_Check(rects[view].left == again[view].left && rects[view].top == again[view].top &&
                               rects[view].width == again[view].width && rects[view].height == again[view].height,
                           "equal specs give equal rectangles");
            Test_Check((count != 2 || grid.columns == shapes[s].columns_of_two) &&
                           (count != COM_VIEWPORT_MAX_CELLS || grid.columns == shapes[s].columns_of_sixteen),
                       "the grid follows the shape of the surface");
            for (int view = 0; view < count; ++view)
                Test_Check(rects[view].left >= 0.0f && rects[view].top >= 0.0f &&
                               rects[view].left + rects[view].width <= shapes[s].width + 0.01f &&
                               rects[view].top + rects[view].height <= shapes[s].height + 0.01f,
                           "a view lies on the surface");
            Test_Check(near_to(grid.cell_width * (float)grid.columns, shapes[s].width) &&
                           near_to(grid.cell_height * (float)grid.rows, shapes[s].height),
                       "the cells cover the surface");
        }
    }
}

static int plan(Com_ViewportSpec spec) {
    Com_ViewportGrid grid = {0};
    return Com_ViewportPlan(&spec, &grid);
}

static void unusable(void) {
    static const float values[] = {NAN, INFINITY, -INFINITY, -1.0f};
    for (size_t i = 0; i < sizeof values / sizeof *values; ++i) {
        Com_ViewportSpec spec = spec_of(&shapes[0], 2);
        spec.width = values[i];
        Test_Check(plan(spec) == COM_VIEWPORT_ERR_SURFACE, "no such width");
        spec = spec_of(&shapes[0], 2);
        spec.height = values[i];
        Test_Check(plan(spec) == COM_VIEWPORT_ERR_SURFACE, "no such height");
        spec = spec_of(&shapes[0], 2);
        spec.ideal_cell_aspect = values[i];
        Test_Check(plan(spec) == COM_VIEWPORT_ERR_SURFACE, "no such ideal aspect");
        spec = spec_of(&shapes[0], 1);
        spec.safe.bottom = values[i];
        Test_Check(plan(spec) == COM_VIEWPORT_ERR_SURFACE, "no such margin, one view included");
    }
    Com_ViewportSpec spec = spec_of(&shapes[0], 2);
    spec.width = FLT_MAX;
    spec.height = FLT_MIN;
    Test_Check(plan(spec) == COM_VIEWPORT_ERR_SURFACE, "an aspect past the float range");
    spec = spec_of(&shapes[0], COM_VIEWPORT_MAX_CELLS);
    spec.width = FLT_TRUE_MIN;
    spec.height = FLT_TRUE_MIN;
    Test_Check(plan(spec) == COM_VIEWPORT_ERR_SURFACE, "cells that would have no size");
    spec = spec_of(&shapes[0], 4);
    spec.width = 1.0e30f;
    spec.height = 1.0e-7f;
    spec.ideal_cell_aspect = 1.0e-30f;
    Com_ViewportGrid grid = {0};
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.columns >= 1 && grid.rows >= 1,
               "a grid that scores past the float range is still a grid");
    spec = spec_of(&shapes[0], 2);
    spec.cell_count = -1;
    Test_Check(plan(spec) == COM_VIEWPORT_ERR_RANGE, "a negative cell count");

    Com_ViewRect rect;
    const Com_ViewportGrid blank = {.views = 1};
    spec = spec_of(&shapes[0], 2);
    Test_Check(Com_ViewportRect(&blank, 0, &rect) == COM_VIEWPORT_ERR_RANGE &&
                   Com_ViewportProjectionAspect(&blank, 1.0f) == 0.0f &&
                   Com_ViewportProjectionAspect(NULL, 1.0f) == 0.0f &&
                   Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK &&
                   Com_ViewportProjectionAspect(&grid, NAN) == 0.0f && Com_ViewportDivide(&spec, NULL) != 0,
               "no grid, no base aspect and no room");
}

int main(void) {
    sizes();
    unusable();
    return 0;
}
