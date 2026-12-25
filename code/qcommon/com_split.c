/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_split.h"

#include <math.h>
#include <string.h>

int Com_SplitApplyLayout(int layout, int views, Com_ViewportSpec *spec) {
    if (spec == NULL || layout < 0 || layout >= COM_SPLIT_LAYOUT_COUNT) {
        return COM_SPLIT_ERR_LAYOUT;
    }
    spec->prefer_columns = layout == COM_SPLIT_LAYOUT_COLUMNS;
    spec->columns = views != 2 ? 0 : spec->prefer_columns ? 2 : 1;
    return COM_SPLIT_OK;
}

int Com_SplitApplyPlacement(int placement, Com_ViewportSpec *spec, unsigned char cells[COM_VIEWPORT_MAX_CELLS]) {
    Com_ViewportGrid grid;
    if (spec == NULL || cells == NULL || placement < 0 || placement >= COM_SPLIT_PLACE_COUNT) {
        return COM_SPLIT_ERR_LAYOUT;
    }
    if (Com_ViewportPlan(spec, &grid) != COM_VIEWPORT_OK) {
        return COM_SPLIT_ERR_SURFACE;
    }
    spec->centre_last_row = placement == COM_SPLIT_PLACE_CENTER;
    const int empty = grid.columns * grid.rows - spec->count;
    if (placement != COM_SPLIT_PLACE_RIGHT || empty == 0) {
        return COM_SPLIT_OK;
    }
    /* The views of the last row move right by the cells it leaves empty. */
    const int last_row = (grid.rows - 1) * grid.columns;
    for (int view = 0; view < spec->count; view++) {
        cells[view] = (unsigned char)(view < last_row ? view : view + empty);
    }
    spec->columns = grid.columns;
    spec->cell_count = grid.columns * grid.rows;
    spec->cells = cells;
    return COM_SPLIT_OK;
}

int Com_SplitPortOf(const int *devices, int count, int owner, int seats) {
    bool taken[COM_SEAT_MAX] = {false};
    if (devices == NULL || count < 1 || owner < 0 || owner >= count || seats < 1 || seats > COM_SEAT_MAX) {
        return 0;
    }
    if (devices[owner] >= 0 && devices[owner] < seats) {
        return devices[owner];
    }
    for (int i = 0; i < count; i++) {
        if (devices[i] >= 0 && devices[i] < seats) {
            taken[devices[i]] = true;
        }
    }
    for (int i = 0; i < count; i++) {
        int slot = 0;
        if (devices[i] >= 0 && devices[i] < seats) {
            continue;
        }
        while (slot < seats && taken[slot]) {
            slot++;
        }
        if (slot >= seats) {
            return 0;
        }
        if (i == owner) {
            return slot;
        }
        taken[slot] = true;
    }
    return 0;
}

float Com_SplitAspect(float width, float height) {
    const float aspect = width > 0.0f && height > 0.0f ? width / height : 0.0f;
    return isfinite(aspect) ? aspect : 0.0f;
}

bool Com_SplitClamp(float left, float top, float width, float height, float surface_width, float surface_height,
                    Com_ViewportSafe *out) {
    float right = left + width;
    float bottom = top + height;
    if (out == NULL) {
        return false;
    }
    /* A NaN surface edge would pass every comparison below and leave the view unclamped. */
    if (!isfinite(left) || !isfinite(top) || !isfinite(width) || !isfinite(height) || !isfinite(surface_width) ||
        !isfinite(surface_height)) {
        *out = (Com_ViewportSafe){0.0f, 0.0f, 0.0f, 0.0f};
        return false;
    }
    left = left < 0.0f ? 0.0f : left;
    top = top < 0.0f ? 0.0f : top;
    right = right > surface_width ? surface_width : right;
    bottom = bottom > surface_height ? surface_height : bottom;
    *out = (Com_ViewportSafe){left, top, right, bottom};
    return right > left && bottom > top;
}

int Com_SplitRouteViews(Com_SplitRoute *route, Com_ViewportSpec spec, const Com_SplitSeatSurface *surfaces,
                        const int *ports, int views, float reference_width, float reference_height,
                        float base_aspect) {
    int shared = 0;
    int dedicated = 0;
    int shared_surface;
    if (route == NULL || surfaces == NULL || ports == NULL || views < 1 || views > COM_SPLIT_MAX) {
        return COM_SPLIT_ERR_RANGE;
    }
    memset(route, 0, sizeof *route);
    for (int view = 0; view < views; view++) {
        if (ports[view] < 0 || ports[view] >= COM_SEAT_MAX) {
            return COM_SPLIT_ERR_RANGE;
        }
        if (surfaces[ports[view]].window == 0) {
            route->seat_of[view] = shared++;
        }
    }
    for (int view = 0; view < views; view++) {
        if (surfaces[ports[view]].window != 0) {
            route->seat_of[view] = shared + dedicated++;
        }
    }
    route->views = views;
    route->shared = shared;
    if (Com_SurfaceMapInit(&route->map, views) != COM_SURFACE_OK) {
        return COM_SPLIT_ERR_SURFACE;
    }
    if (shared > 0) {
        spec.count = shared;
        spec.width = reference_width;
        spec.height = reference_height;
        if (Com_SurfaceMapAdd(&route->map, COM_SURFACE_SHARED, reference_width, reference_height, 0, &shared_surface) !=
                COM_SURFACE_OK ||
            Com_SurfaceMapSplit(&route->map, shared_surface, 0, &spec, base_aspect) != COM_SURFACE_OK) {
            return COM_SPLIT_ERR_SURFACE;
        }
    }
    for (int view = 0; view < views; view++) {
        const Com_SplitSeatSurface *own = &surfaces[ports[view]];
        int surface;
        if (own->window == 0) {
            continue;
        }
        if (Com_SurfaceMapAdd(&route->map, COM_SURFACE_DEDICATED, own->width, own->height, own->window, &surface) !=
                COM_SURFACE_OK ||
            Com_SurfaceMapDedicate(&route->map, route->seat_of[view], surface, base_aspect) != COM_SURFACE_OK) {
            return COM_SPLIT_ERR_SURFACE;
        }
    }
    return COM_SPLIT_OK;
}

int Com_SplitTarget(const Com_SplitRoute *route, int view, Com_SurfaceTarget *out) {
    if (route == NULL || view < 0 || view >= route->views ||
        Com_SurfaceMapTarget(&route->map, route->seat_of[view], out) != COM_SURFACE_OK) {
        return COM_SPLIT_ERR_RANGE;
    }
    return COM_SPLIT_OK;
}

bool Com_SplitForward(const float world_to_view[16], float forward[3]) {
    const float x = -world_to_view[2];
    const float y = -world_to_view[6];
    const float z = -world_to_view[10];
    const float length = sqrtf(x * x + y * y + z * z);
    /* An infinite or NaN row, or one whose length overflows, has no direction. */
    if (!(length > 1e-6f) || !isfinite(length)) {
        return false;
    }
    forward[0] = x / length;
    forward[1] = y / length;
    forward[2] = z / length;
    return true;
}
