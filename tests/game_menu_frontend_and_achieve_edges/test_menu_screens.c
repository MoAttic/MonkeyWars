/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Cheat ids, track times and keys, letterbox bands and cameras at odd screen sizes and tick rates,
 * and the default names, each with values at and past their limits. */
#include "COMMON/ENTRYRECAT8V4.H"
#include "COMMON/GAMEPLAY_CAMERA.H"
#include "COMMON/PROFILE_FIELDS.H"
#include "COMMON/SHARED_GAMESLOT.H"
#include "COMMON/SHARED_OPTIONSSCREEN.H"
#include "MENU/TRACK_DRAWLETTERBOXBANDS.H"
#include "MENU/TRACK_EVALUATETRACKCOLOR.H"
#include "MENU/TRACK_EVALUATETRACKOPACITY.H"
#include "PORT/CHEATS.H"
#include "motech/engine.h"
#include "motech/status.h"
#include "sys/sys_cvars.h"
#include "test_check.h"

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

extern s32 g_hudReferenceViewportWidth;
extern s32 g_hudReferenceViewportHeight;
extern void Track_DrawLetterboxBorder(s32 inset);
extern void Pools_InitializeGameplayCamera(GameplayCamera *camera);
extern void Items_SetDefaultPlayerName(u8 *record);

static const s32 k_sizes[][2] = {{1, 1}, {1337, 777}, {419, 1999}, {20000, 10984}};
enum { SIZES = sizeof k_sizes / sizeof k_sizes[0] };

static struct {
    float x0, y0, x1, y1;
} s_fills[16];
static int s_fill_count;

/** Records the rectangles the letterbox fills. */
void Hud_Fill(float x0, float y0, float x1, float y1, uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    (void)r, (void)g, (void)b, (void)a;
    Test_Check(s_fill_count < 16, "a letterbox is a handful of rectangles");
    s_fills[s_fill_count].x0 = x0;
    s_fills[s_fill_count].y0 = y0;
    s_fills[s_fill_count].x1 = x1;
    s_fills[s_fill_count].y1 = y1;
    s_fill_count++;
}

/* One key of each track: a time and a value, or a time and a position. */
static _Alignas(16) u8 s_section[256];

/** Stands in for the sections of a cinema pack. */
void *GetPackSection(void *table, s32 index) {
    (void)table;
    (void)index;
    return s_section;
}

static void set_screen(int size) {
    g_hudReferenceViewportWidth = k_sizes[size][0];
    g_hudReferenceViewportHeight = k_sizes[size][1];
}

static bool fills_stay_inside(void) {
    for (int i = 0; i < s_fill_count; i++) {
        if (!(s_fills[i].x0 >= 0 && s_fills[i].y0 >= 0 &&
              s_fills[i].x1 <= (float)g_hudReferenceViewportWidth &&
              s_fills[i].y1 <= (float)g_hudReferenceViewportHeight &&
              s_fills[i].x0 <= s_fills[i].x1 && s_fills[i].y0 <= s_fills[i].y1)) {
            return false;
        }
    }
    return true;
}

static int s_enable_all;

/** Stand ins for the option store: the one option the cheats read is ENABLE ALL CHEATS. */
MoTechCvarRegistry *motech_engine_cvars(MoTechEngine *engine) {
    (void)engine;
    return NULL;
}

int Sys_CvarInt(const MoTechCvarRegistry *registry, const char *name, int *value) {
    (void)registry;
    Test_Check(strcmp(name, "g_enableAllCheats") == 0, "the cheats read one option");
    *value = s_enable_all;
    return MOTECH_OK;
}

static void check_cheats(void) {
    static const int bad[] = {INT_MIN, -1, CHEAT_COUNT, INT_MAX};

    memset(&g_gameSettings, 0, sizeof g_gameSettings);
    memset(ProfileStorage(), 0xFF, (size_t)4 * 400);
    for (int i = 0; i < 4; i++) {
        ProfilePlayerBytes()[(size_t)i * 400] = -1;
    }
    Cheat_Reset();
    Test_Check(Cheat_Total() == 0, "seats with no player have earned nothing");
    Test_Check(!Cheat_Enter(0) && !Cheat_Enter(UINT_MAX) && !Cheat_Enter(0x432u) &&
                   !Cheat_Enter(0x10433u),
               "only the exact code opens the cheats");
    for (int i = 0; i < CHEAT_COUNT; i++) {
        Cheat_Set(i, 1);
        Test_Check(Cheat_Locked(i) && !Cheat_IsOn(i), "a locked cheat stays off");
    }
    Cheat_UnlockAll();
    const u32 before = g_gameSettings.flags;
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        Cheat_Set(bad[i], 1);
        Test_Check(!Cheat_IsOn(bad[i]) && Cheat_Locked(bad[i]) && Cheat_Need(bad[i]) == 40,
                   "there is no such cheat");
    }
    Test_Check(g_gameSettings.flags == before, "and setting it changes no setting");
    for (int i = 0; i < CHEAT_COUNT; i++) {
        Cheat_Set(i, INT_MIN);
        Test_Check(Cheat_IsOn(i), "any value but zero turns a cheat on");
        Cheat_Set(i, 0);
        Test_Check(!Cheat_IsOn(i), "zero turns it off");
    }
    Cheat_Reset();
    Test_Check(Cheat_Total() == 0, "the code is forgotten");
    s_enable_all = INT_MIN;
    Test_Check(Cheat_Total() == 40 && !Cheat_Locked(CHEAT_COUNT - 1),
               "the option opens every cheat");
    Test_Check(Cheat_Locked(CHEAT_COUNT), "but none that does not exist");
    s_enable_all = 0;
}

/**
 * Lays two keys of five floats at times 1 and 2: the opacity track keeps its value in the fourth
 * float, the position track its place in the first three, and both their time in the fifth.
 */
static void set_track(s32 count) {
    s32 *track = (s32 *)s_section;
    f32 *keys = (f32 *)(track + 2);

    memset(s_section, 0, sizeof s_section);
    track[1] = count;
    keys[4] = 1.0f;
    keys[5] = 2.0f;
    keys[6] = 4.0f;
    keys[7] = 6.0f;
    keys[8] = 1.0f;
    keys[9] = 2.0f;
}

static void check_track_values(void) {
    static struct Shared_MenuContext cinema;
    g_cinemaSequenceState = &cinema;

    static const s32 empty[] = {INT_MIN, -1, 0};
    for (size_t i = 0; i < sizeof empty / sizeof empty[0]; i++) {
        set_track(empty[i]);
        Test_Check(Track_EvaluateTrackOpacity(1.5f) >= 0.0f, "an empty track has an opacity");
        const CVector3 color = Track_EvaluateTrackColor(1.5f);
        Test_Check(color.x == 0.0f && color.y == 0.0f && color.z == 0.0f,
                   "an empty track has no colour");
    }

    set_track(2);
    const f32 first = Track_EvaluateTrackOpacity(1.0f);
    const f32 last = Track_EvaluateTrackOpacity(2.0f);
    Test_Check(Track_EvaluateTrackOpacity(NAN) == first &&
                   Track_EvaluateTrackOpacity(-INFINITY) == first,
               "a time before the track, or no number, holds the first key");
    Test_Check(Track_EvaluateTrackOpacity(INFINITY) == last &&
                   Track_EvaluateTrackOpacity(1e30f) == last,
               "a time past the track holds the last key");

    const CVector3 start = Track_EvaluateTrackColor(NAN);
    const CVector3 end = Track_EvaluateTrackColor(INFINITY);
    const CVector3 middle = Track_EvaluateTrackColor(1.5f);
    Test_Check(start.x == 0.0f && start.y == 0.0f && start.z == 0.0f,
               "no number holds the first place");
    Test_Check(end.x == 2.0f && end.y == 4.0f && end.z == 6.0f,
               "a time past the track holds the last place");
    Test_Check(middle.x == 1.0f && middle.y == 2.0f && middle.z == 3.0f,
               "a time between the keys blends them");
    Test_Check(last > first, "the opacity track rises");

    static const int rates[] = {1, 37, 984};
    for (size_t i = 0; i < sizeof rates / sizeof rates[0]; i++) {
        f32 previous = first;
        for (int tick = 0; tick <= 3 * rates[i]; tick++) {
            const f32 opacity = Track_EvaluateTrackOpacity((f32)tick / (f32)rates[i]);
            Test_Check(opacity >= previous && opacity <= last,
                       "a rising track rises at every tick rate");
            previous = opacity;
        }
        Test_Check(previous == last, "and arrives");
    }
}

static void check_letterbox(void) {
    static const s32 insets[] = {-1000000, -1, INT_MAX};
    static struct Shared_MenuContext cinema;
    g_cinemaSequenceState = &cinema;

    for (int size = 0; size < SIZES; size++) {
        set_screen(size);
        for (size_t i = 0; i < sizeof insets / sizeof insets[0]; i++) {
            s_fill_count = 0;
            Track_DrawLetterboxBorder(insets[i]);
            Test_Check(s_fill_count == 0, "an inset off the screen draws no border");
        }
        s_fill_count = 0;
        Track_DrawLetterboxBorder(0);
        Test_Check(s_fill_count == 4 && fills_stay_inside(), "the border stays on the screen");

        static const f32 ratios[] = {0.0f,  -0.0f, 1e-30f,   1.0f,      4.0f,
                                     1e30f, -1.0f, INFINITY, -INFINITY, NAN};
        static const f32 times[] = {0.0f, 1.0f, 2.0f, 1e30f, -1e30f, INFINITY, -INFINITY, NAN};
        for (size_t r = 0; r < sizeof ratios / sizeof ratios[0]; r++) {
            for (size_t t = 0; t < sizeof times / sizeof times[0]; t++) {
                cinema.spec.aspectRatio = ratios[r];
                cinema.start = 0.5f;
                cinema.end = 1.5f;
                cinema.time = times[t];
                s_fill_count = 0;
                Track_DrawLetterboxBands();
                Test_Check(fills_stay_inside(), "no aspect ratio or time draws off the screen");
            }
        }
    }
    g_hudReferenceViewportWidth = 0;
    s_fill_count = 0;
    Track_DrawLetterboxBorder(0);
    Test_Check(s_fill_count == 0, "a screen with no width has no border");
}

static void check_cameras(void) {
    static GameplayCamera camera;

    for (int size = 0; size < SIZES; size++) {
        set_screen(size);
        memset(&camera, 0xA5, sizeof camera);
        Pools_InitializeGameplayCamera(&camera);
        const s32 width = k_sizes[size][0];
        const s16 extent = (s16)(width > 16383 ? INT16_MAX : width * 2);
        Test_Check(camera.viewWidth == (f32)width && camera.viewHeight == (f32)k_sizes[size][1],
                   "a camera takes the size of the screen");
        Test_Check(camera.viewports[0].vscale[0] == extent &&
                       camera.viewports[1].vtrans[1] == extent,
                   "a wide screen saturates the viewport words");
    }
}

static void check_default_names(void) {
    u8 record[160];
    u8 untouched[160];

    for (int kind = INT8_MIN; kind <= INT8_MAX; kind++) {
        if (kind == 2 || kind == 3) {
            continue;
        }
        memset(record, 0x5A, sizeof record);
        record[127] = (u8)kind;
        memcpy(untouched, record, sizeof record);
        Items_SetDefaultPlayerName(record);
        if (kind >= 4 && kind <= 7) {
            Test_Check(memcmp(record, untouched, sizeof record) == 0,
                       "kinds four to seven keep their name");
        } else {
            Test_Check(memcmp(record + 132, kind == 1 ? "player 2" : "player 1", 8) == 0,
                       "a default name is copied");
            Test_Check(memcmp(record, untouched, 132) == 0 &&
                           record[140] == 0 && memcmp(record + 141, untouched + 141, 19) == 0,
                       "and only its eight letters and their end change");
        }
    }
}

int main(void) {
    check_cheats();
    check_track_values();
    check_letterbox();
    check_cameras();
    check_default_names();
    puts("game_edges_menu_screens: ok");
    return 0;
}
