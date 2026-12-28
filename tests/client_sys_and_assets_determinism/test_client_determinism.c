/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Repeat runs of the client units give bit identical digests: the runner script and catalog, the
 * match specs and Quickmatch draw, the still capture, the frame statistics and the version check.
 */
#include "../test_text.h"
#include "client/cl_capture.h"
#include "client/cl_framerate.h"
#include "client/cl_quick_match.h"
#include "client/cl_resolution.h"
#include "client/cl_runner_match.h"
#include "client/cl_runner_script.h"
#include "client/cl_runner_stats.h"
#include "client/cl_update_check.h"
#include "digest.h"
#include "game/include/PORT/CAPTURE.H"
#include "qcommon/com_rng.h"

static void digest_match(Digest *d, const RunnerMatch *m) {
    const int fields[] = {m->start,   m->humans,     m->bots,      m->level, m->kind,
                          m->minutes, m->frag_limit, m->tag_limit, m->skill, m->viewports};
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
        digest_u64(d, (uint64_t)fields[i]);
    for (int seat = 0; seat < RUNNER_SEATS; ++seat) {
        digest_u64(d, (uint64_t)m->characters[seat]);
        digest_u64(d, (uint64_t)m->loadouts[seat]);
    }
}

/* A game that leaves the main menu, plays a match on level 27 and ends on the results screen. */
static void fake_view(RunnerView *view, long poll, ScreenSize size) {
    memset(view, 0, sizeof *view);
    view->owner = poll < 1200 ? RUNNER_OWNER_MAIN_MENU : RUNNER_OWNER_RESULTS;
    view->match = poll >= 100 && poll < 1800;
    view->level = RUNNER_LEVEL_HOPELESS;
    view->screen_w = size.width;
    view->screen_h = size.height;
    view->seated_known = view->match;
    view->seated_humans = 1;
    view->seated_bots = 3;
    view->seated_level = RUNNER_LEVEL_HOPELESS;
    view->seated_kind = COM_MATCH_MODE_INDIVIDUAL;
    view->bots = 3;
}

static RunnerStatus play(Digest *d, const RunnerScenario *scenario, ScreenSize size, long polls) {
    static RunnerScript script;
    memset(&script, 0xC3, sizeof script);
    runner_script_begin(&script, scenario);
    for (long poll = 0; poll < polls && script.status == RUNNER_RUNNING; ++poll) {
        RunnerView view;
        RunnerPad pads[RUNNER_PADS];
        fake_view(&view, poll, size);
        memset(pads, 0xC3, sizeof pads);
        runner_script_poll(&script, &view, pads);
        for (int p = 0; p < RUNNER_PADS; ++p) {
            digest_u64(d, pads[p].buttons);
            digest_u64(d, (uint64_t)pads[p].x);
            digest_u64(d, (uint64_t)pads[p].y);
        }
        digest_u64(d, (uint64_t)script.match_requested);
        digest_u64(d, (uint64_t)script.cheats_requested);
        digest_u64(d, (uint64_t)script.round_end_requested);
        digest_u64(d, (uint64_t)script.measuring);
    }
    digest_u64(d, (uint64_t)script.status);
    digest_u64(d, (uint64_t)script.step);
    digest_u64(d, (uint64_t)script.poll);
    digest_str(d, script.failure);
    for (size_t i = 0; i < script.traced; ++i) {
        digest_u64(d, (uint64_t)script.trace[i].poll);
        digest_u64(d, (uint64_t)script.trace[i].owner);
        digest_u64(d, (uint64_t)script.trace[i].match);
        digest_u64(d, (uint64_t)script.trace[i].step);
    }
    return script.status;
}

static void parse_script(Digest *d, const char *text, RunnerStep *steps, int max) {
    int bad = -1;
    memset(steps, 0xC3, (size_t)max * sizeof *steps);
    const int count = runner_steps_parse(text, steps, max, &bad);
    digest_u64(d, (uint64_t)count);
    digest_u64(d, (uint64_t)bad);
    for (int i = 0; count >= 0 && i <= count; ++i) {
        digest_u64(d, steps[i].kind);
        digest_u64(d, steps[i].pads);
        digest_u64(d, steps[i].buttons);
        digest_u64(d, (uint64_t)steps[i].arg);
        digest_u64(d, (uint64_t)steps[i].polls);
        digest_str(d, steps[i].note);
    }
}

static void script_scenario(Digest *d, unsigned run) {
    (void)run;
    enum { STEPS = 32 };
    static RunnerStep steps[STEPS];
    parse_script(d, "idle=1 press=A+ idle=1", steps, STEPS);
    parse_script(d, "stick=-129,0:1", steps, STEPS);

    for (size_t s = 0; s < SCREEN_SIZES; ++s) {
        parse_script(
            d,
            "owner=3 press=A+DD@F stick=-128,127:37 idle=60 start cheats mark same match=1 "
            "level=27 seated combat=984 bots=3 measure=37 timeup win",
            steps, STEPS);
        RunnerScenario scenario = {
            .id = "determinism",
            .match = {.start = RUNNER_QUICKMATCH,
                      .humans = 1,
                      .bots = 3,
                      .level = RUNNER_LEVEL_HOPELESS,
                      .kind = COM_MATCH_MODE_INDIVIDUAL},
            .steps = steps,
        };
        Test_Check(play(d, &scenario, screen_sizes[s], 4000) == RUNNER_PASSED, "the script passes");
        parse_script(d, "owner=7", steps, STEPS);
        Test_Check(play(d, &scenario, screen_sizes[s], 4000) == RUNNER_FAILED,
                   "the wait times out");
    }

    const size_t scenarios = runner_scenario_count();
    const size_t stride = scenarios / 32 + 1;
    for (size_t i = 0; i < scenarios; i += stride) {
        const RunnerScenario *scenario = runner_scenario(i);
        digest_str(d, scenario->id);
        digest_match(d, &scenario->match);
        digest_u64(d, runner_scenario_steps(scenario));
        (void)play(d, scenario, screen_sizes[i % SCREEN_SIZES], 300);
    }
}

static int arenas(int kind) {
    return kind == COM_MATCH_MODE_FRAG_TAG ? 7 : 19;
}

static int melee_only(int character) {
    return character % 5 == 0;
}

static void match_scenario(Digest *d, unsigned run) {
    (void)run;
    Com_RngReseed(UINT64_C(0x1337077704191999));
    int last_arena = 0;
    CL_QuickMatch_SetCharacterData(melee_only);
    for (unsigned i = 0; i < 96; ++i) {
        MoTechRng random = Com_RngSharedKeyed(i, picture_rates[i % PICTURE_RATES], 1);
        const QuickMatchChoices choices = {(int)(i % (QUICK_MATCH_SKILL_MAX + 1))};
        CL_QuickMatchSetup setup;
        memset(&setup, 0xC3, sizeof setup);
        Test_Check(QuickMatch_Roll(&random, &last_arena, &choices, arenas, &setup), "a draw");
        const int fields[] = {setup.kind,      setup.arena, setup.minutes, setup.frag_limit,
                              setup.tag_limit, setup.bots,  setup.skill};
        for (size_t f = 0; f < sizeof fields / sizeof fields[0]; ++f)
            digest_u64(d, (uint64_t)fields[f]);
        for (int c = 0; c < CL_QUICK_COMBATANTS; ++c)
            digest_u64(d, (uint64_t)setup.characters[c]);
        digest_bytes(d, setup.racks, sizeof setup.racks);
        digest_bytes(d, setup.weapons, sizeof setup.weapons);
        digest_str(d, setup.rule);
        char mode[40], desc[40], limit[40];
        Test_Check(QuickMatch_FormatIntroLines(&setup, mode, sizeof mode, desc, sizeof desc, limit,
                                               sizeof limit),
                   "the intro lines");
        digest_str(d, mode);
        digest_str(d, desc);
        digest_str(d, limit);
    }
    CL_QuickMatch_SetCharacterData(nullptr);

    for (size_t demo = 0; demo < COM_MATCH_DEMOS + 1; ++demo) {
        Com_MatchSpec spec;
        Com_MatchSpecDefault(&spec);
        if (demo < COM_MATCH_DEMOS)
            Test_Check(Com_MatchSpecDemo(demo, &spec), "a demo spec");
        char line[256], err[128] = "";
        Test_Check(Com_MatchSpecFormat(&spec, line, sizeof line) > 0, "format a spec");
        digest_str(d, line);
        Com_MatchSpec back;
        Test_Check(Com_MatchSpecParse(&back, line, err, sizeof err), "parse it back");

        RunnerMatch match, taken;
        memset(&match, 0xC3, sizeof match);
        Runner_MatchFromSpec(&match, &back);
        digest_match(d, &match);
        Com_MatchSpec again;
        Runner_MatchToSpec(&again, &match);
        Test_Check(Com_MatchSpecFormat(&again, line, sizeof line) > 0, "format the round trip");
        digest_str(d, line);

        Test_Check(Runner_RequestMatch(&again, err, sizeof err), "request the match");
        digest_u64(d, (uint64_t)Runner_TakeConsoleMatch(RUNNER_OWNER_GAME, &taken));
        digest_u64(d, (uint64_t)Runner_TakeConsoleMatch(RUNNER_OWNER_MAIN_MENU, &taken));
        digest_match(d, &taken);
        digest_u64(d, Runner_MatchPending());
    }
}

static Digest *capture_digest;

static bool save_still(const char *path) {
    digest_str(capture_digest, path);
    return strstr(path, "match_000037") == nullptr; /* one still that cannot be written */
}

static void capture_scenario(Digest *d, unsigned run) {
    (void)run;
    capture_digest = d;
    for (size_t r = 0; r < PICTURE_RATES; ++r) {
        const unsigned rate = picture_rates[r];
        char error[160] = "";
        const CL_CaptureSetup setup = {.flyover_ticks = "0,1,30,59",
                                       .match_ticks = "0,37,60,984",
                                       .directory = "shots",
                                       .badge_seed = rate,
                                       .save = save_still};
        Test_Check(CL_CaptureOpen(&setup, error, sizeof error), "open the capture");
        digest_u64(d, CL_CaptureLockstep());
        for (unsigned frame = 0; frame < 2 * rate + 2; ++frame) {
            Capture_FrameBuilt(1, (float)frame / (float)rate, 0, frame % 41 != 40);
            CL_CapturePicture();
        }
        for (unsigned frame = 0; frame < 1000; ++frame) {
            Capture_FrameBuilt(0, 0.0f, 1, 1);
            CL_CapturePicture();
        }
        digest_u64(d, CL_CaptureClose());
    }
}

static void stats_scenario(Digest *d, unsigned run) {
    enum { FRAMES = 4096, SERIES = 256 }; /* the series is small: each value is printed as text */
    static uint32_t us[FRAMES];
    static float ms[SERIES];
    memset(us, (int)run * 0x55, sizeof us);
    memset(ms, (int)run * 0x55, sizeof ms);
    for (size_t r = 0; r < PICTURE_RATES; ++r) {
        for (size_t s = 0; s < SCREEN_SIZES; ++s) {
            const uint64_t pixels =
                (uint64_t)screen_sizes[s].width * (uint64_t)screen_sizes[s].height;
            const size_t pictures = (size_t)(pixels % 4999) + 1;
            RunnerFrames frames;
            RunnerSeries series;
            runner_frames_init(&frames, us, FRAMES);
            runner_series_init(&series, ms, SERIES);
            for (size_t i = 0; i < pictures; ++i) {
                const uint64_t ns = UINT64_C(1000000000) / picture_rates[r] + (i * 7919) % 100003;
                runner_frames_add(&frames, ns);
                runner_series_add(&series, (double)ns / 1e6);
            }
            RunnerStats stats;
            Test_Check(runner_stats_compute(&frames, &stats), "frame statistics");
            digest_u64(d, frames.dropped);
            digest_u64(d, series.dropped);
            digest_double(d, stats.seconds);
            digest_double(d, stats.mean_fps);
            digest_double(d, stats.p1_fps);
            FILE *report = tmpfile();
            Test_Check(report != nullptr, "a report file");
            runner_json_stats(report, &stats);
            runner_json_series(report, &series);
            runner_json_string(report, "a \"quoted\"\\line\n");
            digest_stream(d, report);
            Test_Check(fclose(report) == 0, "close the report");

            RunnerFloor floors[4];
            int bad = 0;
            const int count =
                runner_floors_parse("# floors\nslow 0.5 1\n\nfast 30 37.5\n", floors, 4, &bad);
            Test_Check(count == 2, "two floors");
            const RunnerFloor *floor = runner_floor_find(floors, count, "fast");
            Test_Check(floor != nullptr, "the fast floor");
            digest_u64(d, (uint64_t)runner_floor_met(floor, &stats));
        }
    }
}

static uint64_t clock_now;

static uint64_t fake_clock(void) {
    return clock_now += 37;
}

static bool fake_fetch(void *context, const char *url, unsigned timeout_ms, char *body,
                       size_t capacity, size_t *length) {
    (void)url;
    (void)timeout_ms;
    const int written =
        snprintf(body, capacity, "monkeywars %s 0000000 2026-01-01\n", (const char *)context);
    *length = (size_t)written;
    return written > 0;
}

static void settings_scenario(Digest *d, unsigned run) {
    (void)run;
    static const char *const versions[] = {"1.1.0",         "1.1.0-rc.1",       "1.1.0-rc.37",
                                           "1.1.0-alpha",   "1.1.0+60.gabcdef", "1.37.984",
                                           "20000.10984.1", "0.419.1999"};
    enum { VERSIONS = sizeof versions / sizeof versions[0] };
    clock_now = 0;
    Update_SetClock(fake_clock);
    for (size_t a = 0; a < VERSIONS; ++a) {
        for (size_t b = 0; b < VERSIONS; ++b) {
            const int order = Update_CompareVersions(versions[a], versions[b]);
            digest_u64(d, (uint64_t)((order > 0) - (order < 0)));
            char local[96], newer[64], line[UPDATE_NOTICE];
            Test_Text(local, sizeof local, "monkeywars %s 0000000 2026-01-01\n", versions[a]);
            memset(newer, 0xC3, sizeof newer);
            const UpdateResult result =
                Update_Check(local, "http://updates.invalid/VERSION", fake_fetch,
                             (void *)versions[b], newer, sizeof newer);
            digest_u64(d, (uint64_t)result);
            if (result == UPDATE_NEWER) {
                digest_str(d, newer);
                Update_FormatNotice(line, sizeof line, newer, "http://updates.invalid/VERSION");
                digest_str(d, line);
            }
        }
    }
    Update_SetClock(nullptr);

    for (size_t s = 0; s < SCREEN_SIZES; ++s) {
        char text[16];
        Test_Text(text, sizeof text, "%d", screen_sizes[s].width);
        digest_u64(d, CL_ResolutionValidate("r_windowWidth", text));
        Test_Text(text, sizeof text, "%d", screen_sizes[s].height);
        digest_u64(d, CL_ResolutionValidate("r_windowHeight", text));
    }
    for (size_t r = 0; r < PICTURE_RATES; ++r) {
        const CL_Presentation presentation = {.cap_policy = CL_CAP_FIXED,
                                              .cap_hz = picture_rates[r]};
        char value[CL_FRAMERATE_VALUE];
        memset(value, 0xC3, sizeof value);
        digest_u64(d, CL_FramerateFormatCap(&presentation, value, sizeof value));
        digest_str(d, value);
    }
}

int main(void) {
    require_repeatable("runner script", script_scenario);
    require_repeatable("match and quickmatch", match_scenario);
    require_repeatable("still capture", capture_scenario);
    require_repeatable("frame statistics", stats_scenario);
    require_repeatable("versions and display settings", settings_scenario);
    return 0;
}
