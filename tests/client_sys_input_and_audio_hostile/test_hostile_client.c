/* SPDX-License-Identifier: GPL-3.0-or-later */
/** @module Runner words and statistics, Quickmatch, the update check, capture, frame cap and
 * resolution against bad input. */
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>

#include "client/cl_capture.h"
#include "client/cl_framerate.h"
#include "client/cl_quick_match.h"
#include "client/cl_resolution.h"
#include "client/cl_runner_script.h"
#include "client/cl_runner_stats.h"
#include "client/cl_update_check.h"
#include "game/include/PORT/CAPTURE.H"
#include "motech/engine.h"
#include "motech/status.h"
#include "qcommon/com_rng.h"

#include "../test_text.h"
#include "hostile.h"

static void step_words_refuse_damage(void) {
    RunnerStep steps[8];
    int bad = -7;
    CHECK(runner_steps_parse("start", nullptr, 8, &bad) == -1 && bad == 0);
    CHECK(runner_steps_parse("start", steps, 0, nullptr) == -1);
    CHECK(runner_steps_parse("start", steps, INT_MIN, nullptr) == -1);
    CHECK(runner_steps_parse("start", steps, 1, &bad) == -1);
    CHECK(runner_steps_parse(nullptr, steps, 8, &bad) == 0 && steps[0].kind == RUNNER_STEP_END);
    CHECK(runner_steps_parse(" \t\n ", steps, 8, &bad) == 0);
    CHECK(runner_steps_parse("start\0garbage", steps, 8, &bad) == 1);
    static const char *const refused[] = {
        "start\r",  "=",         "owner=",    "owner=99999999999999999999",
        "match=2",  "level=-1",  "boss=11",   "bots=-1",
        "idle=0",   "combat=-5", "press=",    "press=A@0",
        "stick=",   "stick=1",   "stick=1,2", "stick=129,0:1",
        "nonsense", "press=A+",  "measure=0", "stick=1,2:0"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        bad = -7;
        if (runner_steps_parse(refused[i], steps, 8, &bad) != -1 || bad != 0) {
            (void)fprintf(stderr, "accepted step word: %s\n", refused[i]);
            CHECK(0);
        }
    }
    char wide[400];
    memset(wide, 'a', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    CHECK(runner_steps_parse(wide, steps, 8, &bad) == -1);
    static const char alphabet[] = "abcdefghijklmnopqrstuvwxyz=@+,:-0123456789 \t\nADLRUZ";
    uint32_t state = 11;
    for (int round = 0; round < 20000; ++round) {
        char text[48];
        const size_t length = hostile_next(&state) % (sizeof text);
        for (size_t i = 0; i < length; ++i)
            text[i] = alphabet[hostile_next(&state) % (sizeof alphabet - 1)];
        text[length ? length - 1 : 0] = '\0';
        const int count = runner_steps_parse(text, steps, 8, &bad);
        CHECK(count >= -1 && count < 8);
    }
}

static void statistics_hold_at_zero_capacity_and_extremes(void) {
    RunnerFrames frames;
    RunnerStats stats;
    runner_frames_init(&frames, nullptr, 0);
    runner_frames_add(&frames, UINT64_MAX);
    CHECK(frames.dropped == 1 && runner_stats_compute(&frames, &stats) == 0 && stats.frames == 0);
    uint32_t us[3];
    runner_frames_init(&frames, us, 3);
    runner_frames_add(&frames, 0);
    runner_frames_add(&frames, UINT64_MAX);
    runner_frames_add(&frames, 1499);
    runner_frames_add(&frames, 1);
    CHECK(frames.count == 3 && frames.dropped == 1);
    CHECK(runner_stats_compute(&frames, &stats) == 1);
    CHECK(us[0] == 1 && us[2] == UINT32_MAX && isfinite(stats.mean_fps) && stats.min_fps > 0.0);
    float ms[5];
    RunnerSeries series;
    RunnerSeriesStats summary;
    runner_series_init(&series, ms, 0);
    runner_series_add(&series, 1.0);
    CHECK(runner_series_compute(&series, &summary) == 0 && summary.frames == 0);
    runner_series_init(&series, ms, 5);
    const double values[] = {NAN, INFINITY, -1.0, DBL_MAX, DBL_TRUE_MIN};
    for (size_t i = 0; i < 5; ++i)
        runner_series_add(&series, values[i]);
    CHECK(runner_series_compute(&series, &summary) == 1);
    CHECK(summary.max_ms == (double)FLT_MAX && isfinite(summary.mean_ms) && ms[0] == 0.0f);
    FILE *out = tmpfile();
    CHECK(out != nullptr);
    runner_json_series(out, &series);
    runner_json_string(out, nullptr);
    runner_json_string(out, "\x01\"\\\n");
    runner_json_stats(out, &stats);
    CHECK(!ferror(out));
    CHECK(fclose(out) == 0);
}

static void floor_policies_refuse_damage(void) {
    RunnerFloor floors[2];
    int line = 0;
    CHECK(runner_floors_parse(nullptr, floors, 2, &line) == 0);
    CHECK(runner_floors_parse("", floors, 2, &line) == 0);
    CHECK(runner_floors_parse("a 1 2", floors, 0, &line) == -1 && line == 1);
    CHECK(runner_floors_parse("a 1 2\nb 1 2\nc 1 2\n", floors, 2, &line) == -1 && line == 3);
    CHECK(runner_floors_parse("# c\r\n\r\n a 0 0\r\n", floors, 2, nullptr) == 1);
    static const char *const refused[] = {
        "a",     "a 1",     "a nan 1", "a 1 inf",      "a -1 2",
        "a 2 1", "a 1 2 3", "a 1x 2",  "a 1 2\na 1 2", "a 1e999 2e999"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        CHECK(runner_floors_parse(refused[i], floors, 2, nullptr) == -1);
    char long_name[400];
    memset(long_name, 'n', sizeof long_name);
    memcpy(long_name + sizeof long_name - 5, " 1 2", 5);
    CHECK(runner_floors_parse(long_name, floors, 2, nullptr) == -1);
}

static int no_arenas(int kind) {
    (void)kind;
    return 0;
}

static int negative_arenas(int kind) {
    (void)kind;
    return INT_MIN;
}

static int one_arena(int kind) {
    (void)kind;
    return 1;
}

static int huge_arenas(int kind) {
    (void)kind;
    return INT_MAX;
}

static long long fake_ms;

static long long fake_clock(void) {
    return fake_ms;
}

static void quickmatch_refuses_and_cycles(void) {
    CL_QuickMatchSetup setup;
    int humans = 0;
    CHECK(CL_QuickMatch_Shuffle(&setup, one_arena, &humans) == 0);
    CHECK(CL_QuickMatch_Roll(nullptr, one_arena) == 0);
    CHECK(CL_QuickMatch_Roll(&setup, nullptr) == 0);
    CHECK(CL_QuickMatch_Roll(&setup, no_arenas) == 0);
    CHECK(CL_QuickMatch_Roll(&setup, negative_arenas) == 0);
    for (int i = 0; i < 500; ++i) {
        CHECK(CL_QuickMatch_Roll(&setup, (i % 2) != 0 ? huge_arenas : one_arena) == 1);
        CHECK(setup.arena >= 1 && memchr(setup.rule, '\0', sizeof setup.rule) != nullptr);
    }
    const int counts[] = {INT_MIN, -1, 0, 5, INT_MAX};
    CL_QuickMatch_NoteHumans(4);
    for (size_t i = 0; i < 5; ++i)
        CL_QuickMatch_NoteHumans(counts[i]);
    CHECK(CL_QuickMatch_Shuffle(&setup, one_arena, &humans) == 1 && humans == 4 && setup.bots == 0);
    CHECK(CL_QuickMatch_Shuffle(&setup, no_arenas, &humans) == 0);
    CHECK(CL_QuickMatch_Shuffle(nullptr, one_arena, &humans) == 0);
    CHECK(CL_QuickMatch_Shuffle(&setup, one_arena, nullptr) == 0);

    QuickMatchChoices choices = {.skill = 3};
    static const char *const skills[] = {
        "", "5", "-1", " 1", "1 ", "4294967296", "99999999999999999999", "0x1", "a"};
    for (size_t i = 0; i < sizeof skills / sizeof *skills; ++i)
        CHECK(!QuickMatch_FromText(&choices, skills[i]) && choices.skill == 3);
    CHECK(!QuickMatch_FromText(&choices, nullptr) && !QuickMatch_FromText(nullptr, "1"));
    CHECK(QuickMatch_FromText(&choices, "000000000000000004") && choices.skill == 4);
    CHECK(!QuickMatch_Roll(nullptr, nullptr, &choices, one_arena, &setup));

    char mode[8], desc[8], limit[8];
    memset(&setup, 0, sizeof setup);
    setup.kind = QUICK_MATCH_KIND_INDIVIDUAL;
    setup.frag_limit = INT_MAX;
    setup.minutes = INT_MAX;
    for (size_t cap = 0; cap <= sizeof mode; ++cap)
        CHECK(!QuickMatch_FormatIntroLines(&setup, mode, cap, desc, cap, limit, cap));
    setup.kind = -1;
    CHECK(!QuickMatch_FormatIntroLines(&setup, mode, 8, desc, 8, limit, 8));
    CHECK(!CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, INT_MIN));
    CL_QuickMatch_ClearIntroOverlay();
    CHECK(!CL_QuickMatch_FormatIntroOverlay(mode, desc, limit, 8));

    char label[NATIVE_QUICK_NEXT_GAME_LABEL_CAPACITY];
    CL_QuickMatch_SetClock(fake_clock);
    for (int cycle = 0; cycle < 100; ++cycle) {
        fake_ms = 0;
        CL_QuickMatch_StartNextGameCountdown();
        CHECK(CL_QuickMatch_NextGameStep(nullptr, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE);
        CHECK(CL_QuickMatch_NextGameStep(label, -1) == CL_QUICK_COUNTDOWN_IDLE);
        fake_ms = -1000000; /* a clock that stepped back never counts past the start */
        CHECK(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_RUNNING);
        CHECK(strcmp(label, "NEXT GAME (15)") == 0);
        fake_ms = 1000000;
        CHECK(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_LAUNCH);
        CHECK(CL_QuickMatch_NextGameStep(label, (int)sizeof label) == CL_QUICK_COUNTDOWN_IDLE);
    }
    CL_QuickMatch_StopNextGameCountdown();
    CL_QuickMatch_SetClock(nullptr);
}

typedef struct Answer {
    const char *body;
    size_t claim;
    bool got;
} Answer;

static bool fake_fetch(void *context, const char *url, unsigned timeout_ms, char *body,
                       size_t capacity, size_t *length) {
    const Answer *answer = context;
    (void)url;
    (void)timeout_ms;
    Test_Text(body, capacity, "%s", answer->body);
    *length = answer->claim;
    return answer->got;
}

static void versions_and_checks_refuse_damage(void) {
    char package[8], version[8];
    CHECK(!Update_ParseVersion(nullptr, package, 8, version, 8));
    CHECK(!Update_ParseVersion("a 1.0.0", nullptr, 8, version, 8));
    CHECK(!Update_ParseVersion("a 1.0.0", package, 0, version, 8));
    CHECK(!Update_ParseVersion("a 1.0.0", package, 8, version, 0));
    CHECK(!Update_ParseVersion("a 1.0.0", package, 1, version, 8));
    static const char *const refused[] = {
        "",       "a",      "a ",       "a 1",      "a 1.0",    "a 1.0.",     "a 1.0.0-",
        "a .0.0", "a 1..0", "a\n1.0.0", "a 1.0.0x", "a -1.0.0", "a 1.0.0\x80"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        CHECK(!Update_ParseVersion(refused[i], package, 8, version, 8));
    CHECK(Update_CompareVersions("99999999999999999999.0.0", "9999999999999999999.0.0") > 0);
    CHECK(Update_CompareVersions("0001.0.0", "1.0.0") == 0);
    CHECK(Update_CompareVersions("1.0.0-rc.10", "1.0.0-rc.9") > 0);
    CHECK(Update_CompareVersions("1.0.0+b", "1.0.0+a") == 0);

    Answer answer = {"a 2.0.0\n", 8, true};
    char newer[16] = "";
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, newer, sizeof newer) == UPDATE_NEWER);
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, newer, 0) == UPDATE_INVALID);
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_NEWER);
    answer.claim = SIZE_MAX;
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    answer.claim = UPDATE_BODY;
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    answer.claim = 0;
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    answer = (Answer){"b 2.0.0\n", 8, true};
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    answer.got = false;
    CHECK(Update_Check("a 1.0.0", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_UNREACHABLE);
    CHECK(Update_Check(nullptr, "u", fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    CHECK(Update_Check("junk", "u", fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    CHECK(Update_Check("a 1.0.0", nullptr, fake_fetch, &answer, nullptr, 0) == UPDATE_INVALID);
    CHECK(Update_Check("a 1.0.0", "u", nullptr, &answer, nullptr, 0) == UPDATE_INVALID);

    char line[UPDATE_NOTICE];
    Update_FormatNotice(nullptr, 8, "1", "u");
    Update_FormatNotice(line, 0, "1", "u");
    for (size_t capacity = 1; capacity <= 16; ++capacity) {
        char *small = malloc(capacity);
        CHECK(small != nullptr);
        Update_FormatNotice(small, capacity, "1.0.0", "http://h/p");
        CHECK(strlen(small) < capacity);
        free(small);
    }
    Update_FormatNotice(line, sizeof line, nullptr, "u");
    CHECK(line[0] == '\0');
    char wide[512];
    memset(wide, '\x80', sizeof wide - 1);
    wide[sizeof wide - 1] = '\0';
    Update_FormatNotice(line, sizeof line, wide, wide);
    CHECK(strlen(line) < sizeof line);
}

/* Every one of these is refused while the URL is split, before any name is looked up or socket
 * opened. */
static void malformed_urls_never_reach_the_network(void) {
    static const char *const urls[] = {"",
                                       "http://",
                                       "https://h/",
                                       "HTTP://h/",
                                       "http://:80/",
                                       "http:///p",
                                       "http://[",
                                       "http://[]/",
                                       "http://[::1]x",
                                       "http://h:",
                                       "http://h:x",
                                       "http://h:123456789/",
                                       "http://h:80x"};
    char body[8];
    size_t length = 0;
    for (size_t i = 0; i < sizeof urls / sizeof *urls; ++i)
        CHECK(!Update_HttpFetch(nullptr, urls[i], 1, body, sizeof body, &length));
    char wide[600] = "http://";
    memset(wide + 7, 'h', 200);
    CHECK(!Update_HttpFetch(nullptr, wide, 1, body, sizeof body, &length));
    memcpy(wide, "http://h/", sizeof "http://h/");
    memset(wide + 9, 'p', sizeof wide - 10);
    CHECK(!Update_HttpFetch(nullptr, wide, 1, body, sizeof body, &length));
    CHECK(!Update_HttpFetch(nullptr, nullptr, 1, body, sizeof body, &length));
    CHECK(!Update_HttpFetch(nullptr, "http://h/", 1, nullptr, 8, &length));
    CHECK(!Update_HttpFetch(nullptr, "http://h/", 1, body, 0, &length));
    CHECK(!Update_HttpFetch(nullptr, "http://h/", 1, body, sizeof body, nullptr));
}

static bool refuse_save(const char *path) {
    (void)path;
    return false;
}

static void capture_refuses_and_reopens(void) {
    char error[128];
    CHECK(!CL_CaptureOpen(nullptr, error, sizeof error));
    CHECK(!CL_CaptureOpen(nullptr, nullptr, 0));
    static const char *const refused[] = {
        ",", "1,", "1,1", "2,1", "-1", " 1", "108001", "99999999999999999999", "a"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i) {
        const CL_CaptureSetup setup = {
            .match_ticks = refused[i], .directory = "d", .save = refuse_save};
        CHECK(!CL_CaptureOpen(&setup, error, sizeof error));
    }
    char folder[600];
    memset(folder, 'd', sizeof folder - 1);
    folder[sizeof folder - 1] = '\0';
    CL_CaptureSetup setup = {.match_ticks = "0", .directory = folder, .save = refuse_save};
    CHECK(!CL_CaptureOpen(&setup, error, 1) && error[0] == '\0');
    setup.directory = "";
    CHECK(!CL_CaptureOpen(&setup, error, sizeof error));
    setup.directory = "d";
    setup.save = nullptr;
    CHECK(!CL_CaptureOpen(&setup, error, sizeof error));
    setup.save = refuse_save;
    setup.threaded = true;
    CHECK(!CL_CaptureOpen(&setup, error, sizeof error));
    setup.threaded = false;
    for (int cycle = 0; cycle < 50; ++cycle) {
        setup.flyover_ticks = "0,108000";
        CHECK(CL_CaptureOpen(&setup, error, sizeof error) && CL_CaptureLockstep() &&
              Capture_FixedStep() == 1);
        const float seconds[] = {NAN, INFINITY, -INFINITY, -FLT_MAX, FLT_MAX, FLT_TRUE_MIN};
        for (size_t i = 0; i < 6; ++i)
            Capture_FrameBuilt(1, seconds[i], 0, 1);
        Capture_FrameBuilt(0, 0.0f, 1, 0);
        CL_CapturePicture();
        CHECK(!CL_CaptureClose() && !CL_CaptureLockstep());
        CHECK(CL_CaptureClose());
        CL_CapturePicture();
    }
    Capture_SeedProfile(-1, nullptr);
    Capture_SeedProfile(INT_MAX, nullptr);
}

static void frame_cap_text_is_whole_or_empty(void) {
    char value[CL_FRAMERATE_VALUE];
    CL_Presentation presentation = {.cap_policy = CL_CAP_FIXED, .cap_hz = 100000};
    CHECK(!CL_FramerateFormatCap(nullptr, value, sizeof value));
    CHECK(!CL_FramerateFormatCap(&presentation, nullptr, sizeof value));
    CHECK(!CL_FramerateFormatCap(&presentation, value, 0));
    for (size_t capacity = 1; capacity <= 6; ++capacity)
        CHECK(!CL_FramerateFormatCap(&presentation, value, capacity) && value[0] == '\0');
    CHECK(CL_FramerateFormatCap(&presentation, value, 7) && strcmp(value, "100000") == 0);
    const uint32_t refused[] = {0, 1, 100001, UINT32_MAX};
    for (size_t i = 0; i < 4; ++i) {
        presentation.cap_hz = refused[i];
        CHECK(!CL_FramerateFormatCap(&presentation, value, sizeof value));
    }
    presentation.cap_policy = INT_MAX;
    CHECK(!CL_FramerateFormatCap(&presentation, value, sizeof value));
}

static bool refuse_next;
static int applies;

static bool fake_apply(void *context, const CL_Resolution *requested, CL_Resolution *effective,
                       char *error, size_t capacity) {
    (void)context;
    ++applies;
    if (refuse_next) {
        memset(error, 'x', capacity); /* a refusal that forgets to end its text */
        refuse_next = false;
        return false;
    }
    *effective = *requested;
    return true;
}

static void resolutions_keep_to_their_ranges(void) {
    static const char *const refused[] = {
        "", "0", "-1", " 1", "1 ", "2147483648", "99999999999999999999", "1.0", "1e3"};
    for (size_t i = 0; i < sizeof refused / sizeof *refused; ++i)
        CHECK(!CL_ResolutionValidate("r_windowWidth", refused[i]));
    CHECK(!CL_ResolutionValidate("r_windowWidth", nullptr) && !CL_ResolutionValidate(nullptr, "1"));
    CHECK(CL_ResolutionValidate("unrelated", "\x01"));
    CHECK(CL_ResolutionValidate("r_windowHeight", "2147483647"));
    for (int cycle = 0; cycle < 5; ++cycle) {
        MoTechEngine *engine = motech_engine_create(nullptr);
        CHECK(engine != nullptr);
        CL_ResolutionSettings settings;
        CHECK(!CL_ResolutionInit(nullptr, engine, fake_apply, nullptr));
        CHECK(!CL_ResolutionInit(&settings, nullptr, fake_apply, nullptr));
        CHECK(!CL_ResolutionInit(&settings, engine, nullptr, nullptr));
        CHECK(CL_ResolutionInit(&settings, engine, fake_apply, nullptr));
        const CL_Resolution odd[] = {{1, 1, 0, 1, 0},
                                     {1337, 777, 0, 200, 4},
                                     {419, 1999, 1, 100, 1},
                                     {20000, 10984, 2, 1, 2},
                                     {INT_MAX, INT_MAX, 0, 200, 3}};
        CHECK(!CL_ResolutionApply(&settings, &odd[0])); /* nothing confirmed yet */
        CHECK(!CL_ResolutionConfirm(&settings, nullptr));
        CHECK(CL_ResolutionConfirm(&settings, &odd[0]));
        refuse_next = true;
        const int before = applies;
        CHECK(!CL_ResolutionApply(&settings, &odd[1]) && applies == before + 1);
        CHECK(memchr(settings.error, '\0', sizeof settings.error) != nullptr);
        const CL_Resolution bad[] = {{0, 1, 0, 1, 0},   {1, -1, 0, 1, 0}, {1, 1, 3, 1, 0},
                                     {1, 1, 0, 201, 0}, {1, 1, 0, 1, 5},  {INT_MIN, 1, 0, 1, 0}};
        for (size_t i = 0; i < sizeof bad / sizeof *bad; ++i)
            CHECK(!CL_ResolutionApply(&settings, &bad[i]) && applies == before + 1);
        for (size_t i = 0; i < sizeof odd / sizeof *odd; ++i) {
            (void)CL_ResolutionApply(&settings,
                                     &odd[i]); /* the engine may hold no writable config */
            CHECK(settings.working_valid);
        }
        motech_engine_destroy(engine);
    }
}

int main(void) {
    Com_RngReseed(1);
    step_words_refuse_damage();
    statistics_hold_at_zero_capacity_and_extremes();
    floor_policies_refuse_damage();
    quickmatch_refuses_and_cycles();
    versions_and_checks_refuse_damage();
    malformed_urls_never_reach_the_network();
    capture_refuses_and_reopens();
    frame_cap_text_is_whole_or_empty();
    resolutions_keep_to_their_ranges();
    puts("hostile client passed: 9 groups");
    return 0;
}
