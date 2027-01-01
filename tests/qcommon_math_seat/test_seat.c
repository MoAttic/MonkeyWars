/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Edge cases of the seats of the gamepad layer and of the split screen layout of one to eight
 * players: seat numbers outside the table, seat independence, trigger sampling at two rates, short
 * last rows, odd windows and degenerate sizes. */
#include "in_seat.h"
#include "in_tune.h"
#include "qcommon/com_split.h"
#include "test_check.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>

enum { PLAYERS = IN_PLAYERS };

static bool near_to(float a, float b) {
    return fabsf(a - b) <= 0.01f;
}

static void test_seat_numbers(void) {
    static const int outside[] = {INT_MIN, -1, PLAYERS, INT_MAX};
    for (int seat = 0; seat < PLAYERS; ++seat)
        Test_Check(IN_SeatFamily(seat) == MOTECH_PROMPT_KEYBOARD &&
                       IN_SeatPadFamily(seat) == MOTECH_PROMPT_KEYBOARD &&
                       IN_SeatLayout(seat) == MOTECH_SEAT_SOUTH_CONFIRM,
                   "a seat that never had a pad is the keyboard with the south layout");
    for (size_t i = 0; i < sizeof outside / sizeof outside[0]; ++i) {
        const int seat = outside[i];
        uint16_t motor = 77;
        MoTechSeatTuning tuning;
        IN_SeatUnbind(seat);
        IN_SeatInputKeyboard(seat);
        IN_SeatInputPad(seat);
        Test_Check(IN_SeatBind(seat, nullptr) == MOTECH_ERR_INVALID &&
                       IN_SeatFamilySet(seat, MOTECH_PROMPT_XBOX) == MOTECH_ERR_INVALID &&
                       IN_SeatTuningRead(seat, &tuning) == MOTECH_ERR_INVALID &&
                       IN_SeatMotor(seat, 1.0f, &motor) == MOTECH_ERR_INVALID && motor == 77 &&
                       !IN_SeatTriggerDown(seat, 1.0f, true),
                   "a seat outside the table is refused");
        Test_Check(IN_SeatFamily(seat) == MOTECH_PROMPT_FAMILY_COUNT &&
                       IN_SeatPadFamily(seat) == MOTECH_PROMPT_FAMILY_COUNT &&
                       IN_SeatLayout(seat) == MOTECH_SEAT_SOUTH_CONFIRM,
                   "a seat outside the table reads as none");
    }
    Test_Check(IN_SeatBind(0, nullptr) == MOTECH_ERR_INVALID, "a seat needs a pad to bind");
}

static void test_seat_assignment(void) {
    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    Test_Check(registry && IN_TuneRegister(registry) == MOTECH_OK, "the tuning rows register");
    for (int chosen = 0; chosen < PLAYERS; ++chosen) {
        Test_Check(IN_SeatFamilySet(chosen, MOTECH_PROMPT_XBOX) == MOTECH_OK &&
                       motech_cvar_set(registry, IN_TuneName(chosen, IN_TUNE_CONFIRM_BUTTON), "2") == MOTECH_OK,
                   "each seat takes a family and a layout");
        for (int seat = 0; seat < PLAYERS; ++seat) {
            const bool mine = seat == chosen;
            Test_Check(IN_SeatFamily(seat) ==
                               (mine ? MOTECH_PROMPT_XBOX : MOTECH_PROMPT_KEYBOARD) &&
                           IN_SeatLayout(seat) ==
                               (mine ? MOTECH_SEAT_EAST_CONFIRM : MOTECH_SEAT_SOUTH_CONFIRM),
                       "no seat moves another");
        }
        IN_SeatInputKeyboard(chosen);
        Test_Check(IN_SeatFamily(chosen) == MOTECH_PROMPT_KEYBOARD &&
                       IN_SeatPadFamily(chosen) == MOTECH_PROMPT_XBOX &&
                       IN_SeatLayout(chosen) == MOTECH_SEAT_EAST_CONFIRM,
                   "keyboard input keeps the pad and the layout of the seat");
        IN_SeatInputPad(chosen);
        Test_Check(IN_SeatFamily(chosen) == MOTECH_PROMPT_XBOX,
                   "pad input brings the pad family back");
        Test_Check(IN_SeatFamilySet(chosen, MOTECH_PROMPT_FAMILY_COUNT) == MOTECH_ERR_INVALID &&
                       IN_SeatFamily(chosen) == MOTECH_PROMPT_XBOX,
                   "a family outside the list changes nothing");
        IN_SeatUnbind(chosen);
        IN_SeatUnbind(chosen);
        IN_SeatInputPad(chosen);
        Test_Check(IN_SeatFamily(chosen) == MOTECH_PROMPT_KEYBOARD &&
                       IN_SeatLayout(chosen) == MOTECH_SEAT_EAST_CONFIRM,
                   "an unbound seat stays the keyboard and keeps its chosen layout");
        Test_Check(motech_cvar_set(registry, IN_TuneName(chosen, IN_TUNE_CONFIRM_BUTTON), "0") == MOTECH_OK &&
                       IN_SeatLayout(chosen) == MOTECH_SEAT_SOUTH_CONFIRM,
                   "a seat with no choice and no pad has the south layout");
    }
    for (int index = 0; index < 4; ++index)
        Test_Check(IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM,
                                    IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, index)) == index,
                   "the east layout swaps faces in pairs");
    Test_Check(IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, INT_MIN) == INT_MIN &&
                   IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, INT_MAX) == INT_MAX &&
                   IN_SeatMenuIndex(MOTECH_SEAT_EAST_CONFIRM, 4) == 4,
               "a key that is no face button keeps its number");
    motech_cvar_registry_destroy(registry);
}

/* One second of a trigger pulled to the end and let go, sampled at a rate. Returns the travel at
 * the press. */
static float pull_trigger(int seat, int hertz) {
    bool down = false;
    int presses = 0;
    int releases = 0;
    float pressed_at = 0.0f;
    float released_at = 0.0f;
    for (int sample = 0; sample <= hertz; ++sample) {
        const float time = (float)sample / (float)hertz;
        const float travel = time <= 0.5f ? 2.0f * time : 2.0f * (1.0f - time);
        const bool next = IN_SeatTriggerDown(seat, travel, down);
        if (next && !down) {
            ++presses;
            pressed_at = travel;
        }
        if (!next && down) {
            ++releases;
            released_at = travel;
        }
        down = next;
    }
    Test_Check(presses == 1 && releases == 1 && !down,
               "one pull is one press and one release at any rate");
    Test_Check(released_at <= pressed_at, "the release is never above the press");
    return pressed_at;
}

static void test_tuned_seats(void) {
    MoTechSeatTuning tuning = {.vibration_strength = -5};
    Test_Check(IN_SeatTuningRead(0, &tuning) == MOTECH_ERR_INVALID &&
                   tuning.vibration_strength == -5,
               "before the cvars exist no tuning is read");
    Test_Check(!IN_SeatTriggerDown(0, 1.0f, true), "a seat with no tuning reads its trigger as up");

    MoTechCvarRegistry *registry = motech_cvar_registry_create();
    Test_Check(registry && IN_TuneRegister(registry) == MOTECH_OK, "the tuning rows register");
    Test_Check(motech_cvar_set(registry, "in_pad2VibrationStrength", "50") == MOTECH_OK &&
                   motech_cvar_set(registry, "in_pad3Vibration", "0") == MOTECH_OK &&
                   motech_cvar_set(registry, "in_pad4VibrationStrength", "0") == MOTECH_OK,
               "three seats get their own rumble");
    static const int full[PLAYERS] = {65535, 32767, 0, 0, 65535, 65535, 65535, 65535};
    for (int seat = 0; seat < PLAYERS; ++seat) {
        uint16_t motor = 77;
        Test_Check(IN_SeatMotor(seat, 1.0f, &motor) == MOTECH_OK && motor >= full[seat] &&
                       motor <= full[seat] + 1,
                   "each seat rumbles by its own rows");
        Test_Check(IN_SeatMotor(seat, 0.0f, &motor) == MOTECH_OK && motor == 0,
                   "no request, no rumble");
        Test_Check(IN_SeatMotor(seat, FLT_TRUE_MIN, &motor) == MOTECH_OK && motor == 0,
                   "a subnormal request is no rumble");

        const float slow = pull_trigger(seat, 37);
        const float fast = pull_trigger(seat, 984);
        Test_Check(fast <= slow && slow - fast <= 2.0f / 37.0f,
                   "both rates press within one slow sample");

        /* The same rumble ramp at both rates ends on the same level and never falls on the way. */
        static const int rates[] = {37, 984};
        for (size_t r = 0; r < sizeof rates / sizeof rates[0]; ++r) {
            uint16_t previous = 0;
            for (int sample = 0; sample <= rates[r]; ++sample) {
                Test_Check(IN_SeatMotor(seat, (float)sample / (float)rates[r], &motor) ==
                                   MOTECH_OK &&
                               motor >= previous,
                           "a rising request never lowers the motor");
                previous = motor;
            }
            Test_Check(previous >= full[seat] && previous <= full[seat] + 1,
                       "the ramp ends at the full level");
        }
    }
    motech_cvar_registry_destroy(registry);
}

/* A window and the grid each player count takes on it: columns by layout 0 for two players, then
 * three and four. */
typedef struct {
    float width, height;
    int two_columns;
    int three_columns, three_rows;
    int four_columns, four_rows;
} Window;

static Com_SurfaceDivision window_spec(Window window, int players) {
    return (Com_SurfaceDivision){.width = window.width,
                                 .height = window.height,
                                 .ideal_cell_aspect = 4.0f / 3.0f,
                                 .count = players};
}

static void check_cells(Window window, const Com_ViewRect *rects, int players) {
    for (int view = 0; view < players; ++view) {
        const Com_ViewRect *rect = &rects[view];
        Test_Check(rect->width > 0.0f && rect->height > 0.0f && rect->left >= 0.0f &&
                       rect->top >= 0.0f && rect->left + rect->width <= window.width + 0.01f &&
                       rect->top + rect->height <= window.height + 0.01f,
                   "every view has an area inside the window");
        Test_Check(near_to(rect->width, rects[0].width) && near_to(rect->height, rects[0].height) &&
                       near_to(rect->aspect, rect->width / rect->height),
                   "every view has the same cell");
        for (int other = 0; other < view; ++other) {
            const Com_ViewRect *earlier = &rects[other];
            Test_Check(rect->left >= earlier->left + earlier->width - 0.01f ||
                           earlier->left >= rect->left + rect->width - 0.01f ||
                           rect->top >= earlier->top + earlier->height - 0.01f ||
                           earlier->top >= rect->top + rect->height - 0.01f,
                       "no two views overlap");
        }
    }
}

static const Window windows[] = {
    {480.0f, 360.0f, 2, 2, 2, 2, 2},
    {1337.0f, 777.0f, 2, 2, 2, 3, 2},
    {419.0f, 1999.0f, 2, 1, 3, 1, 4},
    {20000.0f, 10984.0f, 2, 2, 2, 3, 2},
};

/** The columns whose cells come nearest to 4:3 when more than four play. More columns win a tie where asked for. */
static int nearest_columns(Window window, int players, bool more) {
    int best = 1;
    double best_off = INFINITY;
    for (int columns = 1; columns <= players; ++columns) {
        const int rows = (players + columns - 1) / columns;
        const double cell = (double)window.width / columns / ((double)window.height / rows);
        const double off = fabs(log(cell * 3.0 / 4.0));
        if (off < best_off - 1e-6 || (more && off < best_off + 1e-6)) {
            best = columns;
            best_off = off;
        }
    }
    return best;
}

static void test_layouts(void) {
    for (size_t w = 0; w < sizeof windows / sizeof windows[0]; ++w) {
        const Window window = windows[w];
        for (int players = 1; players <= PLAYERS; ++players) {
            for (int layout = 0; layout < COM_SPLIT_LAYOUT_COUNT; ++layout) {
                for (int placement = 0; placement < COM_SPLIT_PLACE_COUNT; ++placement) {
                    Com_SurfaceDivision spec = window_spec(window, players);
                    MoTechViewportGridLayout grid;
                    Com_ViewRect rects[PLAYERS];
                    Test_Check(Com_SplitApplyLayout(layout, players, &spec) == COM_SPLIT_OK &&
                                   Com_SplitApplyPlacement(placement, &spec) == COM_SPLIT_OK &&
                                   Com_SurfaceDivide(&spec, &grid, NULL) == COM_SURFACE_OK &&
                                   Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_OK,
                               "every window divides for one to eight players");
                    int columns = 1;
                    int rows = 1;
                    if (players == 2) {
                        columns = layout == COM_SPLIT_LAYOUT_COLUMNS ? window.two_columns : 1;
                        rows = layout == COM_SPLIT_LAYOUT_COLUMNS ? 1 : 2;
                    } else if (players == 3) {
                        columns = window.three_columns;
                        rows = window.three_rows;
                    } else if (players == 4) {
                        columns = window.four_columns;
                        rows = window.four_rows;
                    } else if (players > 4) {
                        columns = nearest_columns(window, players, layout == COM_SPLIT_LAYOUT_COLUMNS);
                        rows = (players + columns - 1) / columns;
                    }
                    Test_Check(grid.columns == (uint32_t)columns && grid.rows == (uint32_t)rows,
                               "the grid follows the window shape");
                    check_cells(window, rects, players);

                    /* The last view shows where the short row went: left, centre or right. */
                    const int in_last_row = players - (rows - 1) * columns;
                    const float cell = window.width / (float)columns;
                    const float free_width = (float)(columns - in_last_row) * cell;
                    const float shift = placement == COM_SPLIT_PLACE_LEFT     ? 0.0f
                                        : placement == COM_SPLIT_PLACE_CENTER ? free_width * 0.5f
                                                                              : free_width;
                    Test_Check(
                        near_to(rects[players - 1].left, (float)(in_last_row - 1) * cell + shift),
                        "the short last row stands where the placement says");
                    Test_Check(rects[0].left == 0.0f && rects[0].top == 0.0f,
                               "the first view holds the top left");
                }
            }
        }
    }
}

static void test_degenerate_windows(void) {
    static const float sizes[][2] = {
        {0.0f, 0.0f},   {0.0f, 777.0f}, {1337.0f, 0.0f}, {-1337.0f, 777.0f}, {1337.0f, -777.0f},
        {-1.0f, -1.0f}, {NAN, 777.0f},  {1337.0f, NAN},  {INFINITY, 777.0f}, {1337.0f, INFINITY}};
    for (size_t s = 0; s < sizeof sizes / sizeof sizes[0]; ++s) {
        for (int players = 2; players <= PLAYERS; ++players) {
            Com_SurfaceDivision spec =
                window_spec((Window){.width = sizes[s][0], .height = sizes[s][1]}, players);
            Com_ViewRect rects[PLAYERS];
            spec.last_row = MOTECH_VIEWPORT_ROW_CENTER;
            Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_ERR_VIEWPORT,
                       "a window with no area is refused");
            Test_Check(Com_SplitApplyPlacement(COM_SPLIT_PLACE_COUNT, &spec) ==
                               COM_SPLIT_ERR_LAYOUT &&
                           spec.last_row == MOTECH_VIEWPORT_ROW_CENTER,
                       "a refused placement leaves the division alone");
        }
    }
    /* A window thinner than the last unit of its height has no room for a view. */
    for (int players = 2; players <= PLAYERS; ++players) {
        const Com_SurfaceDivision sliver =
            window_spec((Window){.width = FLT_TRUE_MIN, .height = 1.0f}, players);
        Com_ViewRect rects[PLAYERS];
        Test_Check(Com_SurfaceDivide(&sliver, NULL, rects) == COM_SURFACE_ERR_VIEWPORT,
                   "the thinnest window is refused");
    }

    Test_Check(Com_SplitAspect(0.0f, 0.0f) == 0.0f && Com_SplitAspect(-1.0f, 1.0f) == 0.0f &&
                   Com_SplitAspect(1.0f, -1.0f) == 0.0f && Com_SplitAspect(NAN, 1.0f) == 0.0f &&
                   Com_SplitAspect(1.0f, NAN) == 0.0f,
               "a surface with no area has no aspect");

    Com_SurfaceDivision spec = window_spec(windows[0], 3);
    Test_Check(Com_SplitApplyPlacement(-1, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(COM_SPLIT_PLACE_COUNT, &spec) == COM_SPLIT_ERR_LAYOUT &&
                   Com_SplitApplyPlacement(0, nullptr) == COM_SPLIT_ERR_LAYOUT,
               "a placement that names none, or lacks an argument, is refused");
    static const int counts[] = {INT_MIN, -1, 0, COM_SEAT_MAX + 1};
    for (size_t i = 0; i < sizeof counts / sizeof counts[0]; ++i) {
        spec = window_spec(windows[0], counts[i]);
        Com_ViewRect rects[COM_SEAT_MAX];
        Test_Check(Com_SurfaceDivide(&spec, NULL, rects) == COM_SURFACE_ERR_VIEWPORT,
                   "a bad player count is refused");
    }

    Com_SurfaceEdges out;
    Test_Check(!Com_SplitClamp(0.0f, 0.0f, 0.0f, 10.0f, 480.0f, 360.0f, &out) &&
                   !Com_SplitClamp(0.0f, 0.0f, 10.0f, -10.0f, 480.0f, 360.0f, &out) &&
                   !Com_SplitClamp(0.0f, 0.0f, 10.0f, 10.0f, 0.0f, 0.0f, &out) &&
                   !Com_SplitClamp(NAN, 0.0f, 10.0f, 10.0f, 480.0f, 360.0f, &out) &&
                   !Com_SplitClamp(0.0f, 0.0f, 10.0f, NAN, 480.0f, 360.0f, &out) &&
                   !Com_SplitClamp(0.0f, 0.0f, 10.0f, 10.0f, 480.0f, 360.0f, nullptr),
               "a clamp with no area says so");
}

static void test_controller_ports(void) {
    for (int players = 1; players <= PLAYERS; ++players) {
        int devices[PLAYERS];
        for (int owner = 0; owner < PLAYERS; ++owner)
            devices[owner] = COM_SEAT_NO_DEVICE;
        for (int owner = 0; owner < players; ++owner)
            Test_Check(Com_SplitPortOf(devices, players, owner, PLAYERS) == owner,
                       "with no pads ports go in order");
        /* The last player holds the only pad, on port 0. The others fill in above it. */
        devices[players - 1] = 0;
        for (int owner = 0; owner < players; ++owner)
            Test_Check(Com_SplitPortOf(devices, players, owner, PLAYERS) ==
                           (owner == players - 1 ? 0 : owner + 1),
                       "a held port is never handed out again");
    }
    const int devices[] = {INT_MAX, PLAYERS, INT_MIN};
    Test_Check(Com_SplitPortOf(devices, 3, 2, PLAYERS) == 2,
               "a device outside the seats counts as none");
    Test_Check(Com_SplitPortOf(devices, 3, -1, PLAYERS) == 0 &&
                   Com_SplitPortOf(devices, -1, 0, PLAYERS) == 0 &&
                   Com_SplitPortOf(nullptr, 3, 0, PLAYERS) == 0 &&
                   Com_SplitPortOf(devices, 3, 2, 0) == 0 &&
                   Com_SplitPortOf(devices, 3, 2, COM_SEAT_MAX + 1) == 0,
               "a list or seat count outside the contract gives port 0");
}

int main(void) {
    test_seat_numbers();
    test_tuned_seats();
    test_seat_assignment();
    test_layouts();
    test_degenerate_windows();
    test_controller_ports();
    return 0;
}
