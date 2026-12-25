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

int Com_SurfaceMapInit(Com_SurfaceMap *map, int seat_count) {
    if (map == NULL || seat_count < 1 || seat_count > COM_SEAT_MAX) {
        return COM_SURFACE_ERR_RANGE;
    }
    memset(map, 0, sizeof *map);
    map->seat_count = seat_count;
    return COM_SURFACE_OK;
}

int Com_SurfaceMapAdd(Com_SurfaceMap *map, Com_SurfaceKind kind, float width, float height, int window, int *out) {
    if (map == NULL || out == NULL || map->surface_count >= COM_SURFACE_MAX || !positive(width) ||
        !positive(height) || !positive(width / height) || window < 0 ||
        (kind != COM_SURFACE_SHARED && kind != COM_SURFACE_DEDICATED)) {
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

int Com_SurfaceMapSplit(Com_SurfaceMap *map, int surface, int first_seat, const Com_ViewportSpec *spec,
                        float base_aspect) {
    if (!surface_ok(map, surface) || spec == NULL || first_seat < 0 || spec->count < 1 ||
        first_seat > map->seat_count - spec->count || !positive(base_aspect)) {
        return COM_SURFACE_ERR_RANGE;
    }
    Com_Surface *target = &map->surfaces[surface];
    if (target->kind != COM_SURFACE_SHARED) {
        return COM_SURFACE_ERR_KIND;
    }
    for (int seat = first_seat; seat < first_seat + spec->count; seat++) {
        if (map->targets[seat].bound) {
            return COM_SURFACE_ERR_BOUND;
        }
    }
    Com_ViewportSpec local = *spec;
    local.width = target->width;
    local.height = target->height;
    Com_ViewportGrid grid;
    if (Com_ViewportPlan(&local, &grid) != COM_VIEWPORT_OK) {
        return COM_SURFACE_ERR_VIEWPORT;
    }
    const float projection_aspect = Com_ViewportProjectionAspect(&grid, base_aspect);
    if (!positive(projection_aspect)) {
        return COM_SURFACE_ERR_RANGE;
    }
    for (int view = 0; view < spec->count; view++) {
        Com_SurfaceTarget *seat_target = &map->targets[first_seat + view];
        if (Com_ViewportRect(&grid, view, &seat_target->rect) != COM_VIEWPORT_OK) {
            return COM_SURFACE_ERR_VIEWPORT;
        }
        seat_target->bound = true;
        seat_target->surface = surface;
        seat_target->kind = COM_SURFACE_SHARED;
        seat_target->projection_aspect = projection_aspect;
    }
    target->seats += spec->count;
    return COM_SURFACE_OK;
}

int Com_SurfaceMapDedicate(Com_SurfaceMap *map, int seat, int surface, float base_aspect) {
    if (!surface_ok(map, surface) || seat < 0 || seat >= map->seat_count || !positive(base_aspect)) {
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
    if (map == NULL || out == NULL || seat < 0 || seat >= map->seat_count) {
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
