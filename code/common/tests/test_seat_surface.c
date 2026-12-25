/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The seat contract, the N way viewport division and the seat to surface routing, over seat counts 1 2 3 4 6 8 and the
 * 4:3, 16:9, 21:9 and portrait surfaces. */
#include "qcommon/com_seat.h"
#include "qcommon/com_surface.h"
#include "qcommon/com_viewport.h"
#include "test_check.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *name;
    float width, height;
} Shape;

static const Shape shapes[] = {
    {"4:3", 640.0f, 480.0f},
    {"16:9", 1920.0f, 1080.0f},
    {"21:9", 2560.0f, 1080.0f},
    {"portrait", 1080.0f, 1920.0f},
    {"1337x777", 1337.0f, 777.0f},
    {"419x1999", 419.0f, 1999.0f},
    {"20000x10984", 20000.0f, 10984.0f},
};
static const int counts[] = {1, 2, 3, 4, 6, 8};
static const Com_ViewportSafe safe = {12.0f, 8.0f, 12.0f, 8.0f};

static bool near_to(float a, float b) {
    return fabsf(a - b) <= 0.01f;
}

static Com_ViewportSpec spec_of(const Shape *shape, int count) {
    Com_ViewportSpec spec = {0};
    spec.width = shape->width;
    spec.height = shape->height;
    spec.safe = safe;
    spec.ideal_cell_aspect = 4.0f / 3.0f;
    spec.count = count;
    return spec;
}

static void check_message(bool condition, const char *what, const Shape *shape, int count) {
    char text[160];
    (void)snprintf(text, sizeof text, "%s (%s, %d views)", what, shape->name, count);
    Test_Check(condition, text);
}

/* The grid is the one nearest the ideal cell shape: no other column count scores lower. */
static void check_best_grid(const Shape *shape, const Com_ViewportGrid *grid, int count) {
    const float aspect = shape->width / shape->height;
    const float own = fabsf(log2f(aspect * (float)grid->rows / (float)grid->columns / (4.0f / 3.0f)));
    for (int columns = 1; columns <= count; columns++) {
        const int rows = (count + columns - 1) / columns;
        const float score = fabsf(log2f(aspect * (float)rows / (float)columns / (4.0f / 3.0f)));
        check_message(own <= score + 1.0e-3f, "the grid is the nearest to the ideal cell", shape, count);
    }
}

static void test_division(void) {
    for (size_t s = 0; s < sizeof shapes / sizeof *shapes; s++) {
        for (size_t c = 0; c < sizeof counts / sizeof *counts; c++) {
            const Shape *shape = &shapes[s];
            const int count = counts[c];
            for (int prefer = 0; prefer < 2; prefer++) {
                Com_ViewportSpec spec = spec_of(shape, count);
                Com_ViewportGrid grid;
                Com_ViewRect rects[COM_VIEWPORT_MAX_CELLS];
                spec.prefer_columns = prefer != 0;
                check_message(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK, "the plan is made", shape, count);
                check_message(Com_ViewportDivide(&spec, rects) == COM_VIEWPORT_OK, "the surface divides", shape, count);
                check_message(grid.columns * grid.rows >= count, "the grid holds every view", shape, count);
                check_message(grid.columns * grid.rows < count + grid.columns, "no row is empty", shape, count);
                check_best_grid(shape, &grid, count);
                const float left = count >= 2 ? safe.left : 0.0f;
                const float top = count >= 2 ? safe.top : 0.0f;
                const float right = shape->width - (count >= 2 ? safe.right : 0.0f);
                const float bottom = shape->height - (count >= 2 ? safe.bottom : 0.0f);
                for (int i = 0; i < count; i++) {
                    check_message(rects[i].left >= left - 0.01f && rects[i].top >= top - 0.01f &&
                                      rects[i].left + rects[i].width <= right + 0.01f &&
                                      rects[i].top + rects[i].height <= bottom + 0.01f,
                                  "a view stays inside the safe zone", shape, count);
                    check_message(near_to(rects[i].aspect, rects[i].width / rects[i].height), "the aspect is width over height",
                                  shape, count);
                    check_message(near_to(rects[i].width, rects[0].width) && near_to(rects[i].height, rects[0].height),
                                  "the views are of one size", shape, count);
                    for (int j = i + 1; j < count; j++) {
                        const bool apart = rects[i].left + rects[i].width <= rects[j].left + 0.01f ||
                                           rects[j].left + rects[j].width <= rects[i].left + 0.01f ||
                                           rects[i].top + rects[i].height <= rects[j].top + 0.01f ||
                                           rects[j].top + rects[j].height <= rects[i].top + 0.01f;
                        check_message(apart, "two views never overlap", shape, count);
                    }
                }
                if (count * 1 == grid.columns * grid.rows) {
                    float area = 0.0f;
                    for (int i = 0; i < count; i++) {
                        area += rects[i].width * rects[i].height;
                    }
                    check_message(near_to(area / ((right - left) * (bottom - top)), 1.0f) ||
                                      fabsf(area / ((right - left) * (bottom - top)) - 1.0f) < 1.0e-4f,
                                  "a full grid covers the safe area", shape, count);
                }
            }
        }
    }
}

static void test_known_grids(void) {
    Com_ViewportGrid grid;
    Com_ViewportSpec spec = spec_of(&shapes[0], 1);
    Com_ViewRect rect;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && Com_ViewportRect(&grid, 0, &rect) == COM_VIEWPORT_OK,
               "one view plans");
    Test_Check(near_to(rect.left, 0) && near_to(rect.top, 0) && near_to(rect.width, 640) && near_to(rect.height, 480),
               "one view fills the surface with no safe zone");
    Test_Check(near_to(Com_ViewportProjectionAspect(&grid, 4.0f / 3.0f), 4.0f / 3.0f), "one view keeps the base aspect");

    spec = spec_of(&shapes[0], 2);
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.columns == 1 && grid.rows == 2,
               "two views on 4:3 stack when columns do not win the tie");
    Test_Check(near_to(Com_ViewportProjectionAspect(&grid, 4.0f / 3.0f), 8.0f / 3.0f), "a stacked pair is built for 8:3");
    spec.prefer_columns = true;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.columns == 2 && grid.rows == 1,
               "two views on 4:3 side by side when columns win the tie");
    Test_Check(near_to(Com_ViewportProjectionAspect(&grid, 4.0f / 3.0f), 2.0f / 3.0f), "a side by side pair is built for 2:3");
    spec = spec_of(&shapes[1], 2);
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.columns == 2, "two views on 16:9 side by side");
    spec = spec_of(&shapes[3], 2);
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.rows == 2, "two views on portrait stacked");
    spec = spec_of(&shapes[0], 4);
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.columns == 2 && grid.rows == 2,
               "four views on 4:3 are a two by two grid");
    spec = spec_of(&shapes[0], 3);
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK && grid.columns == 2 && grid.rows == 2,
               "three views on 4:3 use a two by two grid");

    /* Three views centred: the third sits in the middle of the bottom row. */
    Com_ViewRect rects[3];
    spec.centre_last_row = true;
    Test_Check(Com_ViewportDivide(&spec, rects) == COM_VIEWPORT_OK, "three views centre");
    Test_Check(near_to(rects[2].left + rects[2].width * 0.5f, 320.0f) && near_to(rects[2].top, rects[0].top + rects[0].height),
               "the third view is centred on the bottom row");
    Test_Check(near_to(rects[0].top, rects[1].top) && rects[1].left > rects[0].left, "the first two views share the top row");

    /* Three views on a four cell grid keep their slots: slots 0, 1 and 3 leave the bottom left cell empty. */
    static const unsigned char slots[3] = {0, 1, 3};
    spec.centre_last_row = false;
    spec.columns = 2;
    spec.cell_count = 4;
    spec.cells = slots;
    Test_Check(Com_ViewportDivide(&spec, rects) == COM_VIEWPORT_OK, "slot cells divide");
    Test_Check(near_to(rects[2].left, rects[1].left) && near_to(rects[2].top, rects[0].top + rects[0].height),
               "slot 3 is the bottom right cell");

    /* A last row of six views at three columns is full, and eight views at three columns centre the short row. */
    spec = spec_of(&shapes[0], 8);
    spec.columns = 3;
    spec.centre_last_row = true;
    Com_ViewRect eight[8];
    Test_Check(Com_ViewportDivide(&spec, eight) == COM_VIEWPORT_OK, "eight views at three columns divide");
    Test_Check(near_to(eight[6].left - safe.left, (eight[0].width) * 0.5f), "the short row of two is centred");
}

static void test_refusals(void) {
    Com_ViewportGrid grid;
    Com_ViewRect rect;
    Com_ViewportSpec spec = spec_of(&shapes[0], 2);
    Test_Check(Com_ViewportPlan(NULL, &grid) == COM_VIEWPORT_ERR_RANGE, "no spec is refused");
    spec.count = 0;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_RANGE, "no views are refused");
    spec.count = COM_VIEWPORT_MAX_CELLS + 1;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_RANGE, "too many views are refused");
    spec = spec_of(&shapes[0], 2);
    spec.width = 0.0f;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE, "an empty surface is refused");
    spec = spec_of(&shapes[0], 2);
    spec.safe.left = 400.0f;
    spec.safe.right = 400.0f;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE, "a safe zone with no area is refused");
    spec = spec_of(&shapes[0], 2);
    spec.ideal_cell_aspect = 0.0f;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE, "no ideal aspect is refused");
    spec = spec_of(&shapes[0], 2);
    static const unsigned char repeat[2] = {1, 1};
    spec.cell_count = 4;
    spec.cells = repeat;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_CELLS, "a repeated cell is refused");
    static const unsigned char outside[2] = {0, 4};
    spec.cells = outside;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_CELLS, "a cell outside the grid is refused");
    spec = spec_of(&shapes[0], 2);
    spec.columns = 3;
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_RANGE, "more columns than cells are refused");
    spec = spec_of(&shapes[0], 2);
    Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_OK, "a good spec plans");
    Test_Check(Com_ViewportRect(&grid, 2, &rect) == COM_VIEWPORT_ERR_RANGE, "a view past the count is refused");
    Test_Check(Com_ViewportRect(&grid, -1, &rect) == COM_VIEWPORT_ERR_RANGE, "a negative view is refused");
}

/* Non-finite and overflowing numbers are refused and write nothing. */
static void test_non_finite(void) {
    static const float hostile[] = {NAN, INFINITY, -INFINITY, -1.0f};
    Com_ViewportGrid grid = {0};
    Com_SurfaceMap map;
    int surface = -1;
    Test_Check(Com_SurfaceMapInit(&map, 2) == COM_SURFACE_OK, "a map of two seats");
    for (size_t i = 0; i < sizeof hostile / sizeof *hostile; ++i) {
        const float value = hostile[i];
        Com_ViewportSpec spec = spec_of(&shapes[0], 2);
        float *const fields[] = {&spec.width,     &spec.height,     &spec.ideal_cell_aspect, &spec.safe.left,
                                 &spec.safe.top, &spec.safe.right, &spec.safe.bottom};
        for (size_t f = 0; f < sizeof fields / sizeof *fields; ++f) {
            spec = spec_of(&shapes[0], 2);
            *fields[f] = value;
            Test_Check(Com_ViewportPlan(&spec, &grid) == COM_VIEWPORT_ERR_SURFACE && grid.columns == 0,
                       "a hostile viewport number is refused");
        }
        Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, value, 480.0f, 0, &surface) == COM_SURFACE_ERR_RANGE &&
                       Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 640.0f, value, 0, &surface) == COM_SURFACE_ERR_RANGE &&
                       map.surface_count == 0,
                   "a hostile surface size is refused");
    }
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 3.0e38f, 1.0e-38f, 0, &surface) == COM_SURFACE_ERR_RANGE,
               "a size whose aspect overflows is refused");
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 640.0f, 480.0f, -1, &surface) == COM_SURFACE_ERR_RANGE &&
                   Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 640.0f, 480.0f, 0, NULL) == COM_SURFACE_ERR_RANGE,
               "a negative window and a missing result are refused");
    const Com_ViewportSpec good = spec_of(&shapes[0], 2);
    Test_Check(Com_ViewportDivide(&good, NULL) == COM_VIEWPORT_ERR_RANGE, "a division with no room is refused");
    Test_Check(Com_ViewportPlan(&good, &grid) == COM_VIEWPORT_OK &&
                   Com_ViewportProjectionAspect(&grid, NAN) == 0.0f &&
                   Com_ViewportProjectionAspect(&grid, INFINITY) == 0.0f &&
                   Com_ViewportProjectionAspect(NULL, 1.0f) == 0.0f,
               "a hostile base aspect has no projection");
}

static void test_seats(void) {
    Com_SeatTable table;
    char name[16];
    Test_Check(Com_SeatTableInit(&table, 0) == COM_SEAT_ERR_RANGE, "no seats are refused");
    Test_Check(Com_SeatTableInit(&table, COM_SEAT_MAX + 1) == COM_SEAT_ERR_RANGE, "too many seats are refused");
    for (size_t c = 0; c < sizeof counts / sizeof *counts; c++) {
        Test_Check(Com_SeatTableInit(&table, counts[c]) == COM_SEAT_OK, "a table of each count is made");
        for (int seat = 0; seat < counts[c]; seat++) {
            const Com_Seat *entry = Com_SeatGet(&table, seat);
            Test_Check(entry != NULL && entry->index == seat && entry->pak_slot == seat &&
                           entry->input_device == COM_SEAT_NO_DEVICE && entry->fov_degrees == 0 && !entry->invert_y &&
                           entry->hud_layout == COM_HUD_LAYOUT_CENTRE && entry->profile[0] == '\0',
                       "a new seat holds its own pak slot and no other resource");
        }
        Test_Check(Com_SeatGet(&table, counts[c]) == NULL && Com_SeatGet(&table, -1) == NULL, "a seat outside the table is NULL");
    }

    Test_Check(Com_SeatTableInit(&table, 4) == COM_SEAT_OK, "a table of four");
    Test_Check(Com_SeatPakCvar(&table, 0, name, sizeof name) == COM_SEAT_OK && !strcmp(name, "in_pak1"), "seat 0 is in_pak1");
    Test_Check(Com_SeatPakCvar(&table, 3, name, sizeof name) == COM_SEAT_OK && !strcmp(name, "in_pak4"), "seat 3 is in_pak4");
    Test_Check(Com_SeatPakCvar(&table, 4, name, sizeof name) == COM_SEAT_ERR_RANGE, "seat 4 has no pak cvar");
    Test_Check(Com_SeatPakCvar(&table, 0, name, 4) == COM_SEAT_ERR_RANGE, "a name that does not fit is refused");
    Test_Check(Com_PakCvarName(-1, name, sizeof name) == COM_SEAT_ERR_RANGE, "a negative pak slot is refused");

    /* Per seat isolation: a write to one seat leaves every other seat as it was. */
    Test_Check(Com_SeatSetFov(&table, 1, 100) == COM_SEAT_OK && Com_SeatSetInvertY(&table, 2, true) == COM_SEAT_OK &&
                   Com_SeatSetHudLayout(&table, 3, COM_HUD_LAYOUT_CORNERS) == COM_SEAT_OK &&
                   Com_SeatSetProfile(&table, 0, "Mo") == COM_SEAT_OK && Com_SeatBindDevice(&table, 2, 7) == COM_SEAT_OK,
               "each seat takes its own settings");
    Test_Check(Com_SeatFov(&table, 0) == 0 && Com_SeatFov(&table, 1) == 100 && Com_SeatFov(&table, 2) == 0 &&
                   Com_SeatFov(&table, 3) == 0,
               "the field of view is the seat's alone");
    Test_Check(!table.seats[0].invert_y && !table.seats[1].invert_y && table.seats[2].invert_y && !table.seats[3].invert_y,
               "invert Y is the seat's alone");
    Test_Check(table.seats[0].hud_layout == COM_HUD_LAYOUT_CENTRE && table.seats[3].hud_layout == COM_HUD_LAYOUT_CORNERS,
               "the HUD layout is the seat's alone");
    Test_Check(!strcmp(table.seats[0].profile, "Mo") && table.seats[1].profile[0] == '\0', "the profile is the seat's alone");
    Test_Check(table.seats[2].input_device == 7 && table.seats[0].input_device == COM_SEAT_NO_DEVICE, "the device is the seat's alone");

    Test_Check(Com_SeatBindDevice(&table, 1, 7) == COM_SEAT_ERR_DUPLICATE, "a device bound to two seats is refused");
    Test_Check(Com_SeatBindDevice(&table, 2, COM_SEAT_NO_DEVICE) == COM_SEAT_OK && Com_SeatBindDevice(&table, 1, 7) == COM_SEAT_OK,
               "a freed device can move to another seat");
    Test_Check(Com_SeatBindDevice(&table, 9, 1) == COM_SEAT_ERR_RANGE, "a device on a missing seat is refused");
    Test_Check(Com_SeatSetPakSlot(&table, 0, 1) == COM_SEAT_ERR_DUPLICATE, "a pak slot held by another seat is refused");
    Test_Check(Com_SeatSetPakSlot(&table, 0, 6) == COM_SEAT_OK, "a free pak slot is taken");
    Test_Check(Com_SeatPakCvar(&table, 0, name, sizeof name) == COM_SEAT_OK && !strcmp(name, "in_pak7") &&
                   Com_SeatPakCvar(&table, 1, name, sizeof name) == COM_SEAT_OK && !strcmp(name, "in_pak2"),
               "a moved pak slot changes only its seat's cvar");
    Test_Check(Com_SeatSetPakSlot(&table, 0, COM_SEAT_MAX) == COM_SEAT_ERR_RANGE, "a pak slot past the table is refused");
    Test_Check(Com_SeatSetFov(&table, 0, 180) == COM_SEAT_ERR_INVALID && Com_SeatSetFov(&table, 0, -1) == COM_SEAT_ERR_INVALID,
               "an angle outside 0 to 179 is refused");
    Test_Check(Com_SeatSetFov(&table, 7, 90) == COM_SEAT_ERR_RANGE && Com_SeatFov(&table, 7) == 0, "a missing seat has no field of view");
    Test_Check(Com_SeatSetHudLayout(&table, 0, COM_HUD_LAYOUT_COUNT) == COM_SEAT_ERR_INVALID, "an unknown HUD layout is refused");
    Test_Check(Com_SeatSetProfile(&table, 0, "0123456789012345678901234567890123456789") == COM_SEAT_ERR_INVALID,
               "a profile name that does not fit is refused");
    Test_Check(!strcmp(table.seats[0].profile, "Mo"), "a refused profile name leaves the old one");
    Test_Check(Com_SeatSetProfile(&table, 0, "") == COM_SEAT_OK && table.seats[0].profile[0] == '\0', "a profile can be cleared");
}

static void test_surfaces(void) {
    Com_SurfaceMap map;
    Com_SurfaceTarget target;
    int shared = -1, window_a = -1, window_b = -1;
    int seats[COM_SEAT_MAX];
    Test_Check(Com_SurfaceMapInit(&map, 0) == COM_SURFACE_ERR_RANGE, "a map with no seats is refused");
    Test_Check(Com_SurfaceMapInit(&map, 4) == COM_SURFACE_OK, "a map of four seats");
    Test_Check(Com_SurfaceMapTarget(&map, 0, &target) == COM_SURFACE_ERR_UNBOUND, "a seat starts with no target");
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 1920, 1080, 0, &shared) == COM_SURFACE_OK && shared == 0,
               "the shared window surface is added");
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_DEDICATED, 800, 600, 41, &window_a) == COM_SURFACE_OK &&
                   Com_SurfaceMapAdd(&map, COM_SURFACE_DEDICATED, 640, 480, 42, &window_b) == COM_SURFACE_OK,
               "two dedicated window surfaces are added");
    Test_Check(Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, 0, 10, 0, &shared) == COM_SURFACE_ERR_RANGE, "an empty surface is refused");

    /* Seats 0 and 1 split the shared window, seat 2 and 3 float in windows of their own. */
    Com_ViewportSpec spec = spec_of(&shapes[1], 2);
    spec.width = 1.0f;
    spec.height = 1.0f; /* the surface's size replaces these */
    Test_Check(Com_SurfaceMapSplit(&map, 0, 0, &spec, 4.0f / 3.0f) == COM_SURFACE_OK, "two seats split the shared window");
    Test_Check(Com_SurfaceMapDedicate(&map, 2, window_a, 4.0f / 3.0f) == COM_SURFACE_OK &&
                   Com_SurfaceMapDedicate(&map, 3, window_b, 16.0f / 9.0f) == COM_SURFACE_OK,
               "two seats take windows of their own");

    Test_Check(Com_SurfaceMapTarget(&map, 0, &target) == COM_SURFACE_OK && target.kind == COM_SURFACE_SHARED &&
                   target.surface == 0 && near_to(target.rect.width, (1920.0f - 24.0f) / 2.0f) && near_to(target.rect.left, 12.0f),
               "seat 0 renders in the left half of the shared window");
    Test_Check(Com_SurfaceMapTarget(&map, 1, &target) == COM_SURFACE_OK && target.surface == 0 &&
                   near_to(target.rect.left, 12.0f + (1920.0f - 24.0f) / 2.0f),
               "seat 1 renders in the right half of the shared window");
    Test_Check(Com_SurfaceMapTarget(&map, 2, &target) == COM_SURFACE_OK && target.kind == COM_SURFACE_DEDICATED &&
                   target.surface == window_a && near_to(target.rect.left, 0) && near_to(target.rect.top, 0) &&
                   near_to(target.rect.width, 800) && near_to(target.rect.height, 600) && near_to(target.projection_aspect, 4.0f / 3.0f),
               "seat 2 renders in the whole of its own window");
    Test_Check(Com_SurfaceMapTarget(&map, 3, &target) == COM_SURFACE_OK && target.surface == window_b &&
                   near_to(target.rect.aspect, 640.0f / 480.0f) && near_to(target.projection_aspect, 16.0f / 9.0f),
               "seat 3 renders in the whole of its own second window");
    Test_Check(Com_SurfaceMapSeats(&map, 0, seats) == 2 && seats[0] == 0 && seats[1] == 1, "the shared window routes seats 0 and 1");
    Test_Check(Com_SurfaceMapSeats(&map, window_a, seats) == 1 && seats[0] == 2, "the first window routes seat 2");
    Test_Check(Com_SurfaceMapSeats(&map, window_b, seats) == 1 && seats[0] == 3, "the second window routes seat 3");
    Test_Check(map.surfaces[window_a].window == 41 && map.surfaces[window_b].window == 42, "each surface keeps its OS window");

    /* Refusals. */
    Test_Check(Com_SurfaceMapDedicate(&map, 2, window_b, 1.0f) == COM_SURFACE_ERR_BOUND, "a seat with a target cannot take another");
    Test_Check(Com_SurfaceMapSplit(&map, window_a, 0, &spec, 1.0f) == COM_SURFACE_ERR_KIND, "a dedicated surface cannot be split");
    Test_Check(Com_SurfaceMapDedicate(&map, 0, 0, 1.0f) == COM_SURFACE_ERR_KIND, "a shared surface cannot be dedicated");
    Test_Check(Com_SurfaceMapSplit(&map, 0, 1, &spec, 1.0f) == COM_SURFACE_ERR_BOUND, "a seat already split is refused");
    Test_Check(Com_SurfaceMapSplit(&map, 0, 3, &spec, 1.0f) == COM_SURFACE_ERR_RANGE, "a split past the last seat is refused");
    Test_Check(Com_SurfaceMapSplit(&map, 9, 0, &spec, 1.0f) == COM_SURFACE_ERR_RANGE, "a missing surface is refused");
    Test_Check(Com_SurfaceMapTarget(&map, 4, &target) == COM_SURFACE_ERR_RANGE, "a missing seat has no target");

    /* A split of the shared window can be redone after a reset without touching the dedicated seats. */
    Test_Check(Com_SurfaceMapReset(&map, 0) == COM_SURFACE_OK && Com_SurfaceMapTarget(&map, 0, &target) == COM_SURFACE_ERR_UNBOUND &&
                   Com_SurfaceMapTarget(&map, 2, &target) == COM_SURFACE_OK,
               "a reset clears only the surface it names");
    spec.count = 2;
    Test_Check(Com_SurfaceMapSplit(&map, 0, 0, &spec, 4.0f / 3.0f) == COM_SURFACE_OK, "the shared window splits again");

    /* A second dedicated surface cannot hold two seats. */
    Com_SurfaceMap solo;
    Test_Check(Com_SurfaceMapInit(&solo, 2) == COM_SURFACE_OK &&
                   Com_SurfaceMapAdd(&solo, COM_SURFACE_DEDICATED, 100, 100, 5, &window_a) == COM_SURFACE_OK &&
                   Com_SurfaceMapDedicate(&solo, 0, window_a, 1.0f) == COM_SURFACE_OK &&
                   Com_SurfaceMapDedicate(&solo, 1, window_a, 1.0f) == COM_SURFACE_ERR_BOUND,
               "a dedicated surface belongs to one seat");
}

/* Every seat count and shape routes each seat to one shared target, and the targets match the plain division. */
static void test_surface_matrix(void) {
    for (size_t s = 0; s < sizeof shapes / sizeof *shapes; s++) {
        for (size_t c = 0; c < sizeof counts / sizeof *counts; c++) {
            const Shape *shape = &shapes[s];
            const int count = counts[c];
            Com_SurfaceMap map;
            Com_ViewportSpec spec = spec_of(shape, count);
            Com_ViewRect rects[COM_VIEWPORT_MAX_CELLS];
            int surface;
            check_message(Com_SurfaceMapInit(&map, count) == COM_SURFACE_OK &&
                              Com_SurfaceMapAdd(&map, COM_SURFACE_SHARED, shape->width, shape->height, 0, &surface) == COM_SURFACE_OK &&
                              Com_SurfaceMapSplit(&map, surface, 0, &spec, 4.0f / 3.0f) == COM_SURFACE_OK &&
                              Com_ViewportDivide(&spec, rects) == COM_VIEWPORT_OK,
                          "the surface map is built", shape, count);
            for (int seat = 0; seat < count; seat++) {
                Com_SurfaceTarget target;
                check_message(Com_SurfaceMapTarget(&map, seat, &target) == COM_SURFACE_OK && target.surface == surface &&
                                  near_to(target.rect.left, rects[seat].left) && near_to(target.rect.top, rects[seat].top) &&
                                  near_to(target.rect.width, rects[seat].width) && near_to(target.rect.height, rects[seat].height),
                              "a seat's target is its view of the division", shape, count);
            }
        }
    }
}

int main(void) {
    test_division();
    test_known_grids();
    test_refusals();
    test_non_finite();
    test_seats();
    test_surfaces();
    test_surface_matrix();
    puts("seat surface tests passed");
    return 0;
}
