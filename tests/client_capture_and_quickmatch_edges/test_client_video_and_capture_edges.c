/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Odd window sizes and refresh rates, and hostile capture setups. The cvar table, console and
 * config are the real ones; the window, the presentation and the still writer are fakes, so nothing
 * is drawn or written. */
#include "../test_text.h"
#include "client/cl_capture.h"
#include "client/cl_framerate.h"
#include "client/cl_resolution.h"
#include "game/include/PORT/CAPTURE.H"
#include "test_check.h"
#include <float.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

#define COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef struct {
    CL_Resolution readback; /* a width other than 0 replaces the next answer */
    int effective;          /* what the next unlock request reads back, when weird is set */
    bool weird;
    unsigned applies;
} Display;

static bool apply_window(void *context, const CL_Resolution *requested, CL_Resolution *effective,
                         char *error, size_t capacity) {
    Display *display = context;
    (void)error;
    (void)capacity;
    ++display->applies;
    *effective = display->readback.width ? display->readback : *requested;
    display->readback = (CL_Resolution){0};
    return true;
}

static int write_config(void *context, const char *path, const char *text, size_t size) {
    (void)context;
    (void)path;
    (void)text;
    (void)size;
    return 0;
}

static const char *cvar(MoTechEngine *engine, const char *name) {
    const MoTechCvar *var = motech_cvar_find(motech_engine_cvars(engine), name);
    Test_Check(var != nullptr, "the cvar exists");
    return var->string;
}

static void window_sizes(void) {
    Display display = {0};
    CL_ResolutionSettings settings;
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    motech_config_set_writer(motech_engine_config(engine), write_config, nullptr);
    Test_Check(CL_ResolutionInit(&settings, engine, apply_window, &display), "init");
    const CL_Resolution start = {640, 480, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};
    Test_Check(!CL_ResolutionApply(&settings, &start) && display.applies == 0,
               "no apply before confirmation");
    Test_Check(CL_ResolutionConfirm(&settings, &start), "confirm");

    static const int sizes[][2] = {{1, 1},       {1337, 777},  {419, 1999},
                                   {1, INT_MAX}, {INT_MAX, 1}, {INT_MAX, INT_MAX}};
    for (size_t i = 0; i < COUNT(sizes); ++i) {
        const CL_Resolution odd = {sizes[i][0], sizes[i][1], CL_WIN_WINDOWED, 1, CL_ASPECT_21_9};
        char width[16], height[16];
        Test_Text(width, sizeof width, "%d", odd.width);
        Test_Text(height, sizeof height, "%d", odd.height);
        Test_Check(CL_ResolutionApply(&settings, &odd), "an odd size applies");
        Test_Check(strcmp(cvar(engine, "r_windowWidth"), width) == 0 &&
                       strcmp(cvar(engine, "r_windowHeight"), height) == 0,
                   "and is archived exactly");
    }

    const CL_Resolution kept = settings.working;
    static const CL_Resolution bad[] = {
        {0, 0, 0, 100, 0},
        {0, 480, 0, 100, 0},
        {640, 0, 0, 100, 0},
        {-1, -1, 0, 100, 0},
        {INT_MIN, 480, 0, 100, 0},
        {640, 480, -1, 100, 0},
        {640, 480, 3, 100, 0},
        {640, 480, 0, 0, 0},
        {640, 480, 0, INT_MAX, 0},
        {640, 480, 0, 100, -1},
        {640, 480, 0, 100, CL_ASPECT_MAX + 1},
    };
    const unsigned applies = display.applies;
    for (size_t i = 0; i < COUNT(bad); ++i)
        Test_Check(!CL_ResolutionApply(&settings, &bad[i]) && settings.error[0] != '\0',
                   "out of range is refused");
    Test_Check(display.applies == applies && settings.working_valid &&
                   settings.working.width == kept.width,
               "without touching the window");

    static const char *const text[] = {
        "",      "0x0",  "-1",  "+1",   " 1",         "1 ",         "1.5",
        "1e3",   "nan",  "inf", "0x10", "2147483648", "4294967297", "99999999999999999999",
        "640\n", "\t640"};
    for (size_t i = 0; i < COUNT(text); ++i) {
        Test_Check(!CL_ResolutionValidate("r_windowWidth", text[i]), "not a width");
        Test_Check(motech_cvar_set(motech_engine_cvars(engine), "r_windowWidth", text[i]) !=
                       MOTECH_OK,
                   "the cvar refuses it too");
    }
    Test_Check(!CL_ResolutionValidate("r_windowWidth", nullptr) &&
                   !CL_ResolutionValidate(nullptr, "1") &&
                   CL_ResolutionValidate("r_somethingElse", "garbage"),
               "missing and unrelated input");

    Test_Check(motech_cvar_set_force(motech_engine_cvars(engine), "r_windowHeight",
                                     "-2147483648") != MOTECH_OK &&
                   strcmp(cvar(engine, "r_windowHeight"), "2147483647") == 0,
               "even a forced write is validated");
    CL_Resolution read;
    Test_Check(CL_ResolutionRead(&settings, &read) && read.width == INT_MAX &&
                   read.height == INT_MAX,
               "the archive reads back");

    display.readback = (CL_Resolution){-5, 480, CL_WIN_WINDOWED, 100, CL_ASPECT_AUTO};
    Test_Check(!CL_ResolutionApply(&settings, &start) && settings.working_valid &&
                   settings.working.width == kept.width,
               "a negative readback restores the display");
    motech_engine_destroy(engine);
}

static void refresh_rates(void) {
    MoTechCvarRegistry *vars = motech_cvar_registry_create();
    Test_Check(vars != nullptr && CL_FramerateInitDisplay(vars), "display cvars");
    Test_Check(motech_cvar_register(vars, CL_FPS_UNLOCK, "1", 0) != nullptr, "unlock cvar");

    static const struct {
        const char *text;
        int policy;
        uint32_t hz;
    } good[] = {{"0", CL_CAP_MAX, 0},       {"max", CL_CAP_MAX, 0},
                {"auto", CL_CAP_AUTO, 0},   {"2", CL_CAP_FIXED, 2},
                {"37", CL_CAP_FIXED, 37},   {"984", CL_CAP_FIXED, 984},
                {"0060", CL_CAP_FIXED, 60}, {"100000", CL_CAP_FIXED, 100000}};
    CL_Presentation presentation = {0};
    for (size_t i = 0; i < COUNT(good); ++i) {
        Test_Check(motech_cvar_set(vars, CL_FPS_CAP, good[i].text) == MOTECH_OK, "a rate");
        Test_Check(CL_FramerateReadDisplay(vars, &presentation) &&
                       presentation.cap_policy == good[i].policy &&
                       presentation.cap_hz == good[i].hz,
                   "reads as written");
    }
    static const char *const bad[] = {
        "",     "-1",  "1",    "00",    "100001", "1000000", "4294967298", "18446744073709551618",
        "nan",  "inf", "-inf", "59.94", "1e3",    "0x3c",    " 60",        "60 ",
        "60hz", "MAX", "Auto"};
    for (size_t i = 0; i < COUNT(bad); ++i)
        Test_Check(motech_cvar_set(vars, CL_FPS_CAP, bad[i]) != MOTECH_OK, "not a rate");
    Test_Check(motech_cvar_set_force(vars, CL_FPS_CAP, "1000000") != MOTECH_OK &&
                   CL_FramerateReadDisplay(vars, &presentation) &&
                   presentation.cap_hz == CL_CAP_HZ_MAX,
               "a forced rate past the limit leaves the last one");
    motech_cvar_registry_destroy(vars);

    char value[CL_FRAMERATE_VALUE];
    static const uint32_t outside[] = {0, 1, 100001, 1000000, UINT32_MAX};
    for (size_t i = 0; i < COUNT(outside); ++i) {
        const CL_Presentation p = {.cap_policy = CL_CAP_FIXED, .cap_hz = outside[i]};
        Test_Text(value, sizeof value, "stale");
        Test_Check(!CL_FramerateFormatCap(&p, value, sizeof value) && value[0] == '\0',
                   "no text past the limits");
    }
    const CL_Presentation top = {.cap_policy = CL_CAP_FIXED, .cap_hz = CL_CAP_HZ_MAX};
    Test_Check(!CL_FramerateFormatCap(&top, value, 6) && value[0] == '\0',
               "six digits need seven bytes");
    Test_Check(CL_FramerateFormatCap(&top, value, 7) && strcmp(value, "100000") == 0,
               "and fit in seven");
    const CL_Presentation unknown = {.cap_policy = INT_MIN};
    Test_Check(!CL_FramerateFormatCap(&unknown, value, sizeof value) &&
                   !CL_FramerateFormatCap(&top, value, 0) &&
                   !CL_FramerateFormatCap(&top, nullptr, 8),
               "hostile arguments");
}

static bool apply_unlock(void *context, int requested, int *effective, char *error,
                         size_t capacity) {
    Display *display = context;
    (void)error;
    (void)capacity;
    ++display->applies;
    *effective = display->weird ? display->effective : requested;
    display->weird = false;
    return true;
}

static bool save_unlock(void *context, MoTechConfig *config, char *error, size_t capacity) {
    (void)context;
    (void)config;
    (void)error;
    (void)capacity;
    return true;
}

static void unlock_requests(void) {
    Display display = {0};
    CL_FramerateSettings settings;
    MoTechEngine *engine = motech_engine_create(nullptr);
    Test_Check(engine != nullptr, "engine");
    static const int hostile[] = {INT_MIN, -1, 2, INT_MAX};
    for (size_t i = 0; i < COUNT(hostile); ++i) {
        Test_Check(!CL_FramerateInit(&settings, engine, hostile[i], nullptr, apply_unlock,
                                     save_unlock, &display) &&
                       !CL_FramerateInit(&settings, engine, 0, &hostile[i], apply_unlock,
                                         save_unlock, &display),
                   "init refuses a state that is not 0 or 1");
    }
    Test_Check(CL_FramerateInit(&settings, engine, 0, nullptr, apply_unlock, save_unlock, &display),
               "init");
    for (size_t i = 0; i < COUNT(hostile); ++i)
        Test_Check(CL_FramerateApply(&settings, &hostile[i]) == CL_FPS_INVALID,
                   "a hostile request");
    Test_Check(display.applies == 0, "never reaches the display");
    const int on = 1;
    for (size_t i = 0; i < COUNT(hostile); ++i) {
        display.weird = true;
        display.effective = hostile[i];
        Test_Check(CL_FramerateApply(&settings, &on) == CL_FPS_APPLY_FAILED &&
                       settings.effective_known && strcmp(cvar(engine, CL_FPS_UNLOCK), "0") == 0,
                   "a hostile readback is rolled back");
    }
    motech_engine_destroy(engine);
}

static unsigned saves;
static char last_path[512];
static bool save_fails;

static bool save_still(const char *path) {
    ++saves;
    Test_Text(last_path, sizeof last_path, "%s", path);
    return !save_fails;
}

static bool open_capture(const char *flyover, const char *match, const char *directory) {
    char error[256];
    const CL_CaptureSetup setup = {
        .flyover_ticks = flyover, .match_ticks = match, .directory = directory, .save = save_still};
    saves = 0;
    return CL_CaptureOpen(&setup, error, sizeof error);
}

static void capture_names(void) {
    /* Format characters in the folder are text, not a format. */
    Test_Check(open_capture("0", "", "a b/%n%s%999999d"), "a folder with format characters");
    Capture_FrameBuilt(1, -0.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && strcmp(last_path, "a b/%n%s%999999d/flyover_000000.ppm") == 0,
               "kept literally");
    Test_Check(CL_CaptureClose(), "complete");

    /* The longest folder with the longest sequence name and tick still fits the path. */
    char folder[384];
    memset(folder, 'd', sizeof folder - 1);
    folder[sizeof folder - 1] = '\0';
    Test_Check(open_capture("108000", "", folder), "the longest folder");
    Capture_FrameBuilt(1, 3600.0f, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && strlen(last_path) == strlen(folder) + strlen("/flyover_108000.ppm"),
               "whole path");
    Test_Check(CL_CaptureClose(), "complete");

    save_fails = true;
    Test_Check(open_capture("", "0", "s"), "open");
    Capture_FrameBuilt(0, 0.0f, 1, 1);
    CL_CapturePicture();
    CL_CapturePicture();
    Test_Check(saves == 1 && !CL_CaptureClose(), "a failed write is tried once and fails the run");
    save_fails = false;
}

static void capture_times_and_setups(void) {
    static const float times[] = {-FLT_MAX, -1.0f / 30.0f, -0.0167f};
    Test_Check(open_capture("0,1", "", "s"), "open");
    for (size_t i = 0; i < COUNT(times); ++i) {
        Capture_FrameBuilt(1, times[i], 0, 1);
        CL_CapturePicture();
    }
    Test_Check(saves == 0, "half a tick or more before the start is no tick");
    Capture_FrameBuilt(1, -0.0166f, 0, 1);
    CL_CapturePicture();
    Capture_FrameBuilt(1, FLT_TRUE_MIN, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1, "tick 0 is taken once");
    Capture_FrameBuilt(1, FLT_MAX, 0, 1);
    CL_CapturePicture();
    Test_Check(saves == 1 && !CL_CaptureClose(), "a huge time misses the rest");

    static const char *const lists[] = {"-1", "1,1",    "2,1",        "1,",  ",1",
                                        "1 ", "108001", "4294967296", "0x1", "nan"};
    for (size_t i = 0; i < COUNT(lists); ++i) {
        Test_Check(!open_capture(lists[i], "", "s") && !CL_CaptureLockstep(), "a bad flyover list");
        Test_Check(!open_capture("", lists[i], "s") && !CL_CaptureLockstep(), "a bad match list");
    }
    Test_Check(!open_capture("0", "", nullptr) && !open_capture("0", "", ""),
               "a list needs a folder");

    char error[8];
    memset(error, '#', sizeof error);
    Test_Check(!CL_CaptureOpen(nullptr, error, 4) && strlen(error) == 3 && error[4] == '#',
               "a short reason is cut");
    Test_Check(!CL_CaptureOpen(nullptr, nullptr, 0), "no reason asked");

    /* Seed only: no list, no folder, no writer. Slots that name no player leave the record alone.
     */
    const CL_CaptureSetup seeded = {
        .flyover_ticks = "", .match_ticks = "", .badge_seed = UINT32_MAX};
    Test_Check(CL_CaptureOpen(&seeded, error, sizeof error) && !CL_CaptureLockstep(),
               "a seed alone");
    unsigned char profile[400] = {0};
    const unsigned char blank[400] = {0};
    Capture_SeedProfile(-1, profile);
    Capture_SeedProfile(INT_MIN, profile);
    Capture_SeedProfile(0, nullptr);
    Test_Check(memcmp(profile, blank, sizeof blank) == 0, "nothing written");
    Test_Check(CL_CaptureClose(), "nothing was owed");
}

int main(void) {
    window_sizes();
    refresh_rates();
    unlock_requests();
    capture_names();
    capture_times_and_setups();
    return 0;
}
