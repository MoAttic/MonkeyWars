/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Math, viewport, surface, split, seat, tick list, badge seed, digest and frame ring units on
 * extreme inputs. */
#include "qcommon/com_badge_seed.h"
#include "qcommon/com_math.h"
#include "qcommon/com_seat.h"
#include "qcommon/com_sha256.h"
#include "qcommon/com_split.h"
#include "qcommon/com_surface.h"
#include "qcommon/com_tick_shot.h"
#include "qcommon/com_viewport.h"
#include "sys/sys_frame_ring.h"

#include <float.h>
#include <limits.h>
#include <math.h>

#include "../test_text.h"
#include "deep_check.h"

static const float k_hostile[] = {0.0f, -0.0f, -1.0f, NAN, INFINITY, -INFINITY};
enum { HOSTILE = sizeof k_hostile / sizeof *k_hostile };
static const float k_sizes[][2] = {{1, 1},         {1337, 777}, {419, 1999},
                                   {20000, 10984}, {1, 10984},  {20000, 1}};
enum { SIZES = sizeof k_sizes / sizeof *k_sizes };

static int finite3(Com_Vec3 v) {
    return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static int same(const Com_Mat4 *a, const Com_Mat4 *b) {
    for (int i = 0; i < 16; ++i)
        if (a->elements[i] != b->elements[i])
            return 0;
    return 1;
}

static void math(void) {
    Com_Mat4 out;
    Com_Mat4Identity(&out);
    Com_Mat4 before = out;
    Com_Mat4 singular = {0};
    EXPECT(!Com_Mat4InverseAffine(&out, &singular));
    singular.elements[0] = NAN;
    EXPECT(!Com_Mat4InverseAffine(&out, &singular));
    EXPECT(same(&out, &before));

    Com_Mat4Multiply(&out, &out, &out);
    EXPECT(same(&out, &before));

    for (int i = 0; i < HOSTILE; ++i) {
        const float bad = k_hostile[i];
        EXPECT(!Com_Mat4Perspective(&out, bad, 1.0f, 0.1f, 100.0f));
        EXPECT(!Com_Mat4Perspective(&out, 60.0f, bad, 0.1f, 100.0f));
        EXPECT(!Com_Mat4Perspective(&out, 60.0f, 1.0f, bad, 100.0f));
        EXPECT(!Com_Mat4Perspective(&out, 60.0f, 1.0f, 0.1f, bad));
    }
    EXPECT(!Com_Mat4Perspective(&out, 180.0f, 1.0f, 0.1f, 100.0f));
    EXPECT(!Com_Mat4Perspective(&out, 60.0f, 1.0f, 100.0f, 100.0f));
    for (int i = 0; i < SIZES; ++i)
        EXPECT(Com_Mat4Perspective(&out, 60.0f, k_sizes[i][0] / k_sizes[i][1], 0.1f, 20000.0f));

    const Com_Vec3 origin = {0, 0, 0}, up = {0, 1, 0};
    EXPECT(!Com_Mat4LookAt(&out, origin, origin, up));
    EXPECT(!Com_Mat4LookAt(&out, origin, (Com_Vec3){0, 5, 0}, up));
    EXPECT(!Com_Mat4LookAt(&out, origin, (Com_Vec3){NAN, 0, 0}, up));
    EXPECT(!Com_Mat4LookAt(&out, origin, (Com_Vec3){FLT_MAX, FLT_MAX, 0}, up));
    EXPECT(!Com_Mat4LookAt(&out, origin, (Com_Vec3){1e-44f, 0, 0}, up));

    Com_Plane plane = {.normal = {7, 7, 7}, .distance = 7};
    EXPECT(!Com_PlaneFromPoints(&plane, origin, origin, origin));
    EXPECT(!Com_PlaneFromPoints(&plane, origin, (Com_Vec3){1, 1, 1}, (Com_Vec3){2, 2, 2}));
    EXPECT(!Com_PlaneFromPoints(&plane, origin, (Com_Vec3){INFINITY, 0, 0}, up));
    EXPECT(plane.distance == 7);
    EXPECT(Com_PlaneFromPoints(&plane, origin, (Com_Vec3){1, 0, 0}, up) && finite3(plane.normal));

    Com_Bounds bounds;
    Com_PointBounds(&bounds, NULL, 0);
    EXPECT(bounds.min.x == 0 && bounds.max.z == 0);
    const Com_Vec3 points[] = {{1, 2, 3}, {NAN, NAN, NAN}, {-1, -2, -3}};
    Com_PointBounds(&bounds, points, 3);
    EXPECT(bounds.min.x == -1 && bounds.max.z == 3);
    Com_Mat4Identity(&out);
    out.elements[0] = -2;
    Com_Mat4Bounds(&bounds, &out, &bounds);
    EXPECT(bounds.min.x == -2 && bounds.max.x == 2);

    EXPECT(isnan(Com_Acos(NAN)) && isnan(Com_Acos(INFINITY)) && isnan(Com_Acos(-INFINITY)));
    EXPECT(Com_Acos(FLT_MAX) == 0.0f && Com_Acos(-FLT_MAX) > 3.14f);
    for (int i = -2000; i <= 2000; ++i) {
        const float angle = Com_Acos((float)i / 1984.0f);
        EXPECT(angle >= 0.0f && angle <= 3.1416f);
    }
}

static void viewports(void) {
    Com_ViewRect rects[COM_VIEWPORT_MAX_CELLS];
    for (int s = 0; s < SIZES; ++s) {
        for (int count = 1; count <= COM_VIEWPORT_MAX_CELLS; ++count) {
            Com_ViewportSpec spec = {.width = k_sizes[s][0],
                                     .height = k_sizes[s][1],
                                     .ideal_cell_aspect = 4.0f / 3.0f,
                                     .count = count};
            EXPECT(Com_ViewportDivide(&spec, rects) == COM_VIEWPORT_OK);
            for (int i = 0; i < count; ++i) {
                EXPECT(rects[i].width > 0 && rects[i].height > 0 && rects[i].left >= 0 &&
                       rects[i].top >= 0);
                EXPECT(rects[i].left + rects[i].width <= k_sizes[s][0] * 1.001f);
                EXPECT(rects[i].top + rects[i].height <= k_sizes[s][1] * 1.001f);
            }
        }
    }
    const Com_ViewportSpec good = {
        .width = 1337, .height = 777, .ideal_cell_aspect = 1, .count = 3};
    Com_ViewportGrid grid;
    static const int counts[] = {INT_MIN, -1, 0, COM_VIEWPORT_MAX_CELLS + 1, INT_MAX};
    for (size_t i = 0; i < sizeof counts / sizeof *counts; ++i) {
        Com_ViewportSpec spec = good;
        spec.count = counts[i];
        EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_RANGE);
        spec = good;
        spec.cell_count = counts[i];
        EXPECT((Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK) == (counts[i] == 0));
    }
    for (int i = 0; i < HOSTILE; ++i) {
        Com_ViewportSpec spec = good;
        spec.width = k_hostile[i];
        EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE);
        spec = good;
        spec.ideal_cell_aspect = k_hostile[i];
        EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE);
        spec = good;
        spec.safe.left = k_hostile[i];
        EXPECT((Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK) == (k_hostile[i] == 0.0f));
    }
    Com_ViewportSpec spec = good;
    spec.safe.left = 2000;
    EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE);
    static const unsigned char twice[] = {0, 0, 1}, outside[] = {0, 1, 255};
    spec = good;
    spec.cells = twice;
    EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_CELLS);
    spec.cells = outside;
    EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_CELLS);
    spec = good;
    spec.columns = -1;
    EXPECT(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_RANGE);
    EXPECT(Com_ViewportPlan(NULL, &grid) == COM_VIEWPORT_ERR_RANGE);
    EXPECT(Com_ViewportPlan(&good, NULL) == COM_VIEWPORT_ERR_RANGE);
    EXPECT(Com_ViewportDivide(&good, NULL) == COM_VIEWPORT_ERR_RANGE);
    EXPECT(Com_ViewportPlan(&good, &grid) == COM_VIEWPORT_OK);
    EXPECT(Com_ViewportRect(&grid, -1, rects) == COM_VIEWPORT_ERR_RANGE);
    EXPECT(Com_ViewportRect(&grid, 3, rects) == COM_VIEWPORT_ERR_RANGE);
    EXPECT(Com_ViewportProjectionAspect(&grid, NAN) == 0.0f &&
           Com_ViewportProjectionAspect(NULL, 1) == 0.0f);
}

static void surfaces_and_split(void) {
    Com_SurfaceMap map;
    EXPECT(Com_SurfaceMapInit(&map, 0) == COM_SURFACE_ERR_RANGE);
    EXPECT(Com_SurfaceMapInit(&map, COM_SEAT_MAX + 1) == COM_SURFACE_ERR_RANGE);
    EXPECT(Com_SurfaceMapInit(&map, COM_SEAT_MAX) == COM_SURFACE_OK);
    int surface = -1;
    for (int i = 0; i < HOSTILE; ++i)
        EXPECT(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, k_hostile[i], 1, 0, &surface) ==
               COM_SURFACE_ERR_RANGE);
    EXPECT(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, FLT_MAX, FLT_MIN, 0, &surface) ==
           COM_SURFACE_ERR_RANGE);
    for (int i = 0; i < COM_SURFACE_MAX; ++i)
        EXPECT(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 419, 1999, 0, &surface) ==
               COM_SURFACE_OK);
    EXPECT(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 1, 1, 0, &surface) == COM_SURFACE_ERR_RANGE);
    Com_ViewportSpec spec = {.ideal_cell_aspect = 1, .count = INT_MAX};
    EXPECT(Com_SurfaceMapSplit(&map, 0, 1, &spec, 1) == COM_SURFACE_ERR_RANGE);
    spec.count = 2;
    EXPECT(Com_SurfaceMapSplit(&map, 0, INT_MAX, &spec, 1) == COM_SURFACE_ERR_RANGE);
    EXPECT(Com_SurfaceMapSplit(&map, -1, 0, &spec, 1) == COM_SURFACE_ERR_RANGE);
    EXPECT(Com_SurfaceMapSplit(&map, 0, 0, &spec, 1) == COM_SURFACE_OK);
    EXPECT(Com_SurfaceMapSplit(&map, 0, 1, &spec, 1) == COM_SURFACE_ERR_BOUND);
    Com_SurfaceTarget target;
    EXPECT(Com_SurfaceMapTarget(&map, 7, &target) == COM_SURFACE_ERR_UNBOUND);
    EXPECT(Com_SurfaceMapTarget(&map, 8, &target) == COM_SURFACE_ERR_RANGE);
    EXPECT(Com_SurfaceMapReset(&map, 0) == COM_SURFACE_OK);
    EXPECT(Com_SurfaceMapTarget(&map, 0, &target) == COM_SURFACE_ERR_UNBOUND);

    const Com_SplitSeatSurface seats[COM_SEAT_MAX] = {{0}, {5, 20000, 10984}};
    const int ports[COM_SEAT_MAX] = {0, 1, 2, 3, 4, 5, 6, 7};
    const Com_ViewportSpec division = {.ideal_cell_aspect = 4.0f / 3.0f};
    Com_SplitRoute route;
    for (int views = 1; views <= COM_SPLIT_MAX; ++views) {
        EXPECT(Com_SplitRouteViews(&route, division, seats, ports, views, 1337, 777, 4.0f / 3.0f) ==
               COM_SPLIT_OK);
        for (int v = 0; v < views; ++v)
            EXPECT(Com_SplitTarget(&route, v, &target) == COM_SPLIT_OK);
        EXPECT(Com_SplitTarget(&route, views, &target) == COM_SPLIT_ERR_RANGE);
    }
    EXPECT(Com_SplitRouteViews(&route, division, seats, ports, 9, 1, 1, 1) == COM_SPLIT_ERR_RANGE);
    EXPECT(Com_SplitRouteViews(&route, division, seats, ports, 2, NAN, 1, 1) ==
           COM_SPLIT_ERR_SURFACE);
    const int wild[] = {INT_MAX};
    EXPECT(Com_SplitRouteViews(&route, division, seats, wild, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE);

    unsigned char cells[COM_VIEWPORT_MAX_CELLS];
    Com_ViewportSpec placed = {
        .width = 1337, .height = 777, .ideal_cell_aspect = 4.0f / 3.0f, .count = 3};
    EXPECT(Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, &placed, cells) == COM_SPLIT_OK);
    EXPECT(placed.cells == cells && cells[2] == 3);
    EXPECT(Com_SplitApplyPlacement(-1, &placed, cells) == COM_SPLIT_ERR_LAYOUT);
    EXPECT(Com_SplitApplyPlacement(INT_MAX, &placed, cells) == COM_SPLIT_ERR_LAYOUT);
    EXPECT(Com_SplitApplyLayout(2, 2, &placed) == COM_SPLIT_ERR_LAYOUT);
    EXPECT(Com_SplitApplyLayout(0, 2, NULL) == COM_SPLIT_ERR_LAYOUT);

    const int devices[] = {INT_MIN, INT_MAX, 0, -1};
    for (int owner = 0; owner < 4; ++owner) {
        const int port = Com_SplitPortOf(devices, 4, owner, 4);
        EXPECT(port >= 0 && port < 4);
    }
    EXPECT(Com_SplitPortOf(NULL, 4, 0, 4) == 0 && Com_SplitPortOf(devices, 4, 4, 4) == 0);
    EXPECT(Com_SplitPortOf(devices, 4, 0, INT_MAX) == 0);

    Com_ViewportSafe safe;
    EXPECT(!Com_SplitClamp(NAN, 0, 10, 10, 100, 100, &safe));
    EXPECT(!Com_SplitClamp(200, 0, 10, 10, 100, 100, &safe));
    EXPECT(Com_SplitClamp(-INFINITY, -5, INFINITY, 50, 100, 100, &safe) == false);
    EXPECT(!Com_SplitClamp(0, 0, 10, 10, 100, 100, NULL));
    EXPECT(Com_SplitAspect(NAN, 1) == 0.0f && Com_SplitAspect(1, 0) == 0.0f);

    float matrix[16] = {0};
    float forward[3] = {9, 9, 9};
    EXPECT(!Com_SplitForward(matrix, forward));
    matrix[2] = NAN;
    EXPECT(!Com_SplitForward(matrix, forward) && forward[0] == 9);
}

static void seats(void) {
    Com_SeatTable table;
    EXPECT(Com_SeatTableInit(NULL, 1) == COM_SEAT_ERR_RANGE);
    EXPECT(Com_SeatTableInit(&table, INT_MAX) == COM_SEAT_ERR_RANGE);
    EXPECT(Com_SeatTableInit(&table, COM_SEAT_MAX) == COM_SEAT_OK);
    EXPECT(Com_SeatGet(&table, -1) == NULL && Com_SeatGet(&table, 8) == NULL &&
           Com_SeatGet(NULL, 0) == NULL);
    EXPECT(Com_SeatBindDevice(&table, 0, INT_MIN) == COM_SEAT_ERR_RANGE);
    EXPECT(Com_SeatBindDevice(&table, 0, INT_MAX) == COM_SEAT_OK);
    EXPECT(Com_SeatBindDevice(&table, 1, INT_MAX) == COM_SEAT_ERR_DUPLICATE);
    EXPECT(Com_SeatSetFov(&table, 0, 180) == COM_SEAT_ERR_INVALID);
    EXPECT(Com_SeatSetFov(&table, 0, -1) == COM_SEAT_ERR_INVALID);
    const int below = -1;
    Com_HudLayout layout;
    memcpy(&layout, &below, sizeof layout);
    EXPECT(Com_SeatSetHudLayout(&table, 0, layout) == COM_SEAT_ERR_INVALID);
    char name[COM_SEAT_PROFILE_BYTES + 1];
    memset(name, 'a', sizeof name);
    name[COM_SEAT_PROFILE_BYTES] = '\0';
    EXPECT(Com_SeatSetProfile(&table, 0, name) == COM_SEAT_ERR_INVALID);
    name[COM_SEAT_PROFILE_BYTES - 1] = '\0';
    EXPECT(Com_SeatSetProfile(&table, 0, name) == COM_SEAT_OK);
    EXPECT(Com_SeatSetProfile(&table, 0, NULL) == COM_SEAT_ERR_INVALID);
    char cvar[8];
    EXPECT(Com_SeatPakCvar(&table, 0, cvar, sizeof cvar) == COM_SEAT_OK &&
           strcmp(cvar, "in_pak1") == 0);
    EXPECT(Com_SeatPakCvar(&table, 0, cvar, 7) == COM_SEAT_ERR_RANGE);
    EXPECT(Com_PakCvarName(0, cvar, 0) == COM_SEAT_ERR_RANGE);
    EXPECT(Com_PakCvarName(-1, cvar, sizeof cvar) == COM_SEAT_ERR_RANGE);
}

static void tick_lists(void) {
    Com_TickTrack track = {.count = 5};
    static const char *const bad[] = {",",   "1,",   ",1", "1,,2", "2,1",    "1,1",
                                      " 1",  "1 ",   "-1", "+1",   "108001", "99999999999999999999",
                                      "1.5", "0x10", "1;2"};
    for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
        EXPECT(!Com_TickTrackParse(bad[i], &track));
    EXPECT(!Com_TickTrackParse(NULL, &track) && !Com_TickTrackParse("1", NULL));
    EXPECT(track.count == 5);
    EXPECT(Com_TickTrackParse("", &track) && track.count == 0 && Com_TickTrackDone(&track));
    EXPECT(!Com_TickTrackAt(&track, UINT32_MAX));

    char list[COM_TICK_SHOT_MAX * 8 + 16];
    size_t used = 0;
    for (int i = 0; i < COM_TICK_SHOT_MAX; ++i)
        used += (size_t)snprintf(list + used, sizeof list - used, "%s%d", i ? "," : "", i);
    EXPECT(Com_TickTrackParse(list, &track) && track.count == COM_TICK_SHOT_MAX);
    Test_Text(list + used, sizeof list - used, ",108000");
    EXPECT(!Com_TickTrackParse(list, &track));
    EXPECT(Com_TickTrackAt(&track, 1) && track.missed == 1);
    EXPECT(!Com_TickTrackAt(&track, 1));
    Com_TickTrackEnd(&track);
    EXPECT(Com_TickTrackDone(&track) && track.missed == COM_TICK_SHOT_MAX - 1);
}

static void badges(void) {
    static const uint32_t seeds[] = {1, 37, 984, UINT32_MAX};
    for (size_t s = 0; s < sizeof seeds / sizeof *seeds; ++s) {
        for (int slot = 0; slot < 40; ++slot) {
            uint8_t *first = calloc(1, COM_PROFILE_BYTES);
            uint8_t *second = calloc(1, COM_PROFILE_BYTES);
            if (!first || !second)
                exit(2);
            Com_BadgeSeedApply(first, slot, seeds[s]);
            Com_BadgeSeedApply(second, slot, seeds[s]);
            EXPECT(memcmp(first, second, COM_PROFILE_BYTES) == 0);
            EXPECT((first[COM_PROFILE_CHARACTERS] & 0xA1u) == 0xA1u);
            for (int i = 0; i < COM_SEED_TOTALS; ++i) {
                int32_t total;
                memcpy(&total, first + COM_PROFILE_TOTALS + (size_t)i * 4u, sizeof total);
                EXPECT(total >= 1 && total <= 999);
            }
            EXPECT(first[0] == 0 && first[COM_PROFILE_BYTES - 1] == 0);
            free(first);
            free(second);
        }
    }
}

static void digests(void) {
    char empty[65], whole[65], parts[65];
    Com_SHA256(NULL, 0, empty);
    EXPECT(strcmp(empty, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855") == 0);
    uint8_t bytes[419];
    for (size_t i = 0; i < sizeof bytes; ++i)
        bytes[i] = (uint8_t)(i * 37u);
    static const size_t lengths[] = {1, 55, 56, 63, 64, 65, 127, 128, 419};
    static const size_t steps[] = {1, 37, 64, 984};
    for (size_t l = 0; l < sizeof lengths / sizeof *lengths; ++l) {
        Com_SHA256(bytes, lengths[l], whole);
        for (size_t s = 0; s < sizeof steps / sizeof *steps; ++s) {
            ComSHA256 state;
            Com_SHA256Begin(&state);
            for (size_t at = 0; at < lengths[l]; at += steps[s]) {
                Com_SHA256Update(&state, NULL, 0);
                const size_t rest = lengths[l] - at;
                Com_SHA256Update(&state, bytes + at, rest < steps[s] ? rest : steps[s]);
            }
            Com_SHA256End(&state, parts);
            EXPECT(strcmp(whole, parts) == 0);
        }
    }
}

typedef struct {
    int waits, releases;
    bool fail;
} Fences;

static bool fence_wait(void *context, void *fence) {
    Fences *f = context;
    ++f->waits;
    return !f->fail;
}

static void fence_release(void *context, void *fence) {
    ++((Fences *)context)->releases;
}

static void frame_ring(void) {
    Fences fences = {0};
    const SysFrameRingOps ops = {fence_wait, fence_release, &fences, NULL};
    SysFrameRing ring = {0};
    int fence = 0;
    for (int i = 0; i < 37; ++i) {
        EXPECT(sys_frame_ring_ready(&ring, &ops));
        EXPECT(sys_frame_ring_begin(&ring, &ops));
        sys_frame_ring_end(&ring, i % 3 ? &fence : NULL);
    }
    sys_frame_ring_clear(&ring, &ops);
    EXPECT(fences.releases == 24 && ring.next == 0);
    fences.fail = true;
    sys_frame_ring_end(&ring, &fence);
    sys_frame_ring_end(&ring, NULL);
    EXPECT(!sys_frame_ring_begin(&ring, &ops));
    EXPECT(ring.slot[0] == NULL && fences.releases == 25);
}

int main(void) {
    math();
    viewports();
    surfaces_and_split();
    seats();
    tick_lists();
    badges();
    digests();
    frame_ring();
    return deep_failures ? 1 : 0;
}
