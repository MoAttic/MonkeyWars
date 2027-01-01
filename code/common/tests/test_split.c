/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The split screen camera decisions: the two player layout, the seat port, the aspect, the clamp, the surface routing
 * and the listener forward of a seat. */
#include "qcommon/com_split.h"
#include "test_check.h"
#include <math.h>

static bool near_to(float a, float b) {
    return fabsf(a - b) <= 0.001f;
}

static void test_layout(void) {
    Com_SurfaceDivision spec = {0};
    Test_Check(Com_SplitApplyLayout(0, 3, &spec) == COM_SPLIT_OK && spec.prefer_columns && spec.columns == 0,
               "layout 0 prefers columns and leaves three views to the shape of the surface");
    Test_Check(Com_SplitApplyLayout(1, 3, &spec) == COM_SPLIT_OK && !spec.prefer_columns && spec.columns == 0,
               "layout 1 prefers rows and leaves three views to the shape of the surface");
    Test_Check(Com_SplitApplyLayout(2, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(-1, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(0, 2, nullptr) == COM_SPLIT_ERR_LAYOUT,
               "a value that names no layout is refused");

    /* The layout reaches the grid on every surface shape: the game lays out on 480 by 360 and on 284 by 222, which is not
     * 4:3, so the two grids do not tie there. A change applies on the next plan. */
    static const float shapes[][2] = {{640.0f, 480.0f}, {480.0f, 360.0f}, {284.0f, 222.0f}, {1920.0f, 1080.0f},
                                      {419.0f, 1999.0f},  {1337.0f, 777.0f},  {20000.0f, 10984.0f}};
    MoTechViewportGridLayout grid;
    for (size_t s = 0; s < sizeof shapes / sizeof shapes[0]; ++s) {
        spec = (Com_SurfaceDivision){.width = shapes[s][0], .height = shapes[s][1], .ideal_cell_aspect = 4.0f / 3.0f, .count = 2};
        for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout) {
            Test_Check(Com_SplitApplyLayout(layout, 2, &spec) == COM_SPLIT_OK, "layout accepted");
            Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_OK, "plans");
            Test_Check(layout == 0 ? grid.columns == 2 && grid.rows == 1 : grid.columns == 1 && grid.rows == 2,
                       "two views divide as the layout says");
        }
    }
    /* Six views stand three across and two down, on the 4:3 frame and on a wide one. */
    static const float frames[][2] = {{640.0f, 480.0f}, {1920.0f, 1080.0f}};
    for (size_t f = 0; f < sizeof frames / sizeof frames[0]; ++f) {
        spec = (Com_SurfaceDivision){.width = frames[f][0], .height = frames[f][1], .ideal_cell_aspect = 4.0f / 3.0f, .count = 6};
        Test_Check(Com_SplitApplyLayout(COM_SPLIT_LAYOUT_COLUMNS, 6, &spec) == COM_SPLIT_OK &&
                       Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_OK && grid.columns == 3 && grid.rows == 2,
                   "six views make a grid of three by two");
    }
}

static void test_ports(void) {
    /* More than four seats: the seventh controller port keeps its seat. */
    const int seven[] = {6, 5, 4};
    Test_Check(Com_SplitPortOf(seven, 3, 0, COM_SEAT_MAX) == 6 && Com_SplitPortOf(seven, 3, 2, COM_SEAT_MAX) == 4,
               "a port inside the seats is kept");
    /* Owners with no port take the lowest free ports in list order. */
    const int none[] = {-1, 1, -1, 0};
    Test_Check(Com_SplitPortOf(none, 4, 0, COM_SEAT_MAX) == 2 && Com_SplitPortOf(none, 4, 2, COM_SEAT_MAX) == 3,
               "an owner with no port takes the lowest free one");
    int crowded[COM_SEAT_MAX + 1];
    for (int i = 0; i <= COM_SEAT_MAX; ++i)
        crowded[i] = -1;
    Test_Check(Com_SplitPortOf(crowded, COM_SEAT_MAX + 1, COM_SEAT_MAX, COM_SEAT_MAX) == 0 &&
                   Com_SplitPortOf(crowded, COM_SEAT_MAX + 1, COM_SEAT_MAX - 1, COM_SEAT_MAX) == COM_SEAT_MAX - 1,
               "the last seat is free and an owner past it has none");
    Test_Check(Com_SplitPortOf(none, 4, 4, COM_SEAT_MAX) == 0 && Com_SplitPortOf(none, 0, 0, COM_SEAT_MAX) == 0,
               "an owner outside the list has no port");
}

static void test_aspect_and_clamp(void) {
    Test_Check(near_to(Com_SplitAspect(320.0f, 240.0f), 4.0f / 3.0f), "320 by 240 is 4:3, not the integer 1");
    Test_Check(near_to(Com_SplitAspect(427.0f, 240.0f), 427.0f / 240.0f), "a wide reference surface keeps its fraction");
    Test_Check(Com_SplitAspect(320.0f, 0.0f) == 0.0f, "a surface with no height has no aspect");
    Test_Check(Com_SplitAspect(NAN, 240.0f) == 0.0f && Com_SplitAspect(320.0f, NAN) == 0.0f &&
                   Com_SplitAspect(-320.0f, 240.0f) == 0.0f,
               "a surface with a hostile side has no aspect");
    Com_SurfaceEdges clamped;
    Test_Check(!Com_SplitClamp(NAN, 0.0f, 10.0f, 10.0f, 427.0f, 240.0f, &clamped) &&
                   !Com_SplitClamp(0.0f, 0.0f, 10.0f, NAN, 427.0f, 240.0f, &clamped) &&
                   !Com_SplitClamp(0.0f, 0.0f, 10.0f, 10.0f, 427.0f, 240.0f, NULL),
               "a view with a hostile number or no result has no area");
    Com_SurfaceEdges out;
    Test_Check(Com_SplitClamp(-10.0f, -5.0f, 500.0f, 300.0f, 427.0f, 240.0f, &out) && near_to(out.left, 0.0f) &&
                   near_to(out.top, 0.0f) && near_to(out.right, 427.0f) && near_to(out.bottom, 240.0f),
               "a view clamps into the reference surface, not into 320 by 240");
    Test_Check(!Com_SplitClamp(500.0f, 0.0f, 10.0f, 10.0f, 427.0f, 240.0f, &out), "a view outside has no area");
}

static void test_dividers(void) {
    Test_Check(!Com_SplitDivides(0, false) && !Com_SplitDivides(1, false), "a view on its own has no divider");
    Test_Check(Com_SplitDivides(2, false) && Com_SplitDivides(257, false), "the views of a split screen have them");
    Test_Check(!Com_SplitDivides(1, true) && !Com_SplitDivides(4, true), "nor has the one a sequence draws, however many wait behind it");
}

static void test_routing(void) {
    Com_SplitSeatSurface surfaces[COM_SEAT_MAX] = {0};
    Com_SurfaceDivision spec = {0};
    static Com_SplitRoute route;
    Com_SurfaceTarget target;
    spec.ideal_cell_aspect = 4.0f / 3.0f;
    spec.prefer_columns = true;
    /* Seat 1 holds a window of its own; seats 0 and 2 divide the reference surface. */
    surfaces[1] = (Com_SplitSeatSurface){7, 800.0f, 600.0f};
    const int ports[] = {0, 1, 2};
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, 3, 320.0f, 240.0f, 4.0f / 3.0f) == COM_SPLIT_OK,
               "three views route");
    Test_Check(route.shared == 2, "two views share the reference surface");
    Test_Check(Com_SplitTarget(&route, 1, &target) == COM_SPLIT_OK && target.kind == COM_SURFACE_DEDICATED &&
                   near_to(target.rect.width, 800.0f) && near_to(target.rect.height, 600.0f) &&
                   near_to(target.rect.left, 0.0f),
               "the dedicated seat reads the whole of its own surface");
    Test_Check(Com_SplitTarget(&route, 0, &target) == COM_SPLIT_OK && target.kind == COM_SURFACE_SHARED &&
                   near_to(target.rect.width, 160.0f) && near_to(target.rect.left, 0.0f),
               "the first shared seat reads the left half of the reference surface");
    Test_Check(Com_SplitTarget(&route, 2, &target) == COM_SPLIT_OK && target.kind == COM_SURFACE_SHARED &&
                   near_to(target.rect.left, 160.0f),
               "the second shared seat reads the right half");
    Test_Check(Com_SplitTarget(&route, 3, &target) == COM_SPLIT_ERR_RANGE, "a view outside the routing is refused");

    /* No dedicated surface: every seat shares one surface. */
    Com_SplitSeatSurface shared[COM_SEAT_MAX] = {0};
    int every[COM_SEAT_MAX];
    for (int i = 0; i < COM_SEAT_MAX; ++i)
        every[i] = i;
    Test_Check(Com_SplitRouteViews(&route, spec, shared, every, COM_SEAT_MAX, 320.0f, 240.0f, 4.0f / 3.0f) == COM_SPLIT_OK &&
                   route.shared == COM_SEAT_MAX,
               "a view for every seat shares one surface");
    for (int view = 0; view < COM_SEAT_MAX; ++view)
        Test_Check(Com_SplitTarget(&route, view, &target) == COM_SPLIT_OK && target.kind == COM_SURFACE_SHARED,
                   "each seat reads a shared target");

    /* Every seat dedicated: no shared surface is made. */
    Com_SplitSeatSurface own[COM_SEAT_MAX];
    for (int i = 0; i < COM_SEAT_MAX; ++i)
        own[i] = (Com_SplitSeatSurface){i + 1, 640.0f, 480.0f};
    Test_Check(Com_SplitRouteViews(&route, spec, own, every, COM_SEAT_MAX, 320.0f, 240.0f, 4.0f / 3.0f) == COM_SPLIT_OK &&
                   route.shared == 0,
               "a dedicated surface for every seat routes");
    const int bad[] = {0, COM_SEAT_MAX};
    Test_Check(Com_SplitRouteViews(&route, spec, shared, bad, 2, 320.0f, 240.0f, 4.0f / 3.0f) == COM_SPLIT_ERR_RANGE,
               "a seat outside the contract is refused");
}

/* The views of a frame have no most: they share the seats, divide the surface and keep off each other. */
static void test_many_views(void) {
    static const int counts[] = {65, 257, 4, 65};
    static const Com_SplitSeatSurface shared[COM_SEAT_MAX];
    static Com_SplitRoute route;
    static int ports[257];
    static Com_SurfaceTarget at[257];
    const Com_SurfaceDivision spec = {.ideal_cell_aspect = 4.0f / 3.0f, .prefer_columns = true};
    for (int i = 0; i < 257; ++i)
        ports[i] = i % COM_SEAT_MAX;
    for (size_t c = 0; c < sizeof counts / sizeof *counts; ++c) {
        const int views = counts[c];
        Test_Check(Com_SplitRouteViews(&route, spec, shared, ports, views, 3840.0f, 2160.0f, 16.0f / 9.0f) ==
                           COM_SPLIT_OK &&
                       route.views == views && route.shared == views,
                   "many views route");
        int faults = 0;
        for (int i = 0; i < views; ++i) {
            Test_Check(Com_SplitTarget(&route, i, &at[i]) == COM_SPLIT_OK, "each view has a target");
            const Com_ViewRect *a = &at[i].rect;
            faults += !(a->width > 0.0f && a->height > 0.0f && a->left >= 0.0f && a->top >= 0.0f &&
                        a->left + a->width <= 3840.5f && a->top + a->height <= 2160.5f);
            for (int other = 0; other < i; ++other) {
                const Com_ViewRect *b = &at[other].rect;
                faults += a->left + 0.5f < b->left + b->width && b->left + 0.5f < a->left + a->width &&
                          a->top + 0.5f < b->top + b->height && b->top + 0.5f < a->top + a->height;
            }
        }
        Test_Check(faults == 0, "every view has a part of the surface of its own");
    }
    Com_SplitRouteFree(&route);
    Test_Check(route.views == 0 && route.seat_of == NULL && route.map.targets == NULL, "a freed routing is zeroed");
}

static void test_forward(void) {
    float matrix[16] = {0};
    float forward[3] = {9.0f, 9.0f, 9.0f};
    matrix[2] = 0.0f;
    matrix[6] = 0.0f;
    matrix[10] = 2.0f;
    Test_Check(Com_SplitForward(matrix, forward) && near_to(forward[0], 0.0f) && near_to(forward[1], 0.0f) &&
                   near_to(forward[2], -1.0f),
               "the listener looks down the camera axis with a unit forward");
    matrix[2] = -3.0f;
    matrix[10] = 0.0f;
    Test_Check(Com_SplitForward(matrix, forward) && near_to(forward[0], 1.0f) && near_to(forward[2], 0.0f),
               "the forward follows the third row");
    float broken[16] = {0};
    broken[10] = NAN;
    forward[0] = 5.0f;
    Test_Check(!Com_SplitForward(broken, forward) && near_to(forward[0], 5.0f), "a matrix with no number is refused");
    float empty[16] = {0};
    forward[0] = 5.0f;
    Test_Check(!Com_SplitForward(empty, forward) && near_to(forward[0], 5.0f), "a matrix with no direction is refused");
}

static void test_ownerless_view(void) {
    Test_Check(Com_SplitViewMayWriteSeat(true, 1) && Com_SplitViewMayWriteSeat(true, 4) && Com_SplitViewMayWriteSeat(true, 0),
               "a view with an owner writes its seat");
    Test_Check(!Com_SplitViewMayWriteSeat(false, 1) && !Com_SplitViewMayWriteSeat(false, 2) &&
                   !Com_SplitViewMayWriteSeat(false, 4),
               "the ownerless rendering camera never writes seat 0 over an active player camera");
    Test_Check(Com_SplitViewMayWriteSeat(false, 0), "with no active player camera the ownerless view has seat 0");
    Test_Check(Com_SplitViewMayWriteSeat(false, -1), "a negative count is no active camera");
}

int main(void) {
    test_ownerless_view();
    test_layout();
    test_ports();
    test_aspect_and_clamp();
    test_dividers();
    test_routing();
    test_many_views();
    test_forward();
    return 0;
}
