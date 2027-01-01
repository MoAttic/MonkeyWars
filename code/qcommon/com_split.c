/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "qcommon/com_split.h"

#include <math.h>
#include <stdlib.h>

int Com_SplitApplyLayout(int layout, int views, Com_SurfaceDivision *division) {
    if (division == NULL || layout < 0 || layout >= COM_SPLIT_LAYOUT_COUNT) {
        return COM_SPLIT_ERR_LAYOUT;
    }
    division->prefer_columns = layout == COM_SPLIT_LAYOUT_COLUMNS;
    division->columns = 0;
    if (views == 2)
        division->columns = division->prefer_columns ? 2 : 1;
    return COM_SPLIT_OK;
}

int Com_SplitApplyPlacement(int placement, Com_SurfaceDivision *division) {
    static const MoTechViewportLastRow rows[COM_SPLIT_PLACE_COUNT] = {
        MOTECH_VIEWPORT_ROW_LEFT, MOTECH_VIEWPORT_ROW_CENTER, MOTECH_VIEWPORT_ROW_RIGHT};
    if (division == NULL || placement < 0 || placement >= COM_SPLIT_PLACE_COUNT) {
        return COM_SPLIT_ERR_LAYOUT;
    }
    division->last_row = rows[placement];
    return COM_SPLIT_OK;
}

/* Whether a device number is one of the seats. */
static bool names_seat(int device, int seats) {
    return device >= 0 && device < seats;
}

/* A device that is a seat holds that seat. */
static void take_named(bool *taken, const int *devices, int count, int seats) {
    for (int i = 0; i < count; i++) {
        if (names_seat(devices[i], seats)) {
            taken[devices[i]] = true;
        }
    }
}

int Com_SplitPortOf(const int *devices, int count, int owner, int seats) {
    bool taken[COM_SEAT_MAX] = {false};
    const bool no_devices = devices == NULL || count < 1;
    const bool bad_owner = owner < 0 || owner >= count;
    const bool bad_seats = seats < 1 || seats > COM_SEAT_MAX;
    if (no_devices || bad_owner || bad_seats) {
        return 0;
    }
    if (names_seat(devices[owner], seats)) {
        return devices[owner];
    }
    take_named(taken, devices, count, seats);
    for (int i = 0; i < count; i++) {
        int slot = 0;
        if (names_seat(devices[i], seats)) {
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

static bool finite_pair(float a, float b) {
    return isfinite(a) && isfinite(b);
}

bool Com_SplitClamp(float left, float top, float width, float height, float surface_width, float surface_height,
                    Com_SurfaceEdges *out) {
    float right = left + width;
    float bottom = top + height;
    if (out == NULL) {
        return false;
    }
    /* A NaN surface edge would pass every comparison below and leave the view unclamped. */
    if (!finite_pair(left, top) || !finite_pair(width, height) || !finite_pair(surface_width, surface_height)) {
        *out = (Com_SurfaceEdges){0.0f, 0.0f, 0.0f, 0.0f};
        return false;
    }
    left = left < 0.0f ? 0.0f : left;
    top = top < 0.0f ? 0.0f : top;
    right = right > surface_width ? surface_width : right;
    bottom = bottom > surface_height ? surface_height : bottom;
    *out = (Com_SurfaceEdges){left, top, right, bottom};
    return right > left && bottom > top;
}

bool Com_SplitDivides(int views, bool sequence) {
    return views > 1 && !sequence;
}

/* Gives each view its seat: the views of the shared surface first, then those with a window of their own. Returns the
 * count on the shared surface, or -1 for a port that is no seat. */
static int number_seats(Com_SplitRoute *route, const Com_SplitSeatSurface *surfaces, const int *ports, int views) {
    int shared = 0;
    int dedicated = 0;
    for (int view = 0; view < views; view++) {
        if (ports[view] < 0 || ports[view] >= COM_SEAT_MAX) {
            return -1;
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
    return shared;
}

static bool add_shared(Com_SplitRoute *route, Com_SurfaceDivision division, float width, float height,
                       float base_aspect) {
    int shared_surface;
    division.count = route->shared;
    division.width = width;
    division.height = height;
    return Com_SurfaceMapAdd(&route->map, COM_SURFACE_SHARED, width, height, 0, &shared_surface) == COM_SURFACE_OK &&
           Com_SurfaceMapSplit(&route->map, shared_surface, 0, &division, base_aspect) == COM_SURFACE_OK;
}

static bool add_dedicated(Com_SplitRoute *route, const Com_SplitSeatSurface *surfaces, const int *ports,
                          float base_aspect) {
    for (int view = 0; view < route->views; view++) {
        const Com_SplitSeatSurface *own = &surfaces[ports[view]];
        int surface;
        if (own->window == 0) {
            continue;
        }
        if (Com_SurfaceMapAdd(&route->map, COM_SURFACE_DEDICATED, own->width, own->height, own->window, &surface) !=
                COM_SURFACE_OK ||
            Com_SurfaceMapDedicate(&route->map, route->seat_of[view], surface, base_aspect) != COM_SURFACE_OK) {
            return false;
        }
    }
    return true;
}

static bool route_room(Com_SplitRoute *route, int views) {
    if (views <= route->room) {
        return true;
    }
    int *seat_of = realloc(route->seat_of, (size_t)views * sizeof *seat_of);
    if (seat_of == NULL) {
        return false;
    }
    route->seat_of = seat_of;
    route->room = views;
    return true;
}

int Com_SplitRouteViews(Com_SplitRoute *route, Com_SurfaceDivision division, const Com_SplitSeatSurface *surfaces,
                        const int *ports, int views, float reference_width, float reference_height,
                        float base_aspect) {
    const bool missing = route == NULL || surfaces == NULL || ports == NULL;
    if (missing || views < 1) {
        return COM_SPLIT_ERR_RANGE;
    }
    /* A routing that fails names no view. */
    route->views = 0;
    route->shared = 0;
    if (!route_room(route, views)) {
        return COM_SPLIT_ERR_MEMORY;
    }
    const int shared = number_seats(route, surfaces, ports, views);
    if (shared < 0) {
        return COM_SPLIT_ERR_RANGE;
    }
    if (Com_SurfaceMapInit(&route->map, views) != COM_SURFACE_OK) {
        return COM_SPLIT_ERR_SURFACE;
    }
    route->views = views;
    route->shared = shared;
    if (shared > 0 && !add_shared(route, division, reference_width, reference_height, base_aspect)) {
        return COM_SPLIT_ERR_SURFACE;
    }
    if (!add_dedicated(route, surfaces, ports, base_aspect)) {
        return COM_SPLIT_ERR_SURFACE;
    }
    return COM_SPLIT_OK;
}

void Com_SplitRouteFree(Com_SplitRoute *route) {
    if (route == NULL) {
        return;
    }
    Com_SurfaceMapFree(&route->map);
    free(route->seat_of);
    *route = (Com_SplitRoute){0};
}

int Com_SplitTarget(const Com_SplitRoute *route, int view, Com_SurfaceTarget *out) {
    if (route == NULL || view < 0 || view >= route->views) {
        return COM_SPLIT_ERR_RANGE;
    }
    if (Com_SurfaceMapTarget(&route->map, route->seat_of[view], out) != COM_SURFACE_OK) {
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
