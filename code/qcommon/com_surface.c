/* SPDX-License-Identifier: GPL-3.0-or-later */
/**
 * @file com_surface.c
 * @brief The seat to surface routing. See com_surface.h.
 */
#include "qcommon/com_surface.h"

#include <math.h>
#include <string.h>

static bool surface_ok(const Com_SurfaceMap *map, int surface) {
    return map != NULL && surface >= 0 && surface < map->surface_count;
}

static bool positive(float value) {
    return value > 0.0f && isfinite(value);
}

/* The grid of MoTech counts whole pixels. A surface of the game has units of its own, so it is laid out as large as whole
 * numbers go, by a power of two. A cell edge is then as exact as a float holds it. */
enum { UNIT_BITS = 31 };

static bool margin_pair(float a, float b) {
    const bool finite = isfinite(a) && isfinite(b);
    return finite && a >= 0.0f && b >= 0.0f;
}

static bool margins_ok(const Com_SurfaceEdges *safe) {
    return margin_pair(safe->left, safe->top) && margin_pair(safe->right, safe->bottom);
}

/* A length or a place on a surface in whole units, rounded down so that no view passes the edge. */
static int32_t units_of(float value, int shift) {
    const double units = floor(ldexp((double)value, shift));
    return units < (double)INT32_MAX ? (int32_t)units : INT32_MAX;
}

static float from_units(int32_t units, int shift) {
    return (float)ldexp((double)units, -shift);
}

static bool division_ok(const Com_SurfaceDivision *division) {
    const bool counted = division->count >= 1 && division->count <= COM_SEAT_MAX && division->columns >= 0;
    const bool sized = positive(division->width) && positive(division->height) &&
                       positive(division->width / division->height);
    return counted && sized && margins_ok(&division->safe);
}

/* Plans the grid again inside the safe margins, in the columns of the first plan. False when nothing is left. */
static bool plan_inside(const Com_SurfaceDivision *division, int shift, MoTechViewportGridSpec *spec,
                        MoTechViewportGridLayout *plan) {
    const Com_SurfaceEdges *safe = &division->safe;
    const float right = division->width - safe->right;
    const float bottom = division->height - safe->bottom;
    if (!(right > safe->left) || !(bottom > safe->top)) {
        return false;
    }
    spec->area.px_x = units_of(safe->left, shift);
    spec->area.px_y = units_of(safe->top, shift);
    spec->area.px_w = units_of(right, shift) - spec->area.px_x;
    spec->area.px_h = units_of(bottom, shift) - spec->area.px_y;
    spec->columns = plan->columns;
    return motech_viewport_grid_plan(spec, plan) == MOTECH_OK;
}

/* The rectangles of the first count cells of a plan, in surface units. False for a cell with no area. */
static bool fill_views(const MoTechViewportGridLayout *plan, int count, int shift, Com_ViewRect *views) {
    MoTechViewportCell cells[COM_SEAT_MAX];
    if (motech_viewport_grid_fill(plan, cells, COM_SEAT_MAX) != MOTECH_OK) {
        return false;
    }
    for (int view = 0; view < count; view++) {
        const MoTechViewportPixels *cell = &cells[view].scissor;
        views[view] = (Com_ViewRect){.left = from_units(cell->px_x, shift),
                                     .top = from_units(cell->px_y, shift),
                                     .width = from_units(cell->px_w, shift),
                                     .height = from_units(cell->px_h, shift),
                                     .aspect = cells[view].aspect};
        if (!positive(views[view].width) || !positive(views[view].height)) {
            return false;
        }
    }
    return true;
}

int Com_SurfaceDivide(const Com_SurfaceDivision *division, MoTechViewportGridLayout *grid, Com_ViewRect *rects) {
    if (division == NULL) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    const bool nowhere = grid == NULL && rects == NULL;
    if (nowhere || !division_ok(division)) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    /* ilogbf and not frexpf: the Windows frexpf calls frexp, a name the release audit denies. */
    const int shift = UNIT_BITS - 1 - ilogbf(fmaxf(division->width, division->height));
    MoTechViewportGridSpec spec = {.area = {.px_w = units_of(division->width, shift), .px_h = units_of(division->height, shift)},
                                   .count = (uint32_t)division->count,
                                   .cell_aspect = division->ideal_cell_aspect,
                                   .columns = (uint32_t)division->columns,
                                   .last_row = division->last_row,
                                   .prefer_columns = division->prefer_columns};
    MoTechViewportGridLayout plan;
    if (motech_viewport_grid_plan(&spec, &plan) != MOTECH_OK) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    if (division->count >= 2 && !plan_inside(division, shift, &spec, &plan)) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    Com_ViewRect views[COM_SEAT_MAX];
    if (!fill_views(&plan, division->count, shift, views)) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    if (grid != NULL) {
        *grid = plan;
    }
    if (rects != NULL) {
        memcpy(rects, views, (size_t)division->count * sizeof *rects);
    }
    return COM_SURFACE_OK;
}

float Com_SurfaceGridAspect(const MoTechViewportGridLayout *grid, float base_aspect) {
    if (grid == NULL || grid->columns < 1 || !positive(base_aspect)) {
        return 0.0f;
    }
    return base_aspect * (float)grid->rows / (float)grid->columns;
}

int Com_SurfaceMapInit(Com_SurfaceMap *map, int seat_count) {
    if (map == NULL || seat_count < 1 || seat_count > COM_SEAT_MAX) {
        return COM_SURFACE_ERR_RANGE;
    }
    memset(map, 0, sizeof *map);
    map->seat_count = seat_count;
    return COM_SURFACE_OK;
}

int Com_SurfaceMapAdd(Com_SurfaceMap *map, Com_SurfaceKind kind, float width, float height, int window, int *out) {
    const bool no_room = map == NULL || out == NULL || map->surface_count >= COM_SURFACE_MAX;
    const bool sized = positive(width) && positive(height) && positive(width / height);
    const bool unknown = kind != COM_SURFACE_SHARED && kind != COM_SURFACE_DEDICATED;
    const bool odd = window < 0 || unknown;
    if (no_room || !sized || odd) {
        return COM_SURFACE_ERR_RANGE;
    }
    Com_Surface *surface = &map->surfaces[map->surface_count];
    surface->kind = kind;
    surface->width = width;
    surface->height = height;
    surface->window = window;
    surface->seats = 0;
    *out = map->surface_count++;
    return COM_SURFACE_OK;
}

int Com_SurfaceMapSplit(Com_SurfaceMap *map, int surface, int first_seat, const Com_SurfaceDivision *division,
                        float base_aspect) {
    if (!surface_ok(map, surface) || division == NULL || !positive(base_aspect)) {
        return COM_SURFACE_ERR_RANGE;
    }
    const bool no_seats = first_seat < 0 || division->count < 1;
    if (no_seats || first_seat > map->seat_count - division->count) {
        return COM_SURFACE_ERR_RANGE;
    }
    Com_Surface *target = &map->surfaces[surface];
    if (target->kind != COM_SURFACE_SHARED) {
        return COM_SURFACE_ERR_KIND;
    }
    for (int seat = first_seat; seat < first_seat + division->count; seat++) {
        if (map->targets[seat].bound) {
            return COM_SURFACE_ERR_BOUND;
        }
    }
    Com_SurfaceDivision local = *division;
    local.width = target->width;
    local.height = target->height;
    MoTechViewportGridLayout grid;
    Com_ViewRect rects[COM_SEAT_MAX];
    if (Com_SurfaceDivide(&local, &grid, rects) != COM_SURFACE_OK) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    const float projection_aspect = Com_SurfaceGridAspect(&grid, base_aspect);
    if (!positive(projection_aspect)) {
        return COM_SURFACE_ERR_RANGE;
    }
    for (int view = 0; view < division->count; view++) {
        Com_SurfaceTarget *seat_target = &map->targets[first_seat + view];
        seat_target->rect = rects[view];
        seat_target->bound = true;
        seat_target->surface = surface;
        seat_target->kind = COM_SURFACE_SHARED;
        seat_target->projection_aspect = projection_aspect;
    }
    target->seats += division->count;
    return COM_SURFACE_OK;
}

int Com_SurfaceMapDedicate(Com_SurfaceMap *map, int seat, int surface, float base_aspect) {
    if (!surface_ok(map, surface) || !positive(base_aspect)) {
        return COM_SURFACE_ERR_RANGE;
    }
    if (seat < 0 || seat >= map->seat_count) {
        return COM_SURFACE_ERR_RANGE;
    }
    Com_Surface *target = &map->surfaces[surface];
    if (target->kind != COM_SURFACE_DEDICATED) {
        return COM_SURFACE_ERR_KIND;
    }
    if (map->targets[seat].bound || target->seats != 0) {
        return COM_SURFACE_ERR_BOUND;
    }
    Com_SurfaceTarget *seat_target = &map->targets[seat];
    seat_target->bound = true;
    seat_target->surface = surface;
    seat_target->kind = COM_SURFACE_DEDICATED;
    seat_target->rect = (Com_ViewRect){0.0f, 0.0f, target->width, target->height, target->width / target->height};
    seat_target->projection_aspect = base_aspect;
    target->seats = 1;
    return COM_SURFACE_OK;
}

int Com_SurfaceMapTarget(const Com_SurfaceMap *map, int seat, Com_SurfaceTarget *out) {
    if (map == NULL || out == NULL) {
        return COM_SURFACE_ERR_RANGE;
    }
    if (seat < 0 || seat >= map->seat_count) {
        return COM_SURFACE_ERR_RANGE;
    }
    if (!map->targets[seat].bound) {
        return COM_SURFACE_ERR_UNBOUND;
    }
    *out = map->targets[seat];
    return COM_SURFACE_OK;
}

int Com_SurfaceMapSeats(const Com_SurfaceMap *map, int surface, int *out) {
    if (!surface_ok(map, surface) || out == NULL) {
        return COM_SURFACE_ERR_RANGE;
    }
    int found = 0;
    for (int seat = 0; seat < map->seat_count; seat++) {
        if (map->targets[seat].bound && map->targets[seat].surface == surface) {
            out[found++] = seat;
        }
    }
    return found;
}

int Com_SurfaceMapReset(Com_SurfaceMap *map, int surface) {
    if (!surface_ok(map, surface)) {
        return COM_SURFACE_ERR_RANGE;
    }
    for (int seat = 0; seat < map->seat_count; seat++) {
        if (map->targets[seat].bound && map->targets[seat].surface == surface) {
            memset(&map->targets[seat], 0, sizeof map->targets[seat]);
        }
    }
    map->surfaces[surface].seats = 0;
    return COM_SURFACE_OK;
}
