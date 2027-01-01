/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Layer 1: the seat to surface routing (com_surface.h) on surfaces of unusual size and on refused values. */
#include "qcommon/com_seat.h"
#include "qcommon/com_surface.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>

static const float sizes[][2] = {{20000.0f, 10984.0f}, {1337.0f, 777.0f}, {419.0f, 1999.0f}};

static void routing(void) {
    for (size_t s = 0; s < sizeof sizes / sizeof *sizes; ++s) {
        const float aspect = sizes[s][0] / sizes[s][1];
        const Com_SurfaceDivision spec = {.ideal_cell_aspect = 4.0f / 3.0f, .count = 2};
        static Com_SurfaceMap map;
        int shared = -1;
        int own = -1;
        Com_SurfaceTarget target;
        Test_Check(Com_SurfaceMapInit(&map, 3) == COM_SURFACE_OK &&
                       Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, sizes[s][0], sizes[s][1], 0, &shared) ==
                           COM_SURFACE_OK &&
                       Com_SurfaceMapAdd(&map, COM_SURFACE_DEDICATED, sizes[s][0], sizes[s][1], 1, &own) ==
                           COM_SURFACE_OK &&
                       Com_SurfaceMapSplit(&map, shared, 0, &spec, aspect) == COM_SURFACE_OK &&
                       Com_SurfaceMapDedicate(&map, 2, own, aspect) == COM_SURFACE_OK,
                   "two seats share and one has its own");
        Test_Check(Com_SurfaceMapTarget(&map, 2, &target) == COM_SURFACE_OK && target.rect.width == sizes[s][0] &&
                       target.rect.height == sizes[s][1] && target.rect.aspect == aspect,
                   "a dedicated seat has the whole surface");
        Test_Check(Com_SurfaceMapTarget(&map, 1, &target) == COM_SURFACE_OK &&
                       target.rect.left + target.rect.width <= sizes[s][0] &&
                       target.rect.top + target.rect.height <= sizes[s][1],
                   "a shared seat lies on the surface");
    }
}

static void refusals(void) {
    static Com_SurfaceMap map;
    int surface = -1;
    int own = -1;
    Test_Check(Com_SurfaceMapInit(&map, 4) == COM_SURFACE_OK, "a map");
    static const float bad[] = {NAN, INFINITY, 0.0f, -1.0f};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, bad[i], 777.0f, 0, &surface) == COM_SURFACE_ERR_RANGE &&
                       Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 1337.0f, bad[i], 0, &surface) ==
                           COM_SURFACE_ERR_RANGE,
                   "no surface of such a size");
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 1.0e38f, 1.0e-38f, 0, &surface) == COM_SURFACE_ERR_RANGE &&
                   map.surface_count == 0,
               "no surface of an aspect past the float range");
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 1337.0f, 777.0f, 0, &surface) == COM_SURFACE_OK &&
                   Com_SurfaceMapAdd(&map, COM_SURFACE_DEDICATED, 419.0f, 1999.0f, 1, &own) == COM_SURFACE_OK,
               "two surfaces");

    Com_SurfaceDivision spec = {.ideal_cell_aspect = 4.0f / 3.0f, .count = 2};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        Test_Check(Com_SurfaceMapSplit(&map, surface, 0, &spec, bad[i]) == COM_SURFACE_ERR_RANGE &&
                       Com_SurfaceMapDedicate(&map, 0, own, bad[i]) == COM_SURFACE_ERR_RANGE,
                   "no such base aspect");
    Test_Check(Com_SurfaceMapSplit(&map, surface, INT_MAX, &spec, 1.0f) == COM_SURFACE_ERR_RANGE,
               "a first seat past the table");
    spec.count = INT_MAX;
    Test_Check(Com_SurfaceMapSplit(&map, surface, 1, &spec, 1.0f) == COM_SURFACE_ERR_RANGE,
               "a seat count past the table");
    int seats[COM_SEAT_MAX];
    Test_Check(map.surface_count == 2 && Com_SurfaceMapSeats(&map, surface, seats) == 0 &&
                   Com_SurfaceMapSeats(&map, own, seats) == 0,
               "a refusal routed no seat");
}

/* A base aspect that is finite itself but leaves the float range once divided by the grid. */
static void extreme_projection(void) {
    static const struct {
        float width, height, base_aspect;
    } cases[] = {{419.0f, 1999.0f, FLT_MAX}, {1337.0f, 777.0f, FLT_TRUE_MIN}};
    for (size_t i = 0; i < sizeof cases / sizeof *cases; ++i) {
        const Com_SurfaceDivision spec = {.ideal_cell_aspect = 4.0f / 3.0f, .count = 2};
        static Com_SurfaceMap map;
        int surface = -1;
        int seats[COM_SEAT_MAX];
        Test_Check(Com_SurfaceMapInit(&map, 2) == COM_SURFACE_OK &&
                       Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, cases[i].width, cases[i].height, 0, &surface) ==
                           COM_SURFACE_OK,
                   "a surface to divide");
        Test_Check(Com_SurfaceMapSplit(&map, surface, 0, &spec, cases[i].base_aspect) == COM_SURFACE_ERR_RANGE &&
                       Com_SurfaceMapSeats(&map, surface, seats) == 0,
                   "no projection aspect past the float range");
    }
}

int main(void) {
    routing();
    refusals();
    extreme_projection();
    return 0;
}
