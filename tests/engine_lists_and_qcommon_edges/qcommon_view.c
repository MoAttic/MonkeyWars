/* SPDX-License-Identifier: GPL-3.0-or-later */
/* SHA-256 vectors, viewport and split math on odd surfaces, tick shots at odd refresh rates and
 * seeded badges. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "qcommon/com_badge_seed.h"
#include "qcommon/com_sha256.h"
#include "qcommon/com_split.h"
#include "qcommon/com_tick_shot.h"
#include "test_check.h"

void Test_View(void);

static void digest_of_a(size_t size, const char *expected) {
    char *data = malloc(size ? size : 1);
    char out[65];
    Test_Check(data != NULL, "sha: buffer");
    memset(data, 'a', size);
    Com_SHA256(data, size, out);
    Test_Check(!strcmp(out, expected), expected);
    free(data);
}

static void test_sha256(void) {
    digest_of_a(0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    digest_of_a(55, "9f4390f8d30c2dd92ec9f095b65e2b9ae9b0a925a5258e241c9f1e910f734318");
    digest_of_a(56, "b35439a4ac6f0948b6d6f9e3c6af0f5f590ce20f1bde7090ef7970686ec6738a");
    digest_of_a(64, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
    digest_of_a(119, "31eba51c313a5c08226adf18d4a359cfdfd8d2e816b13f4af952f7ea6584dcfb");
    digest_of_a(120, "2f3d335432c70b580af0e8e1b3674a7c020d683aa5f73aaaedfdc55af904c21c");
    digest_of_a(128, "6836cf13bac400e9105071cd6af47084dfacad4e5e302c94bfed24e013afb73e");
    digest_of_a(1000000, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");

    unsigned char data[129];
    char whole[65], parts[65];
    for (size_t i = 0; i < sizeof data; ++i)
        data[i] = (unsigned char)(i * 7);
    Com_SHA256(data, sizeof data, whole);
    for (size_t cut = 0; cut <= sizeof data; ++cut) {
        ComSHA256 state;
        Com_SHA256Begin(&state);
        Com_SHA256Update(&state, data, cut);
        Com_SHA256Update(&state, NULL, 0);
        Com_SHA256Update(&state, data + cut, sizeof data - cut);
        Com_SHA256End(&state, parts);
        Test_Check(!strcmp(whole, parts), "sha: any split gives one digest");
    }
}

static void check_grid(float width, float height, int count) {
    const Com_SurfaceDivision spec = {
        .width = width, .height = height, .ideal_cell_aspect = 4.0f / 3.0f, .count = count};
    Com_ViewRect rects[COM_SEAT_MAX];
    Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK, "viewport: divide");
    for (int i = 0; i < count; ++i) {
        const Com_ViewRect *r = &rects[i];
        Test_Check(r->width > 0.0f && r->height > 0.0f && isfinite(r->aspect),
                   "viewport: a cell has an area");
        Test_Check(r->left >= 0.0f && r->top >= 0.0f && r->left + r->width <= width * 1.0001f &&
                       r->top + r->height <= height * 1.0001f,
                   "viewport: a cell stays on the surface");
    }
}

static void test_viewport(void) {
    const float most = 16777216.0f;
    const float sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {most, 1}, {most, most}, {1, most}};
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; ++i)
        for (int count = 1; count <= COM_SEAT_MAX; ++count)
            check_grid(sizes[i][0], sizes[i][1], count);

    Com_SurfaceDivision spec = {.ideal_cell_aspect = 1.0f, .count = 2};
    MoTechViewportGridLayout grid;
    static const float bad[][2] = {{0, 0}, {-1, 1}, {NAN, 1}, {INFINITY, 1}, {FLT_MAX, FLT_MIN}};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        spec.width = bad[i][0];
        spec.height = bad[i][1];
        Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
                   "viewport: a hostile surface");
    }
    spec.width = spec.height = 10.0f;
    spec.safe = (Com_SurfaceEdges){5.0f, 0.0f, 5.0f, 0.0f};
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
               "viewport: margins leave no area");
    spec.count = 1;
    Com_ViewRect whole;
    Test_Check(Com_SurfaceDivide(&spec, NULL, &whole) == COM_SURFACE_OK && whole.width == 10.0f,
               "viewport: one view keeps the whole surface");
    spec.count = INT_MIN;
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
               "viewport: negative count");
    spec.count = 1;
    spec.columns = INT_MAX;
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
               "viewport: too many columns");
    spec = (Com_SurfaceDivision){.width = 10,
                                 .height = 10,
                                 .ideal_cell_aspect = 1,
                                 .count = 2,
                                 .last_row = (MoTechViewportLastRow)9};
    Test_Check(Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_ERR_VIEWPORT,
               "viewport: no such last row");
    Test_Check(Com_SurfaceGridAspect(NULL, 1.0f) == 0.0f, "viewport: no grid");
}

static void test_split(void) {
    Test_Check(Com_SplitAspect(0, 0) == 0.0f && Com_SplitAspect(1, 0) == 0.0f &&
                   Com_SplitAspect(NAN, 1) == 0.0f,
               "split: no area");
    Com_SurfaceEdges safe;
    Test_Check(Com_SplitClamp(-5, -5, 100, 100, 1, 1, &safe) && safe.right == 1.0f &&
                   safe.left == 0.0f,
               "split: clamp to one pixel");
    Test_Check(!Com_SplitClamp(0, 0, 10, 10, 0, 0, &safe) &&
                   !Com_SplitClamp(NAN, 0, 1, 1, 9, 9, &safe) &&
                   !Com_SplitClamp(0, 0, 1, 1, 9, 9, NULL),
               "split: nothing to clamp");

    Com_SurfaceDivision spec = {
        .width = 1920, .height = 1080, .ideal_cell_aspect = 4.0f / 3.0f, .count = 3};
    Test_Check(Com_SplitApplyLayout(COM_SPLIT_LAYOUT_COUNT, 2, &spec) == COM_SPLIT_ERR_LAYOUT,
               "split: bad layout");
    Test_Check(Com_SplitApplyPlacement(-1, &spec) == COM_SPLIT_ERR_LAYOUT, "split: bad placement");
    Test_Check(Com_SplitApplyPlacement(COM_SPLIT_PLACE_RIGHT, &spec) == COM_SPLIT_OK &&
                   spec.last_row == MOTECH_VIEWPORT_ROW_RIGHT,
               "split: the third view moves right");

    const int devices[4] = {INT_MIN, 0, 0, INT_MAX};
    Test_Check(Com_SplitPortOf(devices, 4, 0, 4) == 1 && Com_SplitPortOf(devices, 4, 3, 4) == 2,
               "split: owners with no port take free seats");
    Test_Check(Com_SplitPortOf(devices, 4, 4, 4) == 0 &&
                   Com_SplitPortOf(devices, 4, 0, COM_SEAT_MAX + 1) == 0,
               "split: outside the contract");

    Com_SplitSeatSurface surfaces[COM_SEAT_MAX] = {0};
    const int ports[2] = {0, 1};
    const int wild[1] = {COM_SEAT_MAX};
    static Com_SplitRoute route;
    Com_SurfaceTarget target;
    surfaces[1] = (Com_SplitSeatSurface){.window = 2, .width = 419, .height = 1999};
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, wild, 1, 1, 1, 1) == COM_SPLIT_ERR_RANGE,
               "split: a port outside the seats");
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, 2, 0, 0, 1) ==
                   COM_SPLIT_ERR_SURFACE,
               "split: a 0x0 reference surface");
    spec.columns = 0;
    Test_Check(Com_SplitRouteViews(&route, spec, surfaces, ports, 2, 1337, 777, 16.0f / 9.0f) ==
                   COM_SPLIT_OK,
               "split: route two surfaces");
    Test_Check(Com_SplitTarget(&route, 1, &target) == COM_SPLIT_OK && target.rect.height == 1999.0f,
               "split: the dedicated view is whole");
    Test_Check(Com_SplitTarget(&route, 2, &target) == COM_SPLIT_ERR_RANGE,
               "split: view past the end");

    const float flat[16] = {0};
    float forward[3] = {7, 7, 7};
    Test_Check(!Com_SplitForward(flat, forward) && forward[0] == 7.0f, "split: no direction");
}

/* A display at hz shows the 30 Hz game tick current at each of its frames. */
static void run_at(uint32_t hz, size_t taken_expected) {
    Com_TickTrack track;
    size_t taken = 0;
    Test_Check(Com_TickTrackParse("0,1,29,30,31,60", &track), "ticks: list");
    for (uint32_t frame = 0; frame <= hz * 3; ++frame)
        taken += Com_TickTrackAt(&track, frame * 30u / hz);
    Com_TickTrackEnd(&track);
    Test_Check(Com_TickTrackDone(&track) && taken == taken_expected &&
                   taken + track.missed == track.count,
               "ticks: every entry is taken or missed once");
}

static void test_ticks(void) {
    run_at(1, 3); /* ticks 0, 30 and 60 */
    run_at(30, 6);
    run_at(37, 6);
    run_at(984, 6);

    Com_TickTrack track = {.count = 9};
    static const char *const bad[] = {",",  "1,", ",1",     "1,1",        "2,1", "-1",
                                      " 1", "1 ", "108001", "4294967296", "1,,2"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        Test_Check(!Com_TickTrackParse(bad[i], &track) && track.count == 9, bad[i]);
    Test_Check(!Com_TickTrackParse(NULL, &track) && !Com_TickTrackParse("1", NULL), "ticks: null");
    Test_Check(Com_TickTrackParse("", &track) && Com_TickTrackDone(&track) &&
                   !Com_TickTrackAt(&track, 0),
               "ticks: empty list");
    Test_Check(Com_TickTrackParse("108000", &track) &&
                   Com_TickTrackAt(&track, COM_TICK_SHOT_LAST) &&
                   !Com_TickTrackAt(&track, UINT32_MAX),
               "ticks: the last tick");

    char text[512] = "";
    size_t used = 0;
    for (int i = 0; i <= COM_TICK_SHOT_MAX; ++i) {
        used += (size_t)snprintf(text + used, sizeof text - used, "%s%d", i ? "," : "", i);
        Test_Check(Com_TickTrackParse(text, &track) == (i < COM_TICK_SHOT_MAX),
                   "ticks: at most 64 stills");
    }
}

static void test_badges(void) {
    static const int slots[] = {0, 3, 35, 36, INT_MAX - 1};
    for (size_t i = 0; i < sizeof slots / sizeof slots[0]; ++i) {
        uint8_t guard[COM_PROFILE_BYTES + 2], again[COM_PROFILE_BYTES];
        memset(guard, 0x5A, sizeof guard);
        memset(again, 0x5A, sizeof again);
        Com_BadgeSeedApply(guard + 1, slots[i], UINT32_MAX);
        Com_BadgeSeedApply(again, slots[i], UINT32_MAX);
        Test_Check(guard[0] == 0x5A && guard[sizeof guard - 1] == 0x5A,
                   "badges: stays in the record");
        Test_Check(!memcmp(guard + 1, again, sizeof again), "badges: equal seeds, equal records");
        Test_Check(((unsigned)again[COM_PROFILE_CHARACTERS] & 0xA1U) == 0xA1U,
                   "badges: first characters stay");
    }
}

void Test_View(void) {
    test_sha256();
    test_viewport();
    test_split();
    test_ticks();
    test_badges();
}
