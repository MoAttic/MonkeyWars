/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A split screen of any number of views in whole pixels. Every count from 1 to 16, and primes past it, is divided on the
 * reference sizes of the game with both layouts, every placement of a short last row and with safe margins. The views are
 * then placed on targets of even, odd, tall and huge size as the camera and the HUD place them. Neighbours must meet with no
 * pixel between them and none in both, at the size of the frame and at the size the world is scaled to. */
#include "qcommon/com_seat.h"
#include "qcommon/com_split.h"
#include "renderer/r_present.h"
#include "test_check.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const int k_counts[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 23, 37, 61};
static const float k_references[][2] = {{320.0f, 240.0f}, {284.0f, 222.0f}};
static const Com_SurfaceEdges k_margins[] = {{0.0f, 0.0f, 0.0f, 0.0f}, {4.0f, 6.0f, 4.0f, 6.0f}};
static const R_TargetSize k_targets[] = {{640, 480},   {854, 480},   {1366, 768},  {1337, 777},  {419, 1999},
                                         {1920, 1080}, {2403, 1351}, {2400, 1080}, {3840, 2160}, {7680, 4320},
                                         {20000, 10984}};
/* What the picture is drawn at, as a share of the frame in percent. */
static const uint32_t k_scales[] = {37, 141};

#define COUNT_OF(table) (sizeof(table) / sizeof *(table))

/* One way to divide a surface. */
typedef struct Split {
    int count, layout, placement;
    const float *reference;
    const Com_SurfaceEdges *margins;
} Split;

/* The views of a split on a target, with what they cover. */
typedef struct Panes {
    MoTechViewportGridLayout grid;
    R_Viewport views[COM_SEAT_MAX];
    R_Scissor covers[COM_SEAT_MAX];
} Panes;

static void fail_at(const Split *split, R_TargetSize target, const char *what) {
    (void)fprintf(stderr, "%d views, layout %d, placement %d, reference %gx%g, target %ux%u\n", split->count, split->layout,
                  split->placement, (double)split->reference[0], (double)split->reference[1], target.width, target.height);
    Test_Check(false, what);
}

static bool same_cover(const R_Scissor *a, const R_Scissor *b) {
    return a->x == b->x && a->y == b->y && a->width == b->width && a->height == b->height;
}

static int32_t right_of(const R_Scissor *cover) { return cover->x + (int32_t)cover->width; }
static int32_t bottom_of(const R_Scissor *cover) { return cover->y + (int32_t)cover->height; }

static void divide(const Split *split, Com_ViewRect *rects, MoTechViewportGridLayout *grid) {
    Com_SurfaceDivision division = {.width = split->reference[0],
                                    .height = split->reference[1],
                                    .safe = *split->margins,
                                    .ideal_cell_aspect = 4.0f / 3.0f,
                                    .count = split->count};
    Test_Check(Com_SplitApplyLayout(split->layout, split->count, &division) == COM_SPLIT_OK, "the layout is known");
    Test_Check(Com_SplitApplyPlacement(split->placement, &division) == COM_SPLIT_OK, "the placement is known");
    Test_Check(Com_SurfaceDivide(&division, grid, rects) == COM_SURFACE_OK, "any count divides");
}

/* Places a view as camera_set_pane does, by its edges, and as the HUD does, by its size. Both must cover the same pixels. */
static void place(const Split *split, R_TargetSize target, const Com_ViewRect *rect, Panes *out, int view) {
    const float sx = (float)target.width / split->reference[0], sy = (float)target.height / split->reference[1];
    Com_SurfaceEdges edges;
    Test_Check(Com_SplitClamp(rect->left, rect->top, rect->width, rect->height, split->reference[0], split->reference[1],
                              &edges),
               "a view has an area");
    const float x = edges.left * sx, y = edges.top * sy;
    const R_Viewport camera = {x, y, edges.right * sx - x, edges.bottom * sy - y, 0.0f, 1.0f, true};
    const R_Viewport hud = {rect->left * sx, rect->top * sy, rect->width * sx, rect->height * sy, 0.0f, 1.0f, true};
    R_Scissor hud_cover;
    if (!R_ViewportCover(&camera, &out->covers[view]) || !R_ViewportCover(&hud, &hud_cover))
        fail_at(split, target, "every view covers a pixel");
    if (!same_cover(&out->covers[view], &hud_cover))
        fail_at(split, target, "a view and its HUD cover the same pixels");
    out->views[view] = camera;
}

/* Neighbours in a row meet and share their rows, and the next row starts where the one above ends. */
static void check_joins(const Split *split, R_TargetSize target, const Panes *panes) {
    const int columns = (int)panes->grid.columns;
    for (int view = 0; view < split->count; ++view) {
        const R_Scissor *mine = &panes->covers[view];
        const bool row_goes_on = view % columns + 1 < columns && view + 1 < split->count;
        if (row_goes_on) {
            const R_Scissor *next = &panes->covers[view + 1];
            if (right_of(mine) != next->x)
                fail_at(split, target, "views side by side meet with no pixel between them and none in both");
            if (mine->y != next->y || mine->height != next->height)
                fail_at(split, target, "the views of a row cover the same rows");
        }
        const int below = (view / columns + 1) * columns;
        if (below < split->count && bottom_of(mine) != panes->covers[below].y)
            fail_at(split, target, "rows of views meet with no pixel between them and none in both");
    }
}

/* Without margins the full rows reach every edge of the target, so each of its pixels is in one view. */
static void check_edges(const Split *split, R_TargetSize target, const Panes *panes) {
    const int columns = (int)panes->grid.columns;
    const R_Scissor *first = &panes->covers[0], *last = &panes->covers[split->count - 1];
    const bool starts = first->x == 0 && first->y == 0;
    const bool ends = right_of(&panes->covers[columns - 1]) == (int32_t)target.width &&
                      bottom_of(last) == (int32_t)target.height;
    if (!starts || !ends)
        fail_at(split, target, "the views reach every edge of the target");
}

static bool without_margins(const Com_SurfaceEdges *margins) {
    return margins->left + margins->top + margins->right + margins->bottom <= 0.0f;
}

static void check_panes(const Split *split, R_TargetSize target, const Panes *panes) {
    check_joins(split, target, panes);
    if (without_margins(split->margins))
        check_edges(split, target, panes);
}

/* The world of the same frame at another size. */
static void check_scaled(const Split *split, R_TargetSize target, const Panes *panes, uint32_t percent) {
    const R_TargetSize drawn = {target.width * percent / 100u, target.height * percent / 100u};
    Panes scaled = {.grid = panes->grid};
    for (int view = 0; view < split->count; ++view) {
        R_Pass pass = {.viewport = panes->views[view], .scissor = panes->covers[view]};
        R_Scissor cover;
        R_ScalePassView(&pass, target, drawn);
        if (!R_ViewportCover(&pass.viewport, &cover) || !same_cover(&cover, &pass.scissor))
            fail_at(split, drawn, "the scissor of a scaled view is the cover of it");
        scaled.covers[view] = pass.scissor;
    }
    check_panes(split, drawn, &scaled);
}

static void check_split(const Split *split) {
    Com_ViewRect rects[COM_SEAT_MAX];
    Panes panes;
    divide(split, rects, &panes.grid);
    for (size_t t = 0; t < COUNT_OF(k_targets); ++t) {
        for (int view = 0; view < split->count; ++view)
            place(split, k_targets[t], &rects[view], &panes, view);
        check_panes(split, k_targets[t], &panes);
        for (size_t s = 0; s < COUNT_OF(k_scales); ++s)
            check_scaled(split, k_targets[t], &panes, k_scales[s]);
    }
}

static void check_count(int count) {
    for (size_t r = 0; r < COUNT_OF(k_references); ++r)
        for (size_t m = 0; m < COUNT_OF(k_margins); ++m)
            for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout)
                for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; ++placement) {
                    const Split split = {count, layout, placement, k_references[r], &k_margins[m]};
                    check_split(&split);
                }
}

/* Paints every view and counts, which trusts nothing of the checks above: no pixel is painted twice, and a full grid leaves
 * none unpainted. */
static void check_painted(int count, R_TargetSize target) {
    const size_t pixels = (size_t)target.width * target.height;
    const Split split = {count, 0, COM_SPLIT_PLACE_CENTER, k_references[0], &k_margins[0]};
    Com_ViewRect rects[COM_SEAT_MAX];
    Panes panes;
    unsigned char *paint = calloc(pixels, 1);
    Test_Check(paint != NULL, "the picture allocates");
    divide(&split, rects, &panes.grid);
    size_t painted = 0;
    for (int view = 0; view < count; ++view) {
        place(&split, target, &rects[view], &panes, view);
        const R_Scissor *cover = &panes.covers[view];
        for (int32_t y = cover->y; y < bottom_of(cover); ++y)
            for (int32_t x = cover->x; x < right_of(cover); ++x) {
                unsigned char *pixel = &paint[(size_t)y * target.width + (size_t)x];
                if (*pixel != 0)
                    fail_at(&split, target, "no pixel is in two views");
                *pixel = 1;
                ++painted;
            }
    }
    if (panes.grid.last_columns == panes.grid.columns && painted != pixels)
        fail_at(&split, target, "a full grid leaves no pixel out");
    free(paint);
}

int main(void) {
    static const R_TargetSize small[] = {{97, 61}, {251, 139}, {131, 257}, {320, 240}, {427, 241}};
    for (size_t i = 0; i < COUNT_OF(k_counts); ++i)
        check_count(k_counts[i]);
    for (int count = 1; count <= 16; ++count)
        for (size_t t = 0; t < COUNT_OF(small); ++t)
            check_painted(count, small[t]);
    return 0;
}
