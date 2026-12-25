/* SPDX-License-Identifier: GPL-3.0-or-later */
/* State transitions of the live seam, odd rates and clocks in the performance log, odd viewports in
 * the boot bar and the first run screen, and broken input to the world seal and the prepack screen.
 */
#include "motech/status.h"
#include "sys/sys_boot_font.h"
#include "sys/sys_cvars.h"
#include "sys/sys_first_run.h"
#include "sys/sys_live.h"
#include "sys/sys_live_apply.h"
#include "sys/sys_perf.h"
#include "sys/sys_prepack.h"
#include "sys/sys_world_seal.h"
#include "test_check.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/** What the fake apply call saw and what it is told to refuse. */
typedef struct Apply {
    int calls[SYS_LIVE_DOMAIN_COUNT];
    int order[32];
    size_t count;
    bool refuse_first; /* refuse the first call of every domain, take the rollback */
} Apply;

static bool apply(void *user, SysLiveDomain domain, const MoTechCvarRegistry *cvars, char *error,
                  size_t capacity) {
    (void)cvars, (void)error, (void)capacity;
    Apply *a = user;
    if (a->count < sizeof a->order / sizeof *a->order)
        a->order[a->count++] = (int)domain;
    return !(a->calls[domain]++ == 0 && a->refuse_first);
}

static MoTechCvarRegistry *registry(void) {
    MoTechCvarRegistry *cvars = motech_cvar_registry_create();
    Test_Check(cvars && Sys_CvarsRegister(cvars) == MOTECH_OK, "the table registers");
    return cvars;
}

static void set(MoTechCvarRegistry *cvars, const char *name, const char *value) {
    Test_Check(motech_cvar_set(cvars, name, value) == MOTECH_OK, name);
}

static void domain_bounds(SysLive *live) {
    SysLive_MarkDirty(live, SYS_LIVE_DOMAIN_COUNT);
    Test_Check(SysLive_Collect(live) == 0 && !SysLive_IsDirty(live, SYS_LIVE_DOMAIN_COUNT),
               "no such domain");
    Test_Check(!strcmp(SysLive_DomainName(SYS_LIVE_DOMAIN_COUNT), "Unknown"),
               "a domain past the enum has no name");
    SysLiveDomain domain;
    Test_Check(!SysLive_DomainOf("", &domain) && !SysLive_DomainOf("r_vsync ", &domain) &&
                   !SysLive_DomainOf("net_name", &domain),
               "a name no domain owns");

    static char text[SYS_LIVE_TEXT + 1];
    memset(text, 'v', SYS_LIVE_TEXT);
    Test_Check(!SysLive_SetGood(live, SYS_CVAR_ADAPTER, text),
               "a rollback value one byte too long");
    text[SYS_LIVE_TEXT - 1] = '\0';
    Test_Check(SysLive_SetGood(live, SYS_CVAR_ADAPTER, text), "the longest rollback value");
    Test_Check(SysLive_SetGood(live, SYS_CVAR_ADAPTER, "auto") &&
                   !SysLive_SetGood(live, "net_name", "x") &&
                   !SysLive_SetGood(live, SYS_CVAR_ADAPTER, nullptr) &&
                   !SysLive_SetGood(nullptr, "r_vsync", "1"),
               "only a domain cvar has a rollback value");
}

static void transitions(void) {
    MoTechCvarRegistry *cvars = registry();
    Apply a = {0};
    SysLive live;
    Test_Check(!SysLive_Init(nullptr, cvars, apply, &a) &&
                   !SysLive_Init(&live, nullptr, apply, &a) &&
                   !SysLive_Init(&live, cvars, nullptr, &a),
               "a seam needs all its parts");
    Test_Check(SysLive_Init(&live, cvars, apply, &a), "the seam starts");
    domain_bounds(&live);

    /* A write of the value already held is no change. */
    set(cvars, SYS_CVAR_VSYNC, "1");
    Test_Check(SysLive_Reconcile(&live) == 0 && a.count == 0, "nothing to apply");

    set(cvars, SYS_CVAR_RENDERER, "vulkan");
    Test_Check(SysLive_Reconcile(&live) == 0 && a.count == 4 && a.order[0] == SYS_LIVE_BACKEND &&
                   a.order[1] == SYS_LIVE_DISPLAY && a.order[2] == SYS_LIVE_PRESENTATION &&
                   a.order[3] == SYS_LIVE_GRAPHICS,
               "a new backend resets three domains, in order");

    /* Every domain refuses once and takes its rollback. */
    a = (Apply){.refuse_first = true};
    for (int domain = 0; domain < SYS_LIVE_DOMAIN_COUNT; ++domain)
        SysLive_MarkDirty(&live, (SysLiveDomain)domain);
    Test_Check(SysLive_Reconcile(&live) == SYS_LIVE_DOMAIN_COUNT &&
                   live.refusal_count == SYS_LIVE_REFUSALS && !live.failed,
               "the refusal list holds every domain");
    Test_Check(!strcmp(live.refusals[6].error, "the platform refused the change without a reason"),
               "a silent refusal gets a reason");
    Test_Check(SysLive_Reconcile(&live) == 0 && live.refusal_count == 0,
               "the next call starts with no refusal");

    /* A rollback value the cvar refuses leaves the state unknown, and later domains stay dirty. */
    a = (Apply){.refuse_first = true};
    Test_Check(SysLive_SetGood(&live, SYS_CVAR_VSYNC, "7"), "a poisoned rollback value");
    set(cvars, SYS_CVAR_VSYNC, "0");
    set(cvars, SYS_CVAR_FS_GAME, "mod");
    Test_Check(SysLive_Reconcile(&live) == -1 && live.failed &&
                   SysLive_IsDirty(&live, SYS_LIVE_VFS_MODS),
               "a refused rollback stops the reconcile");
    motech_cvar_registry_destroy(cvars);
}

static void reads_and_apply(void) {
    MoTechCvarRegistry *cvars = registry();
    SysPresentation want = {0};
    static const struct {
        const char *text;
        int policy;
        unsigned hz;
    } caps[] = {
        {"auto", SYS_CAP_AUTO, 0},        {"max", SYS_CAP_MAX, 0},   {"0", SYS_CAP_MAX, 0},
        {"2", SYS_CAP_FIXED, 2},          {"37", SYS_CAP_FIXED, 37}, {"984", SYS_CAP_FIXED, 984},
        {"100000", SYS_CAP_FIXED, 100000}};
    for (size_t i = 0; i < sizeof caps / sizeof *caps; ++i) {
        set(cvars, SYS_CVAR_FPS_CAP, caps[i].text);
        Test_Check(SysLive_ReadPresentation(cvars, &want) && want.cap_policy == caps[i].policy &&
                       want.cap_hz == caps[i].hz,
                   caps[i].text);
    }
    Test_Check(motech_cvar_set(cvars, SYS_CVAR_FPS_CAP, "1") == MOTECH_ERR_INVALID,
               "1 Hz is no cap");

    set(cvars, SYS_CVAR_WINDOW_WIDTH, "1");
    set(cvars, SYS_CVAR_WINDOW_HEIGHT, "1");
    SysDisplay display;
    Test_Check(SysLive_ReadDisplay(cvars, &display) && display.width == 1 && display.height == 1,
               "a 1x1 window");

    SysLivePlatform platform = {0};
    char text[SYS_LIVE_ERROR] = "";
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_DOMAIN_COUNT, cvars, text, sizeof text) &&
                   !strcmp(text, "live apply: the domain is unknown"),
               "no such domain to apply");
    char one[1] = {'z'};
    Test_Check(!SysLive_Apply(&platform, SYS_LIVE_DOMAIN_COUNT, cvars, one, sizeof one) && !one[0],
               "one byte of room");

    MoTechCvarRegistry *bare = motech_cvar_registry_create();
    SysLiveAudio audio;
    Test_Check(bare && !SysLive_ReadDisplay(bare, &display) &&
                   !SysLive_ReadPresentation(bare, &want) && !SysLive_ReadAudio(bare, &audio),
               "an empty registry reads nothing");
    for (int domain = 0; domain < SYS_LIVE_DOMAIN_COUNT; ++domain) {
        text[0] = '\0';
        Test_Check(!SysLive_Apply(&platform, (SysLiveDomain)domain, bare, text, sizeof text) &&
                       text[0],
                   "a missing cvar never reaches the platform");
    }
    motech_cvar_registry_destroy(bare);
    motech_cvar_registry_destroy(cvars);
}

/* stderr holds the log under test, so a failure here goes to stdout. */
static void check_log(bool ok, const char *what) {
    if (!ok) {
        (void)printf("FAIL: %s\n", what);
        exit(EXIT_FAILURE);
    }
}

/* The clocks of the performance log: 1 Hz, the ends of the range, a step back and more samples than
 * it keeps. */
static void performance(void) {
    FILE *log = freopen("sys_live_perf_edges.log", "w+", stderr);
    check_log(log != nullptr, "the log is captured");

    Sys_PerfSet(true);
    Sys_PerfFrame(0);
    Sys_PerfFrame(UINT64_C(1000000000));
    Sys_PerfFrame(UINT64_MAX);
    Sys_PerfFrame(0); /* the clock wraps: a fresh second */
    Sys_PerfFrame(999999999);
    Sys_PerfFrame(1); /* a step back inside a second drops it */
    Sys_PerfFrame(1000000000);
    Sys_PerfFrame(1000000001);
    Sys_PerfSet(false);

    Sys_PerfSet(true);
    for (int i = 0; i <= 20000; ++i)
        Sys_PerfFrame(UINT64_MAX - UINT64_C(1000000000));
    Sys_PerfFrame(UINT64_MAX);
    Sys_PerfSet(false);

    static char text[4096];
    check_log(fflush(log) == 0 && fseek(log, 0, SEEK_SET) == 0, "the capture rewinds");
    text[fread(text, 1, sizeof text - 1, log)] = '\0';
    const char *slow =
        strstr(text, "t=1 pictures=1 fps=1.0 ms_avg=1000.00 ms_p99=1000.00 ms_max=1000.00 ");
    check_log(slow != nullptr, "1 Hz");
    const char *far_jump = strstr(slow, "t=2 pictures=1 fps=0.0 ms_avg=4294967.");
    check_log(far_jump != nullptr, "a frame time past 32 bits of microseconds is held at the top");
    const char *back = strstr(far_jump, "t=3 pictures=2 fps=2.0 ");
    check_log(back != nullptr, "only the frames after the step back count");
    check_log(strstr(back, "t=1 pictures=20001 fps=20001.0 ") != nullptr,
              "pictures past the sample store are still counted");
    (void)remove("sys_live_perf_edges.log");
}

static void boot_viewports(void) {
    static uint8_t atlas[192 * 72 * 4];
    static uint8_t metrics[SYS_BOOT_FONT_METRICS_BYTES];
    memset(atlas, 0xff, sizeof atlas);
    memset(metrics, 5, SYS_BOOT_FONT_COUNT);
    Test_Check(Sys_BootFontSet(atlas, 192, 72, metrics), "the boot font");
    const SysBootFont *font = Sys_BootFontGet();
    static const uint32_t views[][2] = {{1, 1}, {1337, 777}, {419, 1999}};
    for (size_t i = 0; i < sizeof views / sizeof *views; ++i) {
        const float w = (float)views[i][0], h = (float)views[i][1];
        SysBootScene scene;
        Test_Check(
            sys_boot_scene(font, views[i][0], views[i][1], NAN, "UNPACKING ROM PACKS", &scene),
            "the scene");
        Test_Check(scene.percent == 0 && scene.has_stage && scene.has_percent == (views[i][0] > 1),
                   "what it holds");
        Test_Check(scene.bar.track.x >= 0 && scene.bar.track.y >= 0 &&
                       (float)scene.bar.track.x + (float)scene.bar.track.width <= w &&
                       (float)scene.bar.track.y + (float)scene.bar.track.height <= h,
                   "the bar is on the target");
        Test_Check(scene.stage_glyphs.right - scene.stage_glyphs.left <= w * 0.9f + 0.01f &&
                       fabsf((scene.stage_glyphs.left + scene.stage_glyphs.right) * 0.5f -
                             w * 0.5f) <= 1.0f,
                   "the stage is centred and no wider than the target allows");
    }
    SysBootScene scene;
    Test_Check(!sys_boot_scene(font, 0, 777, 0.5f, nullptr, &scene) &&
                   !sys_boot_scene(font, 1337, 0, 0.5f, nullptr, &scene) &&
                   !sys_boot_scene(font, 1337, 777, 0.5f, "", &scene) &&
                   !sys_boot_scene(font, 1337, 777, 0.5f, "bad\x80", &scene),
               "an empty target or a text the font cannot set");
    Sys_BootFontRelease();
}

static void first_run(void) {
    Test_Check(!Sys_FirstRunPromptRom(nullptr, nullptr, nullptr, nullptr),
               "no importer shows no screen");
    Sys_DialogsRefuse(true);
    char path[8] = "stale";
    Test_Check(!Sys_PickRomDialog(path, sizeof path) && !path[0],
               "a refused picker clears the path");
    (void)snprintf(path, sizeof path, "stale");
    Test_Check(!Sys_PickControllerPakDialog(path, sizeof path) && !path[0], "the card picker too");
    Test_Check(!Sys_PickRomDialog(nullptr, 8) && !Sys_PickRomDialog(path, 0), "no room for a path");
    Sys_DialogsRefuse(false);
}

/* The first run screen with a hostile user folder, at odd window sizes. */
static void prepack_views(void) {
    char detail[600], shown[500];
    memset(detail, 'd', sizeof detail - 1);
    detail[sizeof detail - 1] = '\0';
    detail[0] = '\x1b';
    detail[1] = '\xff';
    Sys_PrepackAscii(shown, sizeof shown, detail);
    Test_Check(shown[0] == '?' && shown[1] == '?' && strlen(shown) == sizeof shown - 1,
               "bytes replaced and cut");
    const SysPrepackScreen screen = {.title = "MonkeyWars needs your game data",
                                     .body = "\n\nChoose your ROM file.\n",
                                     .detail = shown,
                                     .primary = "Select ROM",
                                     .secondary = "Quit"};
    static const uint32_t views[][2] = {{1337, 777}, {419, 1999}};
    const SysPrepackInput input = {.focus = 7, .hover = -7};
    char text[160];
    for (size_t i = 0; i < sizeof views / sizeof *views; ++i) {
        const uint32_t w = views[i][0], h = views[i][1];
        uint8_t *rgba = malloc((size_t)w * h * 4u);
        Test_Check(rgba != nullptr, "a frame");
        SysPrepackFrame frame;
        Test_Check(Sys_PrepackRender(rgba, w, h, &screen, &input, &frame, text, sizeof text),
                   "the screen draws");
        Test_Check(frame.button_count == 2 && frame.glyphs_drawn == frame.glyphs_expected,
                   "every glyph");
        free(rgba);
    }
    uint8_t pixel[4] = {9, 9, 9, 9};
    SysPrepackFrame frame;
    Test_Check(!Sys_PrepackRender(pixel, 1, 1, &screen, &input, &frame, text, sizeof text) &&
                   pixel[0] == 9,
               "1x1 is refused and left alone");
    Test_Check(Sys_PrepackSdfAlpha(127.0f, -1.0f) == 0.0f &&
                   Sys_PrepackSdfAlpha(128.0f, 0.0f) == 1.0f,
               "a field with no range is a hard edge");
}

static void prepack_events(void) {
    const SysPrepackFrame two = {.button = {{0, 0, 10, 10}, {20, 0, 10, 10}}, .button_count = 2};
    const SysPrepackFrame one = {.button = {{0, 0, 10, 10}}, .button_count = 1};
    SysPrepackInput input = {.focus = 0, .hover = -1};
    SDL_Event event = {0};
    event.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.x = NAN;
    event.motion.y = INFINITY;
    Test_Check(Sys_PrepackEvent(&event, &two, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   input.hover == -1,
               "a cursor at no place hovers nothing");

    event = (SDL_Event){0};
    event.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
    event.gaxis.axis = SDL_GAMEPAD_AXIS_LEFTX;
    event.gaxis.value = INT16_MIN;
    Test_Check(Sys_PrepackEvent(&event, &two, &input, 1.0f, 1.0f) == SYS_PREPACK_REDRAW &&
                   input.focus == 1,
               "a full push moves once");
    event.gaxis.value = INT16_MAX;
    Test_Check(Sys_PrepackEvent(&event, &two, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE,
               "a flip stays latched");
    event.gaxis.value = 12000;
    Test_Check(Sys_PrepackEvent(&event, &two, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   input.axis_latched,
               "between the edges stays latched");
    event.gaxis.value = 0;
    Test_Check(Sys_PrepackEvent(&event, &two, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   !input.axis_latched,
               "rest releases the latch");

    event = (SDL_Event){0};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.key = SDLK_TAB;
    input.focus = 0;
    Test_Check(Sys_PrepackEvent(&event, &one, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE &&
                   input.focus == 0,
               "one button keeps the focus");
    event.key.key = SDLK_RETURN;
    event.key.repeat = true;
    Test_Check(Sys_PrepackEvent(&event, &two, &input, 1.0f, 1.0f) == SYS_PREPACK_NONE,
               "a held key does nothing");
}

static void seal(void) {
    static const R_Batch batch = {0};
    static const R_DrawState state = {.depth_test = true};
    R_Pass pass = {
        .has_mesh = true, .mesh = {.batches = &batch, .batch_count = 1}, .draw_state_count = 1};
    Test_Check(!Sys_SealPassIsWorld(&pass), "a count with no table");
    pass.draw_states = &state;
    pass.mesh.batch_count = 0;
    Test_Check(!Sys_SealPassIsWorld(&pass), "no batch");
    pass.mesh.batch_count = 1;

    SysSealRange *ranges = nullptr;
    size_t count = 5, capacity = 0;
    Test_Check(Sys_WorldSealRanges(&pass, 0, 64, 64, &ranges, &count, &capacity, realloc) &&
                   count == 0,
               "no passes");
    Test_Check(Sys_WorldSealRanges(&pass, 1, 0, 0, &ranges, &count, &capacity, realloc) &&
                   count == 0,
               "no target");
    Test_Check(Sys_WorldSealRanges(&pass, 1, 64, 64, &ranges, &count, &capacity, nullptr) &&
                   count == 0,
               "no allocator");
    Test_Check(Sys_WorldSealRanges(&pass, 1, 1, 1, &ranges, &count, &capacity, realloc) &&
                   count == 1 && ranges[0].x1 == 1 && ranges[0].y1 == 1,
               "a 1x1 target");
    free(ranges);

    uint8_t in[12] = {10, 10, 10, 10, 200, 200, 200, 200, 30, 30, 30, 30}, out[12];
    const float broken[3] = {NAN, INFINITY, NAN};
    Sys_SealImage(in, broken, 3, 1, 0, 0, 3, 1, out);
    Test_Check(!memcmp(in, out, sizeof in), "depth that is no number seals nothing");
    const float gap[3] = {0.5f, 0.9f, 0.5f};
    memset(out, 0, sizeof out);
    Sys_SealImage(in, gap, 3, 1, 3, 1, 0, 0, out);
    Test_Check(!memcmp(in, out, sizeof in), "an inverted rectangle copies and seals nothing");
    Sys_SealImage(in, gap, 1, 3, 0, 0, 1, 3, out);
    Test_Check(out[4] == 20 && out[7] == UINT8_MAX, "a one pixel wide image seals down its height");
    Sys_SealImage(nullptr, gap, 3, 1, 0, 0, 3, 1, out);
    Sys_SealImage(in, nullptr, 3, 1, 0, 0, 3, 1, out);
    Sys_SealImage(in, gap, 3, 1, 0, 0, 3, 1, nullptr);
    Test_Check(out[4] == 20, "a missing image leaves the output alone");
}

int main(void) {
    transitions();
    reads_and_apply();
    boot_viewports();
    first_run();
    prepack_views();
    prepack_events();
    seal();
    performance(); /* last: it takes stderr for its log */
    return 0;
}
