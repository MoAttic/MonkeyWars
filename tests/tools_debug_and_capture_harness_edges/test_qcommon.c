/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Hostile numbers and sizes of the math, split screen, surface, seat, tick list, badge seed and
 * award units. */
#include "motech/console.h"
#include "motech/status.h"
#include "qcommon/com_award.h"
#include "qcommon/com_badge_seed.h"
#include "qcommon/com_math.h"
#include "qcommon/com_seat.h"
#include "qcommon/com_split.h"
#include "qcommon/com_tick_shot.h"
#include "test_check.h"

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

static const float sizes[][2] = {{1, 1},         {1337, 777}, {419, 1999},
                                 {20000, 10984}, {20000, 1},  {1, 10984}};

static void viewports(void) {
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        for (int count = 1; count <= COM_SEAT_MAX; ++count) {
            const Com_SurfaceDivision spec = {.width = sizes[s][0],
                                              .height = sizes[s][1],
                                              .count = count,
                                              .ideal_cell_aspect = 4.0f / 3.0f};
            Com_ViewRect rects[COM_SEAT_MAX];
            Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK,
                       "every size divides");
            for (int view = 0; view < count; ++view) {
                const Com_ViewRect *r = &rects[view];
                Test_Check(r->left >= 0 && r->top >= 0 && r->width > 0 && r->height > 0 &&
                               r->left + r->width <= sizes[s][0] * 1.0001f &&
                               r->top + r->height <= sizes[s][1] * 1.0001f && isfinite(r->aspect),
                           "every view lies on its surface");
            }
        }
    }
    static const float hostile[] = {0.0f, -0.0f, -1.0f, NAN, INFINITY, -INFINITY};
    MoTechViewportGridLayout grid;
    for (size_t i = 0; i < sizeof hostile / sizeof hostile[0]; ++i) {
        Com_SurfaceDivision spec = {
            .width = hostile[i], .height = 777, .count = 2, .ideal_cell_aspect = 1};
        Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
                   "a hostile width");
        spec.width = 1337;
        spec.ideal_cell_aspect = hostile[i];
        Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
                   "a hostile ideal");
    }
    Com_SurfaceDivision spec = {
        .width = FLT_MAX, .height = FLT_TRUE_MIN, .count = 2, .ideal_cell_aspect = 1};
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
               "an aspect past the floats");
    spec = (Com_SurfaceDivision){.width = 1, .height = 1, .count = INT_MAX, .ideal_cell_aspect = 1};
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT, "too many views");
    spec.count = INT_MIN;
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT, "negative views");
    spec.count = 2;
    spec.columns = INT_MIN;
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
               "negative columns");
    Test_Check(Com_SurfaceDivide(nullptr, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT &&
                   Com_SurfaceDivide(&spec, nullptr, nullptr) == COM_SURFACE_ERR_VIEWPORT &&
                   Com_SurfaceGridAspect(nullptr, 1) == 0.0f,
               "missing arguments");
}

static void split_screen(void) {
    Com_SurfaceEdges safe = {0};
    Test_Check(!Com_SplitClamp(NAN, 0, 1, 1, 10, 10, &safe) &&
                   !Com_SplitClamp(0, 0, NAN, 1, 10, 10, &safe) &&
                   !Com_SplitClamp(0, 0, -5, 5, 10, 10, &safe) &&
                   !Com_SplitClamp(10, 0, 5, 5, 10, 10, &safe) &&
                   !Com_SplitClamp(0, 0, 1, 1, 10, 10, nullptr),
               "no area");
    Test_Check(Com_SplitClamp(-FLT_MAX, -INFINITY, INFINITY, INFINITY, 1, 1, &safe) == false,
               "an edge that is not a number has no area");
    Test_Check(Com_SplitClamp(-5, -5, FLT_MAX, FLT_MAX, 20000, 10984, &safe) &&
                   safe.right == 20000 && safe.bottom == 10984 && safe.left == 0,
               "a huge view is the surface");
    Test_Check(Com_SplitAspect(0, 1) == 0 && Com_SplitAspect(1, NAN) == 0 &&
                   Com_SplitAspect(-1, -1) == 0,
               "no area has no aspect");

    float forward[3] = {7, 7, 7};
    float matrix[16] = {0};
    Test_Check(!Com_SplitForward(matrix, forward) && forward[0] == 7, "no direction");
    matrix[2] = NAN;
    Test_Check(!Com_SplitForward(matrix, forward) && forward[0] == 7,
               "not a number has no direction");
    matrix[2] = FLT_TRUE_MIN;
    Test_Check(!Com_SplitForward(matrix, forward), "a subnormal row has no direction");

    const int devices[] = {INT_MIN, INT_MAX, -1, 0, 0};
    Test_Check(Com_SplitPortOf(devices, 5, 0, COM_SEAT_MAX) == 1,
               "no device takes the lowest free port");
    Test_Check(Com_SplitPortOf(devices, 5, 1, COM_SEAT_MAX) == 2, "then the next");
    Test_Check(
        Com_SplitPortOf(devices, 5, INT_MIN, 4) == 0 && Com_SplitPortOf(devices, 5, 5, 4) == 0 &&
            Com_SplitPortOf(devices, INT_MIN, 0, 4) == 0 &&
            Com_SplitPortOf(devices, 5, 0, INT_MAX) == 0 && Com_SplitPortOf(nullptr, 5, 0, 4) == 0,
        "outside the contract");
    Test_Check(Com_SplitPortOf(devices, 5, 1, 1) == 0, "no port is free");

    Com_SurfaceDivision spec = {
        .width = 1337, .height = 777, .count = 3, .ideal_cell_aspect = 4.0f / 3.0f};
    Test_Check(Com_SplitApplyLayout(INT_MIN, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyLayout(INT_MAX, 2, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(-1, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(0, nullptr) == COM_SPLIT_ERR_LAYOUT,
               "no such layout");

    Com_SplitSeatSurface surfaces[COM_SEAT_MAX] = {0};
    enum { VIEWS = 65 };
    int ports[VIEWS];
    for (int i = 0; i < VIEWS; ++i)
        ports[i] = i % COM_SEAT_MAX;
    static Com_SplitRoute route;
    for (int i = 0; i < 200; ++i) {
        const int views = 1 + i % VIEWS;
        surfaces[0] = (Com_SplitSeatSurface){i % 2, 419, 1999};
        Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, views, 20000, 10984, 1) ==
                       COM_SPLIT_OK,
                   "route again");
        Com_SurfaceTarget target;
        for (int view = 0; view < views; ++view)
            Test_Check(Com_SplitTarget(&route, view, &target) == COM_SPLIT_OK &&
                           target.rect.width > 0,
                       "every view has a target");
        Test_Check(Com_SplitTarget(&route, views, &target) == COM_SPLIT_ERR_RANGE &&
                       Com_SplitTarget(&route, INT_MIN, &target) == COM_SPLIT_ERR_RANGE,
                   "no such view");
    }
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, INT_MIN, 1, 1, 1) ==
                       COM_SPLIT_ERR_RANGE &&
                   Com_SplitRouteViews(&route, spec, surfaces, ports, 0, 1, 1, 1) ==
                       COM_SPLIT_ERR_RANGE,
               "views out of range");
    ports[0] = INT_MIN;
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, 1, 1, 1, 1) ==
                   COM_SPLIT_ERR_RANGE,
               "no such port");
    ports[0] = 0;
    surfaces[0] = (Com_SplitSeatSurface){1, NAN, 777};
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, 1, 1, 1, 1) ==
                   COM_SPLIT_ERR_SURFACE,
               "a surface with no size");
}

static void seats(void) {
    Com_SeatTable table;
    Test_Check(Com_SeatTableInit(&table, INT_MIN) == COM_SEAT_ERR_RANGE &&
                   Com_SeatTableInit(&table, COM_SEAT_MAX + 1) == COM_SEAT_ERR_RANGE &&
                   Com_SeatTableInit(&table, COM_SEAT_MAX) == COM_SEAT_OK,
               "counts");
    Test_Check(Com_SeatGet(&table, INT_MIN) == nullptr && Com_SeatGet(nullptr, 0) == nullptr &&
                   Com_SeatFov(&table, INT_MAX) == 0,
               "no such seat");
    Test_Check(Com_SeatSetFov(&table, 0, INT_MIN) == COM_SEAT_ERR_INVALID &&
                   Com_SeatSetFov(&table, 0, 180) == COM_SEAT_ERR_INVALID &&
                   Com_SeatSetFov(&table, 0, 179) == COM_SEAT_OK,
               "field of view ends");
    Test_Check(Com_SeatBindDevice(&table, 0, INT_MIN) == COM_SEAT_ERR_RANGE &&
                   Com_SeatBindDevice(&table, 0, INT_MAX) == COM_SEAT_OK &&
                   Com_SeatBindDevice(&table, 1, INT_MAX) == COM_SEAT_ERR_DUPLICATE,
               "devices");
    Test_Check(Com_SeatSetHudLayout(&table, 0, (Com_HudLayout)COM_HUD_LAYOUT_COUNT) ==
                   COM_SEAT_ERR_INVALID,
               "no such layout");
    char name[COM_SEAT_PROFILE_BYTES + 1];
    memset(name, 'n', sizeof name);
    name[COM_SEAT_PROFILE_BYTES] = '\0';
    Test_Check(Com_SeatSetProfile(&table, 0, name) == COM_SEAT_ERR_INVALID &&
                   Com_SeatSetProfile(&table, 0, nullptr) == COM_SEAT_ERR_INVALID,
               "a name that does not fit");
    name[COM_SEAT_PROFILE_BYTES - 1] = '\0';
    Test_Check(Com_SeatSetProfile(&table, 0, name) == COM_SEAT_OK, "the longest name");
    char cvar[8];
    Test_Check(Com_PakCvarName(-1, cvar, sizeof cvar) == COM_SEAT_ERR_RANGE &&
                   Com_PakCvarName(INT_MAX - 1, cvar, sizeof cvar) == COM_SEAT_ERR_RANGE &&
                   Com_PakCvarName(0, cvar, 0) == COM_SEAT_ERR_RANGE &&
                   Com_SeatPakCvar(&table, 7, cvar, 8) == 0 && !strcmp(cvar, "in_pak8"),
               "pak names");
}

static void tick_lists(void) {
    Com_TickTrack track = {.count = 9};
    Test_Check(!Com_TickTrackParse(nullptr, &track) && !Com_TickTrackParse("1", nullptr) &&
                   track.count == 9,
               "missing arguments");
    char list[1024];
    size_t used = 0;
    for (int i = 0; i <= COM_TICK_SHOT_MAX; ++i) {
        if (i == COM_TICK_SHOT_MAX)
            Test_Check(Com_TickTrackParse(list, &track) && track.count == COM_TICK_SHOT_MAX,
                       "a full list");
        used += (size_t)snprintf(list + used, sizeof list - used, "%s%d", i ? "," : "", i);
    }
    Test_Check(!Com_TickTrackParse(list, &track) && track.count == COM_TICK_SHOT_MAX,
               "one past a full list");
    Test_Check(!Com_TickTrackAt(&track, UINT32_MAX) && track.missed == COM_TICK_SHOT_MAX &&
                   Com_TickTrackDone(&track),
               "the last tick misses all");
    Com_TickTrackEnd(&track);
    Com_TickTrackEnd(&track);
    Test_Check(track.missed == COM_TICK_SHOT_MAX, "ending again counts nothing");
}

static void badges(void) {
    static const int slots[] = {0, 1, 35, 36, 1000, INT_MAX - 1};
    static const uint32_t seeds[] = {1, 37, 984, UINT32_MAX};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i)
        for (size_t j = 0; j < sizeof seeds / sizeof seeds[0]; ++j) {
            uint8_t first[COM_PROFILE_BYTES] = {0}, again[COM_PROFILE_BYTES] = {0};
            Com_BadgeSeedApply(first, slots[i], seeds[j]);
            memcpy(again, first, sizeof again);
            Com_BadgeSeedApply(again, slots[i], seeds[j]);
            Test_Check(!memcmp(first, again, sizeof first), "applying again changes nothing");
            for (int total = 0; total < COM_SEED_TOTALS; ++total) {
                int32_t value;
                memcpy(&value, first + COM_PROFILE_TOTALS + 4 * (size_t)total, sizeof value);
                Test_Check(value >= 1 && value <= 999, "totals stay small and positive");
            }
        }
}

static void math_edges(void) {
    Test_Check(isnan(Com_Acos(NAN)) && isnan(Com_Acos(INFINITY)) && isnan(Com_Acos(-INFINITY)),
               "no cosine");
    Test_Check(Com_Acos(FLT_MAX) == 0 && Com_Acos(2) == 0 && Com_Acos(1) == 0, "past one is zero");
    Test_Check(Com_Acos(-FLT_MAX) == Com_Acos(-1) && Com_Acos(FLT_TRUE_MIN) == Com_Acos(0),
               "the ends");
    Com_Mat4 out, matrix;
    Com_Mat4Identity(&matrix);
    matrix.elements[0] = 0;
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix), "singular");
    matrix.elements[0] = NAN;
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix), "not a number");
    matrix.elements[0] = INFINITY;
    Test_Check(!Com_Mat4InverseAffine(&out, &matrix), "infinite");

    const Com_Vec3 origin = {0, 0, 0}, ahead = {0, 0, -1}, up = {0, 1, 0};
    Test_Check(!Com_Mat4LookAt(&out, origin, origin, up) &&
                   !Com_Mat4LookAt(&out, origin, ahead, ahead) &&
                   !Com_Mat4LookAt(&out, origin, (Com_Vec3){NAN, 0, 0}, up) &&
                   !Com_Mat4LookAt(&out, origin, (Com_Vec3){FLT_MAX, FLT_MAX, 0}, up) &&
                   !Com_Mat4LookAt(&out, origin, (Com_Vec3){FLT_TRUE_MIN, 0, 0}, up),
               "no view direction");
    static const float bad[][4] = {
        {NAN, 1, 1, 2}, {0, 1, 1, 2},  {180, 1, 1, 2}, {90, 0, 1, 2},        {90, -1, 1, 2},
        {90, 1, 0, 2},  {90, 1, 2, 2}, {90, 1, 2, 1},  {90, INFINITY, 1, 2}, {90, 1, 1, INFINITY}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!Com_Mat4Perspective(&out, bad[i][0], bad[i][1], bad[i][2], bad[i][3]),
                   "no projection");
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s)
        Test_Check(Com_Mat4Perspective(&out, 60, sizes[s][0] / sizes[s][1], 0.1f, 1000) &&
                       isfinite(out.elements[0]) && out.elements[0] > 0,
                   "every surface has a projection");

    Com_Plane plane;
    Test_Check(!Com_PlaneFromPoints(&plane, origin, origin, origin) &&
                   !Com_PlaneFromPoints(&plane, origin, up, up) &&
                   !Com_PlaneFromPoints(&plane, (Com_Vec3){INFINITY, 0, 0}, up, ahead),
               "no plane");
    Com_Bounds bounds = {{1, 1, 1}, {1, 1, 1}};
    Com_PointBounds(&bounds, nullptr, 0);
    Test_Check(bounds.min.x == 0 && bounds.max.z == 0, "no points");
    const Com_Vec3 points[] = {{NAN, 1, -FLT_MAX}, {2, NAN, FLT_MAX}};
    Com_PointBounds(&bounds, points, 2);
    Test_Check(bounds.min.x == 2 && bounds.max.y == 1 && bounds.min.z == -FLT_MAX &&
                   bounds.max.z == FLT_MAX,
               "a number wins over none");
}

static uint64_t profile_masks[COM_PROFILES][COM_AWARD_BANKS];
static bool has_profile(void *context, int profile) {
    (void)context;
    return profile % 2 == 0;
}
static bool get_bit(void *context, int profile, Com_AwardBank bank, int index) {
    (void)context;
    return (profile_masks[profile][bank] >> (unsigned)index & 1U) != 0;
}
static void set_bit(void *context, int profile, Com_AwardBank bank, int index, bool on) {
    (void)context;
    const uint64_t bit = UINT64_C(1) << (unsigned)index;
    profile_masks[profile][bank] =
        on ? profile_masks[profile][bank] | bit : profile_masks[profile][bank] & ~bit;
}

static void awards(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    MoTechConsole *console = motech_console_create(cvars);
    Test_Check(cvars && console, "console");
    const Com_AwardStore store = {has_profile, get_bit, set_bit};
    const Com_AwardStore partial = {has_profile, get_bit, nullptr};
    Com_AwardConsole award = {0};
    Test_Check(!Com_AwardConsoleInit(nullptr, console, &store, nullptr) &&
                   !Com_AwardConsoleInit(&award, nullptr, &store, nullptr) &&
                   !Com_AwardConsoleInit(&award, console, nullptr, nullptr) &&
                   !Com_AwardConsoleInit(&award, console, &partial, nullptr),
               "init refuses");
    Com_AwardConsoleShutdown(nullptr);
    Com_AwardConsoleShutdown(&award);
    for (int i = 0; i < 100; ++i) {
        Test_Check(Com_AwardConsoleInit(&award, console, &store, nullptr), "init again");
        Com_AwardConsoleShutdown(&award);
        Com_AwardConsoleShutdown(&award);
        Test_Check(!motech_console_has_command(console, "badge"), "removed");
    }
    Test_Check(Com_AwardConsoleInit(&award, console, &store, nullptr), "init");

    static const char *const refused[] = {
        "badge grant -1",    "badge grant 36",    "badge grant 2147483648",
        "badge grant 1 8",   "badge grant 1 -1",  "badge grant 1 1",
        "badge grant",       "badge mask",        "badge mask 0x",
        "badge mask g",      "badge mask -1",     "badge mask 11111111111111111",
        "badge all 0 extra", "badge grant 1 0 0", "badge bogus"};
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; ++i)
        (void)motech_console_exec(console, refused[i]);
    for (int profile = 0; profile < COM_PROFILES; ++profile)
        Test_Check(profile_masks[profile][COM_AWARD_BADGE] == 0, "a refused line changes nothing");
    (void)motech_console_exec(console, "badge mask FFFFFFFFFFFFFFFF");
    Test_Check(Com_AwardMask(&award, 0, COM_AWARD_BADGE) == (UINT64_C(1) << 36U) - 1U &&
                   profile_masks[1][COM_AWARD_BADGE] == 0,
               "the mask is cut to the bank and skips absent profiles");

    Test_Check(Com_AwardBankName((Com_AwardBank)-1) == nullptr &&
                   Com_AwardBankName(COM_AWARD_BANKS) == nullptr &&
                   Com_AwardBankCount((Com_AwardBank)INT_MAX) == 0,
               "no such bank");
    Test_Check(Com_AwardMask(&award, INT_MIN, COM_AWARD_BADGE) == 0 &&
                   Com_AwardMask(&award, COM_PROFILES, COM_AWARD_BADGE) == 0 &&
                   Com_AwardMask(nullptr, 0, COM_AWARD_BADGE) == 0 &&
                   !Com_AwardSetMask(&award, 1, COM_AWARD_BADGE, 1) &&
                   !Com_AwardSetMask(&award, INT_MAX, COM_AWARD_BADGE, 1) &&
                   !Com_AwardSetMask(nullptr, 0, COM_AWARD_BADGE, 1),
               "no such profile");
    Com_AwardConsoleShutdown(&award);
    motech_console_destroy(console);
    motech_cvar_registry_destroy(cvars);
}

int main(void) {
    viewports();
    split_screen();
    seats();
    tick_lists();
    badges();
    math_edges();
    awards();
    return 0;
}
